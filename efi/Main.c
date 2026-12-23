#include "Inspector.h"
#if INSPECTOR_HII_LANGUAGES
#include "HiiLanguages.h"
#endif

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiLib.h>

#if INSPECTOR_VM_EXPORT
STATIC BOOLEAN
IsOvmfTcg (EFI_SYSTEM_TABLE *SystemTable)
{
  UINT32 Features, Max, Vendor[4];
  AsmCpuid (1, NULL, NULL, &Features, NULL);
  if ((Features & BIT31) == 0 || SystemTable->FirmwareVendor == NULL ||
      (StrCmp (SystemTable->FirmwareVendor, L"EDK II") != 0 &&
       StrCmp (SystemTable->FirmwareVendor, L"Debian distribution of EDK II") != 0)) {
    return FALSE;
  }
  AsmCpuid (0x40000000, &Max, &Vendor[0], &Vendor[1], &Vendor[2]);
  return Max >= 0x40000000 && CompareMem (Vendor, "TCGTCGTCGTCG", 12) == 0;
}
#else
STATIC EFI_STATUS
ReadKey (EFI_SYSTEM_TABLE *SystemTable, EFI_INPUT_KEY *Key)
{
  EFI_STATUS Status;
  UINTN EventIndex;
  EFI_SIMPLE_TEXT_INPUT_PROTOCOL *Input = SystemTable->ConIn;
  if (Input == NULL || Input->WaitForKey == NULL) {
    return EFI_UNSUPPORTED;
  }
  do {
    Status = gBS->WaitForEvent (1, &Input->WaitForKey, &EventIndex);
    if (EFI_ERROR (Status)) {
      return Status;
    }
    Status = Input->ReadKeyStroke (Input, Key);
  } while (Status == EFI_NOT_READY);
  return Status;
}
#endif

EFI_STATUS
EFIAPI
UefiMain (EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_FILE_PROTOCOL *Root, *Directory, *Report;
  EFI_STATUS Status, CloseStatus, DirectoryStatus;
  JSON_OUTPUT Output;
  CHAR16 DirectoryName[20];
#if !INSPECTOR_VM_EXPORT
  EFI_INPUT_KEY Key;
#endif

  Print (L"\nE320 EFI Inspector 0.2\n");
#if INSPECTOR_VM_EXPORT
  if (!IsOvmfTcg (SystemTable)) {
    Print (L"E320_INSPECTOR_ERROR VM build requires OVMF under QEMU TCG.\n");
    return EFI_ACCESS_DENIED;
  }
#endif
  Status = OpenBootUsb (ImageHandle, &Root);
  if (EFI_ERROR (Status)) {
    Print (L"E320_INSPECTOR_ERROR USB FAT boot volume rejected: %r\n", Status);
    return Status;
  }
#if !INSPECTOR_VM_EXPORT
  Print (L"USB FAT boot volume detected. Confirm that it is your external USB drive.\n");
  Print (L"Passive profile. HII handles are inventoried. HII package export is disabled.\n");
#if INSPECTOR_HII_LANGUAGES
  Print (L"Optional HII language inventory is enabled for validated HII package lists.\n");
#endif
  Print (L"Press S to save a report with variable contents, or any other key to exit.\n");
  Status = ReadKey (SystemTable, &Key);
  if (EFI_ERROR (Status) || (Key.UnicodeChar != L's' && Key.UnicodeChar != L'S')) {
    Root->Close (Root);
    return EFI_ERROR (Status) ? Status : EFI_ABORTED;
  }
#endif
  Status = NewReportDirectory (Root, &Directory, DirectoryName, sizeof DirectoryName);
  Root->Close (Root);
  if (EFI_ERROR (Status)) {
    Print (L"E320_INSPECTOR_ERROR Could not open a new report directory: %r\n", Status);
    return Status;
  }
  Status = Directory->Open (Directory, &Report, L"report.json",
                            EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
  if (EFI_ERROR (Status)) {
    Directory->Close (Directory);
    Print (L"E320_INSPECTOR_ERROR Could not open report.json: %r\n", Status);
    return Status;
  }

  Output.File = Report;
  Output.Status = EFI_SUCCESS;
#if INSPECTOR_HII_LANGUAGES
  Output.StringService = LocateHiiString (gBS->LocateProtocol);
#endif
  Print (L"Reading platform, HII and variable information.\n");
  Out (&Output, "{\"schema\":\"e320.inspector.report\",\"version\":1,\"profile\":\"%a\",",
       INSPECTOR_HII_LANGUAGES ? "passive-languages" : INSPECTOR_VM_EXPORT ? "ovmf-tcg-export" : "passive");
  WriteSystem (&Output, SystemTable);
  Out (&Output, ",");
  WriteHii (&Output, SystemTable, Directory);
  Out (&Output, ",");
  WriteVariables (&Output);
  Out (&Output, "}\n");
  Status = Output.Status;
  if (!EFI_ERROR (Status)) {
    Status = Report->Flush (Report);
  }
  CloseStatus = Report->Close (Report);
  DirectoryStatus = Directory->Flush (Directory);
  Directory->Close (Directory);
  if (!EFI_ERROR (Status)) {
    Status = EFI_ERROR (CloseStatus) ? CloseStatus : DirectoryStatus;
    // FAT implementations may reject directory Flush. The closed report and captures
    // have already been flushed individually.
    if (!EFI_ERROR (CloseStatus) && DirectoryStatus == EFI_UNSUPPORTED) {
      Status = EFI_SUCCESS;
    }
  }
  if (EFI_ERROR (Status)) {
    Print (L"E320_INSPECTOR_ERROR Report may be incomplete: %r\n", Status);
  } else {
    Print (L"E320_INSPECTOR_COMPLETE %s\\report.json\n", DirectoryName);
  }
#if !INSPECTOR_VM_EXPORT
  Print (L"Press any key to return to the firmware.\n");
  ReadKey (SystemTable, &Key);
#endif
  return Status;
}
