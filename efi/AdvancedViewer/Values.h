#ifndef E320_VIEWER_VALUES_H
#define E320_VIEWER_VALUES_H
#include <Uefi.h>

BOOLEAN ViewerProfile (CONST UINT8 *Table, UINTN Size, UINTN Count);
#define VIEWER_VARIABLE_LIMIT 4096
#define VIEWER_SETUP_MINIMUM  735
#define VIEWER_SYSTEM_MINIMUM 21

UINTN ViewerRead (EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid, UINT8 *Buffer,
                  UINTN Capacity, UINTN Minimum);
BOOLEAN ViewerValue (CONST UINT8 *Buffer, UINTN Size, UINTN Offset, UINT8 Width,
                     UINT8 StartBit, UINT8 BitCount, UINT32 *Value);

#endif
