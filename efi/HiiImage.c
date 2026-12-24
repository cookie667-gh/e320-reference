#include "HiiImage.h"

#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>

STATIC BOOLEAN
NotInstalled (EFI_STATUS Status)
{
  return Status == EFI_UNSUPPORTED || Status == EFI_NOT_FOUND;
}

STATIC BOOLEAN
ValidImage (HII_PROTOCOL_PROBE Probe, CONST MEMORY_SNAPSHOT *Map)
{
  CONST EFI_LOADED_IMAGE_PROTOCOL *Image = Probe.Interface;
  return !EFI_ERROR (Probe.Status) && ReadableProtocol (Map, Image, sizeof (*Image)) &&
         Image->Revision >= EFI_LOADED_IMAGE_PROTOCOL_REVISION;
}

HII_IMAGE_LINK
ResolveHiiImage (EFI_HANDLE Associated, HII_PROTOCOL_PROBE Binding, HII_PROTOCOL_PROBE Direct,
                 EFI_HANDLE_PROTOCOL Probe, CONST MEMORY_SNAPSHOT *Map)
{
  HII_IMAGE_LINK Link = {"unresolved", NULL, NULL, EFI_NOT_STARTED, NULL, NULL};
  CONST EFI_DRIVER_BINDING_PROTOCOL *Driver = Binding.Interface;
  BOOLEAN DirectValid = ValidImage (Direct, Map);
  HII_PROTOCOL_PROBE Target = {EFI_NOT_STARTED, NULL};

  if (!DirectValid && !NotInstalled (Direct.Status)) {
    Link.Reason = "direct-image-unverified";
    return Link;
  }
  if (NotInstalled (Binding.Status)) {
    if (DirectValid) {
      Link.State = "confirmed";
      Link.Via = "associated-handle";
      Link.Image = Direct.Interface;
      Link.ImageHandle = Associated;
    } else {
      Link.State = "unavailable";
      Link.Reason = "no-image-or-binding";
    }
    return Link;
  }
  if (EFI_ERROR (Binding.Status) || !ReadableProtocol (Map, Driver, sizeof (*Driver)) ||
      Driver->DriverBindingHandle != Associated || Driver->ImageHandle == NULL) {
    Link.Reason = "binding-unverified";
    return Link;
  }

  if (Driver->ImageHandle == Associated) {
    Target = Direct;
  } else {
    Target.Status = Probe (Driver->ImageHandle, &gEfiLoadedImageProtocolGuid, &Target.Interface);
  }
  Link.BindingImageStatus = Target.Status;
  if (!ValidImage (Target, Map)) {
    Link.Reason = "binding-image-unverified";
    return Link;
  }
  if (DirectValid && Driver->ImageHandle != Associated) {
    Link.State = "ambiguous";
    Link.Reason = "different-loaded-images";
    return Link;
  }
  Link.State = "confirmed";
  Link.Via = DirectValid ? "both" : "driver-binding";
  Link.Image = Target.Interface;
  Link.ImageHandle = Driver->ImageHandle;
  return Link;
}

CONST CHAR8 *
HiiImagePathKind (CONST EFI_LOADED_IMAGE_PROTOCOL *Image, CONST MEMORY_SNAPSHOT *Map)
{
  STATIC CONST EFI_GUID Advanced = {0xcfef94c4, 0x4167, 0x466a,
                                    {0x88, 0x93, 0x87, 0x79, 0x45, 0x9d, 0xfa, 0x86}};
  CONST EFI_DEVICE_PATH_PROTOCOL *Path = Image->FilePath;
  CONST EFI_DEVICE_PATH_PROTOCOL *End;
  EFI_GUID FileGuid;

  if (Path == NULL) {
    return "not-supplied";
  }
  if (!ReadableProtocol (Map, Path, sizeof (*Path))) {
    return "unreadable";
  }
  if (DevicePathType (Path) != MEDIA_DEVICE_PATH || DevicePathSubType (Path) != MEDIA_PIWG_FW_FILE_DP) {
    return "other";
  }
  if (DevicePathNodeLength (Path) != sizeof (MEDIA_FW_VOL_FILEPATH_DEVICE_PATH)) {
    return "unverified";
  }
  if (!ReadableProtocol (Map, Path, sizeof (MEDIA_FW_VOL_FILEPATH_DEVICE_PATH) + sizeof (*End))) {
    return "unreadable";
  }
  End = NextDevicePathNode (Path);
  if (!IsDevicePathEnd (End) || DevicePathNodeLength (End) != sizeof (*End)) {
    return "unverified";
  }
  CopyMem (&FileGuid, (CONST UINT8 *)Path + OFFSET_OF (MEDIA_FW_VOL_FILEPATH_DEVICE_PATH, FvFileName),
           sizeof (FileGuid));
  return CompareGuid (&FileGuid, &Advanced) ? "advanced-firmware-file" : "firmware-file";
}
