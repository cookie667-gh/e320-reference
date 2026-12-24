#include "Values.h"

STATIC BOOLEAN
VersionMatches (CONST UINT8 *Text, UINTN Length)
{
  STATIC CONST CHAR8 Version[] = "8NET37WW (1.21)";
  UINTN Index;
  if (Length != sizeof Version - 1 &&
      !(Length == sizeof Version && Text[Length - 2] == ' ' && Text[Length - 1] == ')')) {
    return FALSE;
  }
  for (Index = 0; Index < sizeof Version - 2; Index++) {
    if (Text[Index] != Version[Index]) {
      return FALSE;
    }
  }
  return Length == sizeof Version || Text[Length - 1] == ')';
}

BOOLEAN
ViewerProfile (CONST UINT8 *Table, UINTN Size)
{
  UINTN Begin = 0, End, Cursor;
  BOOLEAN Found = FALSE;
  if (Table == NULL) {
    return FALSE;
  }
  while (Begin < Size && Size - Begin >= 4) {
    UINT8 Type = Table[Begin], Length = Table[Begin + 1], Version;
    if (Length < 4 || Length > Size - Begin) {
      return FALSE;
    }
    End = Begin + Length;
    while (Size - End >= 2 && (Table[End] != 0 || Table[End + 1] != 0)) {
      End++;
    }
    if (Size - End < 2) {
      return FALSE;
    }
    if (Type == 127) {
      return Found;
    }
    if (Type == 0) {
      if (Found || Length < 6 || (Version = Table[Begin + 5]) == 0) {
        return FALSE;
      }
      Cursor = Begin + Length;
      while (Version > 1 && Cursor < End) {
        if (Table[Cursor++] == 0) {
          Version--;
        }
      }
      Begin = Cursor;
      while (Cursor < End && Table[Cursor] != 0) {
        Cursor++;
      }
      if (Version != 1 || !VersionMatches (Table + Begin, Cursor - Begin)) {
        return FALSE;
      }
      Found = TRUE;
    }
    Begin = End + 2;
  }
  return FALSE;
}

BOOLEAN
ViewerRead (EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid, UINT8 *Buffer, UINTN Size)
{
  UINT8 Check[775];
  UINTN First = Size, Second = Size, Index;
  UINT32 Attributes = 0, CheckAttributes = 0;
  if (Get == NULL || Buffer == NULL || Size == 0 || Size > sizeof Check ||
      Get (Name, Guid, &Attributes, &First, Buffer) != EFI_SUCCESS || First != Size ||
      Get (Name, Guid, &CheckAttributes, &Second, Check) != EFI_SUCCESS ||
      Second != Size || Attributes != CheckAttributes) {
    return FALSE;
  }
  for (Index = 0; Index < Size; Index++) {
    if (Buffer[Index] != Check[Index]) {
      return FALSE;
    }
  }
  return TRUE;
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
