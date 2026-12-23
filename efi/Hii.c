#include "Inspector.h"

#include <Library/BaseLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/HiiDatabase.h>
#include <Protocol/HiiConfigAccess.h>

#define HII_HANDLE_LIMIT 256
#define HII_LIST_LIMIT (2U * 1024U * 1024U)
#define HII_TOTAL_LIMIT (16U * 1024U * 1024U)

STATIC EFI_STATUS
List (EFI_HII_DATABASE_PROTOCOL *Database, UINT8 Type, EFI_HII_HANDLE **Handles, UINTN *Count)
{
  UINTN Size = 0, Capacity;
  EFI_STATUS Status;
  *Handles = NULL;
  *Count = 0;
  Status = Database->ListPackageLists (Database, Type, NULL, &Size, NULL);
  if (Status != EFI_BUFFER_TOO_SMALL) {
    return Status == EFI_SUCCESS && Size != 0 ? EFI_COMPROMISED_DATA : Status;
  }
  if (Size == 0 || Size % sizeof (EFI_HII_HANDLE) != 0 ||
      Size > HII_HANDLE_LIMIT * sizeof (EFI_HII_HANDLE)) {
    return EFI_BAD_BUFFER_SIZE;
  }
  Capacity = Size;
  *Handles = AllocatePool (Capacity);
  if (*Handles == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  Status = Database->ListPackageLists (Database, Type, NULL, &Size, *Handles);
  if (!EFI_ERROR (Status)) {
    if (Size > Capacity || Size % sizeof (EFI_HII_HANDLE) != 0) {
      return EFI_COMPROMISED_DATA;
    }
    *Count = Size / sizeof (EFI_HII_HANDLE);
  }
  return Status;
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
WriteHii (JSON_OUTPUT *Output, EFI_FILE_PROTOCOL *Directory)
{
  EFI_HII_DATABASE_PROTOCOL *Database;
  EFI_HII_HANDLE *All = NULL, *Forms = NULL;
  UINTN Count = 0, FormCount = 0, Index, Scan;
  EFI_STATUS Status, AllStatus, FormsStatus;
#if INSPECTOR_VM_EXPORT
  UINTN Remaining = HII_TOTAL_LIMIT;
#else
  (VOID) Directory;
#endif

  Status = gBS->LocateProtocol (&gEfiHiiDatabaseProtocolGuid, NULL, (VOID **)&Database);
  if (!EFI_ERROR (Status) && (Database == NULL || Database->ListPackageLists == NULL ||
      Database->GetPackageListHandle == NULL)) {
    Status = EFI_UNSUPPORTED;
  }
  AllStatus = FormsStatus = Status;
  if (!EFI_ERROR (Status)) {
    AllStatus = List (Database, EFI_HII_PACKAGE_TYPE_ALL, &All, &Count);
    FormsStatus = List (Database, EFI_HII_PACKAGE_FORMS, &Forms, &FormCount);
  }
  Out (Output, "\"hii\":{\"database_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"all_status\":");
  JsonStatus (Output, AllStatus);
  Out (Output, ",\"forms_status\":");
  JsonStatus (Output, FormsStatus);
  Out (Output, ",\"forms_count\":%u,\"capture_policy\":\"%a\",\"lists\":[", FormCount,
       INSPECTOR_VM_EXPORT ? "ovmf-tcg-only" : "blocked-pending-export-callback-audit");
  for (Index = 0; Index < (EFI_ERROR (AllStatus) ? FormCount : Count) && !EFI_ERROR (Output->Status); Index++) {
    EFI_HII_HANDLE Handle = EFI_ERROR (AllStatus) ? Forms[Index] : All[Index];
    EFI_HANDLE Driver = NULL;
    VOID *Access;
    EFI_STATUS DriverStatus, AccessStatus;
    for (Scan = 0; Scan < FormCount && Forms[Scan] != Handle; Scan++) {
    }
    DriverStatus = Database->GetPackageListHandle (Database, Handle, &Driver);
    AccessStatus = DriverStatus;
    if (!EFI_ERROR (DriverStatus)) {
      AccessStatus = Driver == NULL ? EFI_NOT_FOUND :
        gBS->HandleProtocol (Driver, &gEfiHiiConfigAccessProtocolGuid, &Access);
    }
    Out (Output, "%a{\"id\":%u,\"forms\":%a,\"driver_status\":", Index ? "," : "", Index,
         EFI_ERROR (FormsStatus) ? "null" : (Scan < FormCount ? "true" : "false"));
    JsonStatus (Output, DriverStatus);
    Out (Output, ",\"config_access_status\":");
    JsonStatus (Output, AccessStatus);
#if INSPECTOR_VM_EXPORT
    {
      EFI_HII_PACKAGE_LIST_HEADER *Package = NULL;
      UINTN Size = 0;
      CHAR16 FileName[24];
      EFI_STATUS ExportStatus, FileStatus = EFI_NOT_STARTED;
      ExportStatus = Database->ExportPackageLists == NULL ? EFI_UNSUPPORTED :
        Export (Database, Handle, Remaining, &Package, &Size);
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
    }
#else
    Out (Output, ",\"export\":\"not-called\"");
#endif
    Out (Output, "}");
  }
  Out (Output, "]}");
  if (All != NULL) {
    FreePool (All);
  }
  if (Forms != NULL) {
    FreePool (Forms);
  }
}
