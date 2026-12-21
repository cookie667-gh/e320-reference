#ifndef E320_HII_IMAGE_H
#define E320_HII_IMAGE_H

#include "Inspector.h"
#include <Protocol/DriverBinding.h>
#include <Protocol/LoadedImage.h>

typedef struct {
  EFI_STATUS Status;
  VOID *Interface;
} HII_PROTOCOL_PROBE;

typedef struct {
  CONST CHAR8 *State;
  CONST CHAR8 *Via;
  CONST CHAR8 *Reason;
  EFI_STATUS BindingImageStatus;
  EFI_HANDLE ImageHandle;
  CONST EFI_LOADED_IMAGE_PROTOCOL *Image;
} HII_IMAGE_LINK;

HII_IMAGE_LINK
ResolveHiiImage (EFI_HANDLE Associated, HII_PROTOCOL_PROBE Binding, HII_PROTOCOL_PROBE Direct,
                 EFI_HANDLE_PROTOCOL Probe, CONST MEMORY_SNAPSHOT *Map);

CONST CHAR8 *
HiiImagePathKind (CONST EFI_LOADED_IMAGE_PROTOCOL *Image, CONST MEMORY_SNAPSHOT *Map);

#endif
