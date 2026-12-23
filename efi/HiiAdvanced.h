#ifndef E320_HII_ADVANCED_H
#define E320_HII_ADVANCED_H

#include "Inspector.h"
#include <Protocol/HiiDatabase.h>

typedef struct {
  EFI_HII_HANDLE Handle;
  UINT32 Types;
  BOOLEAN InAll;
  EFI_STATUS DriverStatus;
  EFI_HANDLE DriverHandle;
} HII_ENTRY;

VOID
WriteLenovoAdvanced (JSON_OUTPUT *Output, CONST HII_ENTRY *Entries, UINTN Count, BOOLEAN InventoryComplete,
                     EFI_LOCATE_HANDLE_BUFFER Locate, EFI_HANDLE_PROTOCOL GetInterface);

#endif
