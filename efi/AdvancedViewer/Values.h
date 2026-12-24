#ifndef E320_VIEWER_VALUES_H
#define E320_VIEWER_VALUES_H
#include <Uefi.h>

BOOLEAN ViewerProfile (CONST UINT8 *Table, UINTN Size, UINTN Count);
BOOLEAN ViewerRead (EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid, UINT8 *Buffer, UINTN Size);
BOOLEAN ViewerValue (CONST UINT8 *Buffer, UINTN Size, UINTN Offset, UINT8 Width,
                     UINT8 StartBit, UINT8 BitCount, UINT32 *Value);

#endif
