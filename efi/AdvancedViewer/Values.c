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

BOOLEAN
ViewerProfile (CONST UINT8 *Table, UINTN Size, UINTN Count)
{
  UINTN Begin = 0, Seen = 0;
  BOOLEAN Found = FALSE;
  if (Table == NULL) {
    return FALSE;
  }
  while (Size - Begin >= 4 && Seen < Count) {
    UINT8 Type = Table[Begin], Length = Table[Begin + 1];
    UINTN Strings, End;
    if (Length < 4 || Length > Size - Begin) {
      return FALSE;
    }
    Strings = End = Begin + Length;
    while (Size - End >= 2 && (Table[End] != 0 || Table[End + 1] != 0)) {
      End++;
    }
    if (Size - End < 2) {
      return FALSE;
    }
    Seen++;
    if (Type == 127) {
      return Found && Length == 4 && End == Strings &&
             End + 2 == Size && Seen == Count;
    }
    if (Type == 0) {
      UINTN Index = 0, Cursor = Strings;
      BOOLEAN Matched = FALSE;
      if (Found || Length < 0x12 || Table[Begin + 5] == 0) {
        return FALSE;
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
      if (!Matched || Table[Begin + 4] > Index || Table[Begin + 8] > Index) {
        return FALSE;
      }
      Found = TRUE;
    }
    Begin = End + 2;
  }
  return FALSE;
}

UINTN
ViewerRead (EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid, UINT8 *Buffer,
            UINTN Capacity, UINTN Minimum)
{
  UINT8 Check[VIEWER_VARIABLE_LIMIT];
  UINTN Required = 0;
  EFI_STATUS Status;
  if (Get == NULL || Buffer == NULL || Minimum == 0 || Minimum > Capacity ||
      Capacity > VIEWER_VARIABLE_LIMIT ||
      Get (Name, Guid, NULL, &Required, NULL) != EFI_BUFFER_TOO_SMALL) {
    return 0;
  }
  for (UINTN Attempt = 0; Attempt < 3; Attempt++) {
    UINTN First = Required, Second;
    UINT32 Attributes = 0, CheckAttributes = 0;
    if (Required < Minimum || Required > Capacity) {
      return 0;
    }
    for (UINTN Index = 0; Index < First; Index++) {
      Buffer[Index] = 0xA5;
    }
    Status = Get (Name, Guid, &Attributes, &First, Buffer);
    if (Status == EFI_BUFFER_TOO_SMALL && First > Required) {
      Required = First;
      continue;
    }
    if (Status != EFI_SUCCESS || First < Minimum || First > Required) {
      return 0;
    }

    Second = First;
    for (UINTN Index = 0; Index < Second; Index++) {
      Check[Index] = 0x5A;
    }
    Status = Get (Name, Guid, &CheckAttributes, &Second, Check);
    if (Status == EFI_BUFFER_TOO_SMALL && Second > First) {
      Required = Second;
      continue;
    }
    if (Status != EFI_SUCCESS || First != Second || Attributes != CheckAttributes) {
      return 0;
    }
    for (UINTN Index = 0; Index < First; Index++) {
      if (Buffer[Index] != Check[Index]) {
        return 0;
      }
    }
    return First;
  }
  return 0;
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
