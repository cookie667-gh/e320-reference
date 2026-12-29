#include "Values.h"

STATIC BOOLEAN
VersionMatches (CONST UINT8 *Text, UINTN Length)
{
  STATIC CONST CHAR8 Canonical[] = "8NET37WW (1.21)";
  STATIC CONST CHAR8 Reported[] = "8NET37WW (1.21 )";
  CONST CHAR8 *Expected;
  UINTN Index;

  if (Length == sizeof Canonical - 1) {
    Expected = Canonical;
  } else if (Length == sizeof Reported - 1) {
    Expected = Reported;
  } else {
    return FALSE;
  }
  for (Index = 0; Index < Length; Index++) {
    if (Text[Index] != Expected[Index]) {
      return FALSE;
    }
  }
  return TRUE;
}

VIEWER_PROFILE
ViewerProfile (CONST UINT8 *Table, UINTN Size, UINTN Count)
{
  UINTN Begin = 0, Seen = 0;
  BOOLEAN Found = FALSE, Matched = FALSE;
  if (Table == NULL) {
    return ProfileBadTable;
  }
  while (Size - Begin >= 4 && Seen < Count) {
    UINT8 Type = Table[Begin], Length = Table[Begin + 1];
    UINTN Strings, End;
    if (Length < 4 || Length > Size - Begin) {
      return ProfileBadTable;
    }
    Strings = End = Begin + Length;
    while (Size - End >= 2 && (Table[End] != 0 || Table[End + 1] != 0)) {
      End++;
    }
    if (Size - End < 2) {
      return ProfileBadTable;
    }
    Seen++;
    if (Type == 127) {
      if (!Found || Length != 4 || End != Strings || End + 2 != Size || Seen != Count) {
        return ProfileBadTable;
      }
      return Matched ? ProfileMatched : ProfileWrongVersion;
    }
    if (Type == 0) {
      UINTN Index = 0, Cursor = Strings;
      if (Found || Length < 0x12 || Table[Begin + 5] == 0) {
        return ProfileBadTable;
      }
      while (Cursor < End) {
        UINTN Start = Cursor;
        while (Cursor < End && Table[Cursor] != 0) {
          Cursor++;
        }
        if (++Index == Table[Begin + 5]) {
          Matched = VersionMatches (Table + Start, Cursor - Start);
        }
        Cursor++;
      }
      if (Table[Begin + 5] > Index || Table[Begin + 4] > Index || Table[Begin + 8] > Index) {
        return ProfileBadTable;
      }
      Found = TRUE;
    }
    Begin = End + 2;
  }
  return ProfileBadTable;
}

STATIC VIEWER_READ_STEP *
ReadStep (VIEWER_READ_REPORT *Report, EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid,
          VIEWER_READ_PHASE Phase, UINTN Offered, UINT8 *Buffer)
{
  VIEWER_READ_STEP *Step = &Report->Trace[Report->Steps++];
  Step->Phase = Phase;
  Step->Offered = Step->Size = Offered;
  Step->Attributes = VIEWER_NO_ATTRIBUTES;
  Step->Status = Get (Name, Guid, &Step->Attributes, &Step->Size, Buffer);
  return Step;
}

VOID
ViewerRead (EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid, UINT8 *Buffer,
            UINTN Capacity, UINTN Minimum, VIEWER_READ_REPORT *Report)
{
  UINT8 Check[VIEWER_VARIABLE_LIMIT];
  VIEWER_READ_STEP *Probe, *First, *Second;
  UINTN Required;

  Report->Size = Report->Steps = 0;
  Report->State = ReadFailed;
  if (Get == NULL) {
    Report->State = ReadNoService;
    return;
  }
  if (Buffer == NULL || Minimum == 0 || Minimum > Capacity || Capacity > VIEWER_VARIABLE_LIMIT) {
    Report->State = ReadInvalidSize;
    return;
  }
  Probe = ReadStep (Report, Get, Name, Guid, ReadProbe, 0, NULL);
  if (Probe->Status != EFI_BUFFER_TOO_SMALL) {
    if (Probe->Status == EFI_NOT_FOUND) {
      Report->State = ReadMissing;
    } else if (Probe->Status == EFI_SUCCESS) {
      Report->State = ReadInvalidSize;
    }
    return;
  }
  Required = Probe->Size;
  for (UINTN Attempt = 0; Attempt < VIEWER_READ_ATTEMPTS; Attempt++) {
    if (Required < Minimum || Required > Capacity) {
      Report->State = ReadInvalidSize;
      return;
    }
    for (UINTN Index = 0; Index < Required; Index++) {
      Buffer[Index] = 0xA5;
    }
    First = ReadStep (Report, Get, Name, Guid, ReadData, Required, Buffer);
    if (First->Status == EFI_BUFFER_TOO_SMALL && First->Size > Required) {
      Required = First->Size;
      continue;
    }
    if (First->Status != EFI_SUCCESS || First->Size < Minimum || First->Size > Required) {
      if (First->Status == EFI_NOT_FOUND) {
        Report->State = ReadMissing;
      } else if (First->Status == EFI_SUCCESS || First->Status == EFI_BUFFER_TOO_SMALL) {
        Report->State = ReadInvalidSize;
      }
      return;
    }

    for (UINTN Index = 0; Index < First->Size; Index++) {
      Check[Index] = 0x5A;
    }
    Second = ReadStep (Report, Get, Name, Guid, ReadCompare, First->Size, Check);
    if (Second->Status == EFI_BUFFER_TOO_SMALL && Second->Size > First->Size) {
      Required = Second->Size;
      continue;
    }
    if (Second->Status != EFI_SUCCESS || Second->Size < Minimum || Second->Size > First->Size) {
      if (Second->Status == EFI_NOT_FOUND) {
        Report->State = ReadMissing;
      } else if (Second->Status == EFI_SUCCESS || Second->Status == EFI_BUFFER_TOO_SMALL) {
        Report->State = ReadInvalidSize;
      }
      return;
    }
    if (First->Size != Second->Size || First->Attributes == VIEWER_NO_ATTRIBUTES ||
        First->Attributes != Second->Attributes) {
      Report->State = ReadMismatch;
      return;
    }
    for (UINTN Index = 0; Index < First->Size; Index++) {
      if (Buffer[Index] != Check[Index]) {
        Report->State = ReadMismatch;
        return;
      }
    }
    Report->Size = First->Size;
    Report->State = ReadVerified;
    return;
  }
  Report->State = Required > Capacity ? ReadInvalidSize : ReadUnstable;
}

VIEWER_FIELD
ViewerField (BOOLEAN Mapped, CONST VIEWER_READ_REPORT *Report, CONST UINT8 *Buffer,
             UINTN Offset, UINT8 Width, UINT32 *Value)
{
  if (!Mapped) {
    return FieldUnmapped;
  }
  if (Report->State != ReadVerified) {
    return FieldNoSnapshot;
  }
  return ViewerValue (Buffer, Report->Size, Offset, Width, 0, Width * 8, Value) ?
         FieldValid : FieldInvalid;
}

BOOLEAN
ViewerValue (CONST UINT8 *Buffer, UINTN Size, UINTN Offset, UINT8 Width,
             UINT8 StartBit, UINT8 BitCount, UINT32 *Value)
{
  UINTN Index;
  UINT32 Result = 0;
  if (Buffer == NULL || Value == NULL || (Width != 1 && Width != 2 && Width != 4) ||
      Offset > Size || Width > Size - Offset || BitCount == 0 ||
      StartBit >= Width * 8 || BitCount > Width * 8 - StartBit) {
    return FALSE;
  }
  for (Index = 0; Index < Width; Index++) {
    Result |= (UINT32)Buffer[Offset + Index] << (Index * 8);
  }
  *Value = (Result >> StartBit) & (MAX_UINT32 >> (32 - BitCount));
  return TRUE;
}
