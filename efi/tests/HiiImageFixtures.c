#include "../HiiImage.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/UefiLib.h>

STATIC EFI_HANDLE mAssociated = (EFI_HANDLE)1;
STATIC EFI_HANDLE mOther = (EFI_HANDLE)2;
STATIC EFI_LOADED_IMAGE_PROTOCOL mDirectImage = {.Revision = EFI_LOADED_IMAGE_PROTOCOL_REVISION};
STATIC EFI_LOADED_IMAGE_PROTOCOL mTargetImage = {.Revision = EFI_LOADED_IMAGE_PROTOCOL_REVISION};

STATIC EFI_STATUS EFIAPI
FixtureProbe (EFI_HANDLE Handle, EFI_GUID *Guid, VOID **Interface)
{
  if (Handle != mOther || !CompareGuid (Guid, &gEfiLoadedImageProtocolGuid)) {
    return EFI_NOT_FOUND;
  }
  *Interface = &mTargetImage;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
CheckAssociations (CONST MEMORY_SNAPSHOT *Map)
{
  EFI_DRIVER_BINDING_PROTOCOL Separate = {.ImageHandle = mOther, .DriverBindingHandle = mAssociated};
  EFI_DRIVER_BINDING_PROTOCOL Same = {.ImageHandle = mAssociated, .DriverBindingHandle = mAssociated};
  EFI_DRIVER_BINDING_PROTOCOL Mismatch = {.ImageHandle = mOther, .DriverBindingHandle = mOther};
  EFI_DRIVER_BINDING_PROTOCOL MissingTarget = {.ImageHandle = (EFI_HANDLE)3, .DriverBindingHandle = mAssociated};
  CONST struct {
    CONST CHAR8 *Name;
    HII_PROTOCOL_PROBE Binding;
    HII_PROTOCOL_PROBE Direct;
    CONST CHAR8 *State;
    CONST CHAR8 *Via;
    EFI_STATUS TargetStatus;
    EFI_HANDLE Expected;
  } Cases[] = {
    {"direct", {EFI_UNSUPPORTED, NULL}, {EFI_SUCCESS, &mDirectImage},
     "confirmed", "associated-handle", EFI_NOT_STARTED, mAssociated},
    {"binding", {EFI_SUCCESS, &Separate}, {EFI_UNSUPPORTED, NULL},
     "confirmed", "driver-binding", EFI_SUCCESS, mOther},
    {"both", {EFI_SUCCESS, &Same}, {EFI_SUCCESS, &mDirectImage},
     "confirmed", "both", EFI_SUCCESS, mAssociated},
    {"neither", {EFI_UNSUPPORTED, NULL}, {EFI_NOT_FOUND, NULL},
     "unavailable", NULL, EFI_NOT_STARTED, NULL},
    {"conflict", {EFI_SUCCESS, &Separate}, {EFI_SUCCESS, &mDirectImage},
     "ambiguous", NULL, EFI_SUCCESS, NULL},
    {"wrong-owner", {EFI_SUCCESS, &Mismatch}, {EFI_UNSUPPORTED, NULL},
     "unresolved", NULL, EFI_NOT_STARTED, NULL},
    {"missing-target", {EFI_SUCCESS, &MissingTarget}, {EFI_UNSUPPORTED, NULL},
     "unresolved", NULL, EFI_NOT_FOUND, NULL},
    {"direct-with-missing-target", {EFI_SUCCESS, &MissingTarget}, {EFI_SUCCESS, &mDirectImage},
     "unresolved", NULL, EFI_NOT_FOUND, NULL},
    {"null-binding", {EFI_SUCCESS, NULL}, {EFI_SUCCESS, &mDirectImage},
     "unresolved", NULL, EFI_NOT_STARTED, NULL},
    {"null-image", {EFI_UNSUPPORTED, NULL}, {EFI_SUCCESS, NULL},
     "unresolved", NULL, EFI_NOT_STARTED, NULL},
    {"probe-error", {EFI_UNSUPPORTED, NULL}, {EFI_DEVICE_ERROR, NULL},
     "unresolved", NULL, EFI_NOT_STARTED, NULL},
  };
  UINTN Index;
  HII_IMAGE_LINK Link;

  for (Index = 0; Index < ARRAY_SIZE (Cases); Index++) {
    Link = ResolveHiiImage (mAssociated, Cases[Index].Binding, Cases[Index].Direct, FixtureProbe, Map);
    if (AsciiStrCmp (Link.State, Cases[Index].State) != 0 || Link.ImageHandle != Cases[Index].Expected ||
        (Link.Image == NULL) != (Cases[Index].Expected == NULL) ||
        Link.BindingImageStatus != Cases[Index].TargetStatus || (Link.Via == NULL) != (Cases[Index].Via == NULL) ||
        (Link.Via != NULL && AsciiStrCmp (Link.Via, Cases[Index].Via) != 0) ||
        (Link.Image == NULL && Link.Reason == NULL)) {
      Print (L"E320_DRIVER_ERROR %a\n", Cases[Index].Name);
      return EFI_COMPROMISED_DATA;
    }
    Print (L"E320_DRIVER_CASE %a\n", Cases[Index].Name);
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
CheckPaths (CONST MEMORY_SNAPSHOT *Map)
{
  STATIC struct {
    MEDIA_FW_VOL_FILEPATH_DEVICE_PATH File;
    EFI_DEVICE_PATH_PROTOCOL End;
  } Path = {
    {{MEDIA_DEVICE_PATH, MEDIA_PIWG_FW_FILE_DP, {20, 0}},
     {0xcfef94c4, 0x4167, 0x466a, {0x88, 0x93, 0x87, 0x79, 0x45, 0x9d, 0xfa, 0x86}}},
    {END_DEVICE_PATH_TYPE, END_ENTIRE_DEVICE_PATH_SUBTYPE, {4, 0}},
  };
  CONST struct {
    CONST CHAR8 *Expected;
    EFI_DEVICE_PATH_PROTOCOL *FilePath;
    UINT8 NodeLength;
    UINT8 Terminator;
    BOOLEAN Known;
  } Cases[] = {
    {"advanced-firmware-file", &Path.File.Header, 20, END_ENTIRE_DEVICE_PATH_SUBTYPE, TRUE},
    {"firmware-file", &Path.File.Header, 20, END_ENTIRE_DEVICE_PATH_SUBTYPE, FALSE},
    {"unverified", &Path.File.Header, 19, END_ENTIRE_DEVICE_PATH_SUBTYPE, TRUE},
    {"unverified", &Path.File.Header, 20, END_INSTANCE_DEVICE_PATH_SUBTYPE, TRUE},
    {"unreadable", (EFI_DEVICE_PATH_PROTOCOL *)1, 20, END_ENTIRE_DEVICE_PATH_SUBTYPE, TRUE},
    {"not-supplied", NULL, 20, END_ENTIRE_DEVICE_PATH_SUBTYPE, TRUE},
  };
  UINTN Index;
  EFI_LOADED_IMAGE_PROTOCOL Image = {0};

  for (Index = 0; Index < ARRAY_SIZE (Cases); Index++) {
    Image.FilePath = Cases[Index].FilePath;
    Path.File.Header.Length[0] = Cases[Index].NodeLength;
    Path.File.FvFileName.Data1 = Cases[Index].Known ? 0xcfef94c4 : 0;
    Path.End.SubType = Cases[Index].Terminator;
    if (AsciiStrCmp (HiiImagePathKind (&Image, Map), Cases[Index].Expected) != 0) {
      Print (L"E320_DRIVER_ERROR path-%u\n", Index);
      return EFI_COMPROMISED_DATA;
    }
    Print (L"E320_DRIVER_CASE path-%u\n", Index);
  }
  return EFI_SUCCESS;
}

EFI_STATUS CheckAdvancedFixtures (VOID);

EFI_STATUS EFIAPI
UefiMain (EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
  MEMORY_SNAPSHOT Map = MemorySnapshot ();
  EFI_STATUS Status = CheckAssociations (&Map);
  if (!EFI_ERROR (Status)) {
    Status = CheckPaths (&Map);
  }
  if (!EFI_ERROR (Status)) {
    Status = CheckAdvancedFixtures ();
  }
  if (!EFI_ERROR (Status)) {
    Print (L"E320_DRIVER_COMPLETE\n");
  } else {
    Print (L"E320_DRIVER_ERROR fixtures failed\n");
  }
  // The host stops this disposable VM at the final console line.
  CpuDeadLoop ();
  return Status;
}
