#include "Inspector.h"
#include "HiiImage.h"
#include "HiiAdvanced.h"
#if INSPECTOR_HII_LANGUAGES
#if INSPECTOR_VM_EXPORT
#error HII language inventory cannot be combined with package export
#endif
#include "HiiLanguages.h"
#endif

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/ComponentName.h>
#include <Protocol/ComponentName2.h>
#include <Protocol/DevicePath.h>
#include <Protocol/DriverBinding.h>
#include <Protocol/FormBrowser2.h>
#include <Protocol/HiiConfigAccess.h>
#include <Protocol/HiiConfigKeyword.h>
#include <Protocol/HiiConfigRouting.h>
#include <Protocol/HiiDatabase.h>
#include <Protocol/HiiFont.h>
#include <Protocol/HiiImage.h>
#include <Protocol/HiiImageEx.h>
#include <Protocol/HiiImageDecoder.h>
#include <Protocol/HiiPackageList.h>
#include <Protocol/HiiPopup.h>
#include <Protocol/HiiString.h>
#include <Protocol/LoadedImage.h>

#define HII_STRINGS_INDEX 2
#define HII_HANDLE_LIMIT 256
#define HII_TABLE_LIMIT 1024
#define HII_LIST_LIMIT (2U * 1024U * 1024U)
#define HII_TOTAL_LIMIT (16U * 1024U * 1024U)

typedef struct {
  UINT8 Type;
  CONST CHAR8 *Name;
} HII_PACKAGE_TYPE;

STATIC CONST HII_PACKAGE_TYPE mTypes[] = {
  {EFI_HII_PACKAGE_FORMS, "forms"},
  {EFI_HII_PACKAGE_TYPE_GUID, "guid"},
  [HII_STRINGS_INDEX] = {EFI_HII_PACKAGE_STRINGS, "strings"},
  {EFI_HII_PACKAGE_FONTS, "fonts"},
  {EFI_HII_PACKAGE_IMAGES, "images"},
  {EFI_HII_PACKAGE_SIMPLE_FONTS, "simple_fonts"},
  {EFI_HII_PACKAGE_DEVICE_PATH, "device_path"},
  {EFI_HII_PACKAGE_KEYBOARD_LAYOUT, "keyboard_layout"},
  {EFI_HII_PACKAGE_ANIMATIONS, "animations"},
};

typedef struct {
  EFI_STATUS Status;
  UINTN Count;
  BOOLEAN Attempted;
} HII_QUERY;

typedef struct {
  CONST CHAR8 *Name;
  EFI_GUID *Guid;
} HII_PROTOCOL;

STATIC CONST HII_PROTOCOL mProtocols[] = {
  {"database", &gEfiHiiDatabaseProtocolGuid},
  {"string", &gEfiHiiStringProtocolGuid},
  {"font", &gEfiHiiFontProtocolGuid},
  {"image", &gEfiHiiImageProtocolGuid},
  {"image_ex", &gEfiHiiImageExProtocolGuid},
  {"image_decoder", &gEfiHiiImageDecoderProtocolGuid},
  {"popup", &gEfiHiiPopupProtocolGuid},
  {"config_routing", &gEfiHiiConfigRoutingProtocolGuid},
  {"config_access", &gEfiHiiConfigAccessProtocolGuid},
  {"config_keyword_handler", &gEfiConfigKeywordHandlerProtocolGuid},
  {"form_browser_2", &gEfiFormBrowser2ProtocolGuid},
  {"package_list", &gEfiHiiPackageListProtocolGuid},
};

STATIC CONST HII_PROTOCOL mDriverProtocols[] = {
  {"driver_binding", &gEfiDriverBindingProtocolGuid},
  {"component_name", &gEfiComponentNameProtocolGuid},
  {"component_name_2", &gEfiComponentName2ProtocolGuid},
  {"device_path", &gEfiDevicePathProtocolGuid},
  {"loaded_image", &gEfiLoadedImageProtocolGuid},
  {"loaded_image_device_path", &gEfiLoadedImageDevicePathProtocolGuid},
  {"package_list", &gEfiHiiPackageListProtocolGuid},
};

STATIC EFI_STATUS
List (EFI_HII_DATABASE_PROTOCOL *Database, UINT8 Type, EFI_HII_HANDLE *Handles, UINTN *Count)
{
  UINTN Size = 0, Capacity, Index, Scan;
  EFI_STATUS Status;
  *Count = 0;
  Status = Database->ListPackageLists (Database, Type, NULL, &Size, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    return Status == EFI_SUCCESS && Size != 0 ? EFI_COMPROMISED_DATA : Status;
  }
  if (Size == 0 || Size % sizeof (*Handles) != 0 || Size > HII_HANDLE_LIMIT * sizeof (*Handles)) {
    return EFI_BAD_BUFFER_SIZE;
  }
  Capacity = Size;
  ZeroMem (Handles, Capacity);
  Status = Database->ListPackageLists (Database, Type, NULL, &Size, Handles);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  if (Size > Capacity || Size % sizeof (*Handles) != 0) {
    return EFI_COMPROMISED_DATA;
  }
  for (Index = 0; Index < Size / sizeof (*Handles); Index++) {
    if (Handles[Index] == NULL) {
      return EFI_COMPROMISED_DATA;
    }
    for (Scan = 0; Scan < Index; Scan++) {
      if (Handles[Scan] == Handles[Index]) {
        return EFI_COMPROMISED_DATA;
      }
    }
  }
  *Count = Size / sizeof (*Handles);
  return Status;
}

STATIC HII_QUERY
Collect (EFI_HII_DATABASE_PROTOCOL *Database, EFI_STATUS ListStatus, UINT8 Type, UINT32 Bit,
         HII_ENTRY *Entries, UINTN *EntryCount, BOOLEAN *Truncated)
{
  EFI_HII_HANDLE Handles[HII_HANDLE_LIMIT];
  HII_QUERY Query = {ListStatus, 0, FALSE};
  UINTN Index, Position;
  if (EFI_ERROR (ListStatus)) {
    return Query;
  }
  Query.Attempted = TRUE;
  Query.Status = List (Database, Type, Handles, &Query.Count);
  if (Query.Status == EFI_BAD_BUFFER_SIZE || Query.Status == EFI_BUFFER_TOO_SMALL) {
    *Truncated = TRUE;
  }
  for (Index = 0; Index < Query.Count; Index++) {
    for (Position = 0; Position < *EntryCount && Entries[Position].Handle != Handles[Index]; Position++) {
    }
    if (Position == *EntryCount) {
      if (*EntryCount == HII_HANDLE_LIMIT) {
        *Truncated = TRUE;
        continue;
      }
      Entries[Position].Handle = Handles[Index];
      Entries[Position].Types = 0;
      Entries[Position].InAll = FALSE;
      (*EntryCount)++;
    }
    Entries[Position].Types |= Bit;
    if (Type == EFI_HII_PACKAGE_TYPE_ALL) {
      Entries[Position].InAll = TRUE;
    }
  }
  return Query;
}

STATIC BOOLEAN
KnownCount (HII_QUERY Query)
{
  return Query.Attempted && (!EFI_ERROR (Query.Status) || Query.Status == EFI_NOT_FOUND);
}

STATIC VOID
WriteQuery (JSON_OUTPUT *Output, CONST HII_PACKAGE_TYPE *Type, HII_QUERY Query)
{
  Out (Output, "{\"type\":%u,\"name\":\"%a\",\"status\":", Type->Type, Type->Name);
  JsonStatus (Output, Query.Status);
  Out (Output, ",\"attempted\":%a", Query.Attempted ? "true" : "false");
  if (Type->Type == EFI_HII_PACKAGE_TYPE_GUID) {
    Out (Output, ",\"reason\":\"guid-selector-required\"");
  }
  if (KnownCount (Query)) {
    Out (Output, ",\"handle_count\":%u}", Query.Count);
  } else {
    Out (Output, ",\"handle_count\":null}");
  }
}

STATIC VOID
WriteProbe (JSON_OUTPUT *Output, CONST HII_PROTOCOL *Protocol, EFI_STATUS Status, CONST VOID *Interface)
{
  Out (Output, "{\"name\":\"%a\",\"guid\":\"%g\",\"status\":", Protocol->Name, Protocol->Guid);
  JsonStatus (Output, Status);
  Out (Output, ",\"interface_nonnull\":%a}", EFI_ERROR (Status) ? "null" : Interface == NULL ? "false" : "true");
}

STATIC VOID
WriteTableSource (JSON_OUTPUT *Output, CONST EFI_SYSTEM_TABLE *SystemTable, CONST HII_PROTOCOL *Protocol)
{
  UINTN Index, Matches = 0, NonNull = 0;
  BOOLEAN Readable = SystemTable->ConfigurationTable != NULL || SystemTable->NumberOfTableEntries == 0;
  BOOLEAN Complete = Readable && SystemTable->NumberOfTableEntries <= HII_TABLE_LIMIT;
  CONST CHAR8 *State;
  for (Index = 0; Readable && Index < MIN (SystemTable->NumberOfTableEntries, HII_TABLE_LIMIT); Index++) {
    CONST EFI_CONFIGURATION_TABLE *Entry = &SystemTable->ConfigurationTable[Index];
    if (CompareGuid (&Entry->VendorGuid, Protocol->Guid)) {
      Matches++;
      if (Entry->VendorTable != NULL) {
        NonNull++;
      }
    }
  }
  if (Matches > 1) {
    State = "ambiguous";
  } else if (!Complete) {
    State = "indeterminate";
  } else if (Matches == 0) {
    State = "not-published";
  } else {
    State = NonNull == 0 ? "null-interface" : "published-pointer";
  }
  Out (Output, "{\"guid\":\"%g\",\"state\":\"%a\",\"scan_complete\":%a,\"matches_observed\":%u,"
       "\"nonnull_observed\":%u,\"contents\":\"not-inspected\"}", Protocol->Guid, State,
       Complete ? "true" : "false", Matches, NonNull);
}

STATIC VOID
WriteSources (JSON_OUTPUT *Output, CONST EFI_SYSTEM_TABLE *SystemTable)
{
  STATIC CONST HII_PROTOCOL DatabaseTable = {"hii_database_snapshot", &gEfiHiiDatabaseProtocolGuid};
  STATIC CONST HII_PROTOCOL ConfigTable = {"hii_config_snapshot", &gEfiHiiConfigRoutingProtocolGuid};
  UINTN Index;
  EFI_STATUS Status;
  VOID *Interface;
  Out (Output, ",\"protocols\":[");
  for (Index = 0; Index < ARRAY_SIZE (mProtocols); Index++) {
#if INSPECTOR_HII_LANGUAGES
    if (mProtocols[Index].Guid == &gEfiHiiStringProtocolGuid) {
      Status = Output->StringService.Status;
      Interface = Output->StringService.Interface;
    } else
#endif
    {
      Interface = NULL;
      Status = gBS->LocateProtocol (mProtocols[Index].Guid, NULL, &Interface);
    }
    if (Index != 0) {
      Out (Output, ",");
    }
    WriteProbe (Output, &mProtocols[Index], Status, Interface);
  }
  Out (Output, "],\"sources\":{\"database_snapshot\":");
  WriteTableSource (Output, SystemTable, &DatabaseTable);
  Out (Output, ",\"config_snapshot\":");
  WriteTableSource (Output, SystemTable, &ConfigTable);
  Out (Output, ",\"package_list_resources\":\"presence-only\"}");
}

typedef struct {
  MEMORY_SNAPSHOT Map;
  EFI_HANDLE Handles[HII_HANDLE_LIMIT];
  UINTN Count;
} HII_IMAGES;

STATIC VOID
WriteImageLink (JSON_OUTPUT *Output, EFI_HANDLE Driver, HII_PROTOCOL_PROBE Binding,
                HII_PROTOCOL_PROBE Direct, HII_IMAGES *Images)
{
  HII_IMAGE_LINK Link;
  UINTN Index;

  Out (Output, ",\"image_association\":");
  if (Driver == NULL) {
    Out (Output, "{\"state\":\"not-probed\"}");
    return;
  }
  Link = ResolveHiiImage (Driver, Binding, Direct, gBS->HandleProtocol, &Images->Map);
  Out (Output, "{\"state\":\"%a\",\"binding_image_status\":", Link.State);
  JsonStatus (Output, Link.BindingImageStatus);
  if (Link.Image == NULL) {
    Out (Output, ",\"reason\":\"%a\",\"image_id\":null}", Link.Reason);
    return;
  }
  for (Index = 0; Index < Images->Count && Images->Handles[Index] != Link.ImageHandle; Index++) {
  }
  // At most one new image is recorded per entry in the bounded HII list.
  if (Index == Images->Count) {
    Images->Handles[Images->Count++] = Link.ImageHandle;
  }
  Out (Output, ",\"via\":\"%a\",\"image_id\":%u,\"image_path_kind\":\"%a\"}",
       Link.Via, Index, HiiImagePathKind (Link.Image, &Images->Map));
}

STATIC VOID
WriteDriver (JSON_OUTPUT *Output, EFI_HII_DATABASE_PROTOCOL *Database, EFI_STATUS DatabaseStatus,
             HII_ENTRY *Entry, HII_IMAGES *Images)
{
  EFI_HANDLE Driver = NULL;
  VOID *Interface = NULL;
  EFI_STATUS Status = DatabaseStatus, Probe = EFI_NOT_STARTED;
  HII_PROTOCOL_PROBE Binding = {EFI_NOT_STARTED, NULL}, Direct = {EFI_NOT_STARTED, NULL};
  UINTN Index;
  if (!EFI_ERROR (Status)) {
    Status = Database->GetPackageListHandle == NULL ? EFI_UNSUPPORTED :
      Database->GetPackageListHandle (Database, Entry->Handle, &Driver);
  }
  Entry->DriverStatus = Status;
  Entry->DriverHandle = EFI_ERROR (Status) ? NULL : Driver;
  Out (Output, ",\"driver_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"driver_association\":{\"state\":\"%a\",\"protocols\":",
       EFI_ERROR (Status) ? "unresolved" : Driver == NULL ? "no-driver-handle" : "database-associated");
  if (EFI_ERROR (Status) || Driver == NULL) {
    Out (Output, "null");
    Driver = NULL;
  } else {
    Out (Output, "[");
    for (Index = 0; Index < ARRAY_SIZE (mDriverProtocols); Index++) {
      Interface = NULL;
      Probe = gBS->HandleProtocol (Driver, mDriverProtocols[Index].Guid, &Interface);
      if (Index != 0) {
        Out (Output, ",");
      }
      WriteProbe (Output, &mDriverProtocols[Index], Probe, Interface);
      if (mDriverProtocols[Index].Guid == &gEfiDriverBindingProtocolGuid) {
        Binding = (HII_PROTOCOL_PROBE) {Probe, Interface};
      } else if (mDriverProtocols[Index].Guid == &gEfiLoadedImageProtocolGuid) {
        Direct = (HII_PROTOCOL_PROBE) {Probe, Interface};
      }
    }
    Out (Output, "]");
    Interface = NULL;
    Probe = gBS->HandleProtocol (Driver, &gEfiHiiConfigAccessProtocolGuid, &Interface);
  }
  WriteImageLink (Output, Driver, Binding, Direct, Images);
  Out (Output, "},\"config_access_status\":");
  JsonStatus (Output, Probe);
  Out (Output, ",\"config_access_interface_nonnull\":%a",
       EFI_ERROR (Probe) ? "null" : Interface == NULL ? "false" : "true");
}

#if INSPECTOR_VM_EXPORT
STATIC VOID
WritePackages (JSON_OUTPUT *Output, EFI_HII_PACKAGE_LIST_HEADER *Package, UINTN Size)
{
  CONST UINT8 *Data = (CONST UINT8 *)Package;
  UINTN Offset = sizeof (*Package), Length;
  UINT8 Type;
  EFI_STATUS Status = EFI_COMPROMISED_DATA;
  Out (Output, ",\"packages\":[");
  if (ReadUnaligned32 ((CONST UINT32 *)(Data + 16)) == Size) {
    while (Size - Offset >= 4 && !EFI_ERROR (Output->Status)) {
      Length = Data[Offset] | ((UINTN)Data[Offset + 1] << 8) | ((UINTN)Data[Offset + 2] << 16);
      Type = Data[Offset + 3];
      if (Length < 4 || Length > Size - Offset) {
        break;
      }
      Out (Output, "%a{\"offset\":%u,\"type\":%u,\"bytes\":%u}",
           Offset == sizeof (*Package) ? "" : ",", Offset, Type, Length);
      Offset += Length;
      if (Type == EFI_HII_PACKAGE_END) {
        if (Offset == Size && Length == 4) {
          Status = EFI_SUCCESS;
        }
        break;
      }
    }
  }
  Out (Output, "],\"package_bounds_status\":");
  JsonStatus (Output, Status);
}

STATIC EFI_STATUS
Export (EFI_HII_DATABASE_PROTOCOL *Database, EFI_HII_HANDLE Handle, UINTN Budget,
        EFI_HII_PACKAGE_LIST_HEADER **Package, UINTN *Size)
{
  EFI_STATUS Status;
  UINTN Capacity;
  *Package = NULL;
  *Size = 0;
  Status = Database->ExportPackageLists (Database, Handle, Size, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    return Status == EFI_SUCCESS ? EFI_COMPROMISED_DATA : Status;
  }
  if (*Size < sizeof (EFI_HII_PACKAGE_LIST_HEADER) || *Size > HII_LIST_LIMIT || *Size > Budget) {
    return EFI_BAD_BUFFER_SIZE;
  }
  Capacity = *Size;
  *Package = AllocatePool (Capacity);
  if (*Package == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  Status = Database->ExportPackageLists (Database, Handle, Size, *Package);
  if (!EFI_ERROR (Status) && (*Size < sizeof (**Package) || *Size > Capacity)) {
    Status = EFI_COMPROMISED_DATA;
  }
  return Status;
}
#endif

VOID
WriteHii (JSON_OUTPUT *Output, CONST EFI_SYSTEM_TABLE *SystemTable, EFI_FILE_PROTOCOL *Directory)
{
  STATIC CONST HII_PACKAGE_TYPE AllType = {EFI_HII_PACKAGE_TYPE_ALL, "all"};
  EFI_HII_DATABASE_PROTOCOL *Database = NULL;
  HII_ENTRY Entries[HII_HANDLE_LIMIT];
  HII_IMAGES Images;
  HII_QUERY All, Queries[ARRAY_SIZE (mTypes)];
  UINTN Count = 0, Index, TypeIndex;
  BOOLEAN Truncated = FALSE, TypeOnly = FALSE;
  EFI_STATUS Status, ListStatus;
#if INSPECTOR_VM_EXPORT
  UINTN Remaining = HII_TOTAL_LIMIT;
#else
  (VOID) Directory;
#endif

  Status = gBS->LocateProtocol (&gEfiHiiDatabaseProtocolGuid, NULL, (VOID **)&Database);
  if (!EFI_ERROR (Status) && Database == NULL) {
    Status = EFI_UNSUPPORTED;
  }
  ListStatus = Status;
  if (!EFI_ERROR (Status) && Database->ListPackageLists == NULL) {
    ListStatus = EFI_UNSUPPORTED;
  }

  All = Collect (Database, ListStatus, AllType.Type, 0, Entries, &Count, &Truncated);
  for (TypeIndex = 0; TypeIndex < ARRAY_SIZE (mTypes); TypeIndex++) {
    if (mTypes[TypeIndex].Type == EFI_HII_PACKAGE_TYPE_GUID) {
      // UEFI requires a GUID argument for this filter. There is no wildcard selector.
      Queries[TypeIndex] = (HII_QUERY) {EFI_UNSUPPORTED, 0, FALSE};
    } else {
      Queries[TypeIndex] = Collect (Database, ListStatus, mTypes[TypeIndex].Type, (UINT32) (1U << TypeIndex),
                                    Entries, &Count, &Truncated);
    }
  }
  for (Index = 0; Index < Count; Index++) {
    TypeOnly = TypeOnly || !Entries[Index].InAll;
  }

  Out (Output, "\"hii\":{\"inventory_version\":2,\"database_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"all_status\":");
  JsonStatus (Output, All.Status);
  Out (Output, ",\"forms_status\":");
  JsonStatus (Output, Queries[0].Status);
  Out (Output, ",\"forms_count\":%u,\"observed_handle_count\":%u,\"truncated\":%a,"
       "\"type_only_handles_observed\":%a,\"capture_policy\":\"%a\",\"package_type_queries\":[",
       Queries[0].Count, Count, Truncated ? "true" : "false", TypeOnly ? "true" : "false",
       INSPECTOR_VM_EXPORT ? "ovmf-tcg-only" : "blocked-pending-export-callback-audit");
  WriteQuery (Output, &AllType, All);
  for (TypeIndex = 0; TypeIndex < ARRAY_SIZE (mTypes); TypeIndex++) {
    Out (Output, ",");
    WriteQuery (Output, &mTypes[TypeIndex], Queries[TypeIndex]);
  }
  Out (Output, "]");
  WriteSources (Output, SystemTable);
  Out (Output, ",\"lists\":[");
  Images.Count = 0;
#if INSPECTOR_HII_LANGUAGES
  Images.Map = Count != 0 || (Output->StringService.Status == EFI_SUCCESS && Output->StringService.Interface != NULL) ?
               MemorySnapshot () : (MEMORY_SNAPSHOT) {0};
#else
  Images.Map = Count != 0 ? MemorySnapshot () : (MEMORY_SNAPSHOT) {0};
#endif
  for (Index = 0; Index < Count && !EFI_ERROR (Output->Status); Index++) {
    UINT32 Types = Entries[Index].Types;
    CONST CHAR8 *Separator = "";
    Out (Output, "%a{\"id\":%u,\"all_member\":%a,\"forms\":%a,\"package_types\":[",
         Index ? "," : "", Index, !KnownCount (All) ? "null" : Entries[Index].InAll ? "true" : "false",
         (Types & 1) != 0 ? "true" : KnownCount (Queries[0]) ? "false" : "null");
    for (TypeIndex = 0; TypeIndex < ARRAY_SIZE (mTypes); TypeIndex++) {
      if ((Types & (1U << TypeIndex)) != 0) {
        Out (Output, "%a%u", Separator, mTypes[TypeIndex].Type);
        Separator = ",";
      }
    }
    Out (Output, "]");
    WriteDriver (Output, Database, Status, &Entries[Index], &Images);
#if INSPECTOR_VM_EXPORT
    // Keep the VM export scope limited to ALL, with FORMS as the original fallback.
    if ((!EFI_ERROR (All.Status) && Entries[Index].InAll) ||
        (EFI_ERROR (All.Status) && (Types & 1) != 0)) {
      EFI_HII_PACKAGE_LIST_HEADER *Package = NULL;
      UINTN Size = 0;
      CHAR16 FileName[24];
      EFI_STATUS ExportStatus, FileStatus = EFI_NOT_STARTED;
      ExportStatus = Database->ExportPackageLists == NULL ? EFI_UNSUPPORTED :
        Export (Database, Entries[Index].Handle, Remaining, &Package, &Size);
      if (!EFI_ERROR (ExportStatus)) {
        UnicodeSPrint (FileName, sizeof FileName, L"HII-%04u.bin", Index);
        Remaining -= Size;
        FileStatus = SaveBinary (Directory, FileName, Package, Size);
        Out (Output, ",\"bytes\":%u,\"package_guid\":\"%g\"", Size, &Package->PackageListGuid);
        WritePackages (Output, Package, Size);
        if (!EFI_ERROR (FileStatus)) {
          Out (Output, ",\"file\":");
          JsonString (Output, FileName);
        }
      }
      Out (Output, ",\"export_status\":");
      JsonStatus (Output, ExportStatus);
      Out (Output, ",\"file_status\":");
      JsonStatus (Output, FileStatus);
      if (Package != NULL) {
        FreePool (Package);
      }
    } else {
      Out (Output, ",\"export\":\"not-called\"");
    }
#else
    Out (Output, ",\"export\":\"not-called\"");
#endif
    Out (Output, "}");
  }
#if INSPECTOR_HII_LANGUAGES
  Out (Output, "]");
  if (!EFI_ERROR (Output->Status)) {
    UINT32 StringsBit = All.Status == EFI_SUCCESS && Queries[HII_STRINGS_INDEX].Status == EFI_SUCCESS ?
                        1U << HII_STRINGS_INDEX : 0;
    WriteHiiLanguages (Output, Entries, Count, StringsBit, &Images.Map);
  }
#endif
  if (Images.Map.Buffer != NULL) {
    FreePool (Images.Map.Buffer);
  }
#if !INSPECTOR_HII_LANGUAGES
  Out (Output, "]");
#endif
#if !INSPECTOR_VM_EXPORT
  if (!EFI_ERROR (Output->Status)) {
    Out (Output, ",\"lenovo_advanced\":");
    WriteLenovoAdvanced (Output, Entries, Count, KnownCount (All) && !Truncated && !TypeOnly,
                         gBS->LocateHandleBuffer, gBS->HandleProtocol);
  }
#endif
  Out (Output, "}");
}
