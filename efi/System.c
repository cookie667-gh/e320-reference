#include "Inspector.h"

#include <Guid/Acpi.h>
#include <Guid/SmBios.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AcpiSystemDescriptionTable.h>
#include <Protocol/HiiDatabase.h>
#include <Protocol/HiiString.h>
#include <Protocol/HiiConfigRouting.h>
#include <Protocol/FormBrowser2.h>
#include <Protocol/PciIo.h>
#include <Protocol/Smbios.h>

#define MAX_PCI 512
#define MAX_TABLES 256
#define MAX_SMBIOS 512
#define MAX_PROTOCOL_HANDLES 512
#define MAX_PROTOCOLS_PER_HANDLE 64

typedef struct {
  EFI_MEMORY_DESCRIPTOR *Buffer;
  UINTN Size;
  UINTN Step;
} MEMORY_SNAPSHOT;

STATIC MEMORY_SNAPSHOT
MemorySnapshot (VOID)
{
  MEMORY_SNAPSHOT Map = { NULL, 0, 0 };
  UINTN Key;
  UINT32 Version;
  EFI_STATUS Status;
  Status = gBS->GetMemoryMap (&Map.Size, NULL, &Key, &Map.Step, &Version);
  if (Status != EFI_BUFFER_TOO_SMALL || Map.Size > 1024 * 1024 || Map.Step < sizeof (EFI_MEMORY_DESCRIPTOR) ||
      Map.Step > 4096) {
    return Map;
  }
  Map.Size += Map.Step * 8;
  Map.Buffer = AllocatePool (Map.Size);
  if (Map.Buffer != NULL) {
    Status = gBS->GetMemoryMap (&Map.Size, Map.Buffer, &Key, &Map.Step, &Version);
    if (EFI_ERROR (Status) || Map.Step < sizeof (EFI_MEMORY_DESCRIPTOR)) {
      FreePool (Map.Buffer);
      Map.Buffer = NULL;
    }
  }
  return Map;
}

STATIC BOOLEAN
Readable (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer, UINTN Size)
{
  UINTN Offset;
  UINT64 Address = (UINTN)Pointer;
  if (Map->Buffer == NULL || Address == 0 || Size == 0 || Address > MAX_UINTN - Size) {
    return FALSE;
  }
  for (Offset = 0; Offset < Map->Size && Map->Size - Offset >= Map->Step; Offset += Map->Step) {
    CONST EFI_MEMORY_DESCRIPTOR *D = (VOID *) ((UINT8 *)Map->Buffer + Offset);
    UINT64 Bytes;
    if (D->Type != EfiACPIReclaimMemory && D->Type != EfiACPIMemoryNVS &&
        D->Type != EfiBootServicesData && D->Type != EfiRuntimeServicesData) {
      continue;
    }
    if ((D->Attribute & EFI_MEMORY_RP) != 0 || D->NumberOfPages > MAX_UINT64 / EFI_PAGE_SIZE) {
      continue;
    }
    Bytes = LShiftU64 (D->NumberOfPages, EFI_PAGE_SHIFT);
    if (Address >= D->PhysicalStart && Size <= Bytes && Address - D->PhysicalStart <= Bytes - Size) {
      return TRUE;
    }
  }
  return FALSE;
}

STATIC VOID
WriteCpu (JSON_OUTPUT *Output)
{
  UINT32 Max, Extended, Signature = 0, Features[2] = {0, 0}, Vendor[3], Brand[12] = {0};
  UINTN Index;
  AsmCpuid (0, &Max, &Vendor[0], &Vendor[2], &Vendor[1]);
  if (Max >= 1) {
    AsmCpuid (1, &Signature, NULL, &Features[0], &Features[1]);
  }
  AsmCpuid (0x80000000, &Extended, NULL, NULL, NULL);
  if (Extended >= 0x80000004) {
    for (Index = 0; Index < 3; Index++) {
      AsmCpuid (0x80000002 + (UINT32)Index, &Brand[Index * 4], &Brand[Index * 4 + 1],
                &Brand[Index * 4 + 2], &Brand[Index * 4 + 3]);
    }
  }
  Out (Output, ",\"cpu\":{\"vendor\":");
  JsonAscii (Output, (CONST CHAR8 *) Vendor, sizeof Vendor);
  Out (Output, ",\"brand\":");
  if (Extended >= 0x80000004) {
    JsonAscii (Output, (CONST CHAR8 *)Brand, sizeof Brand);
  } else {
    Out (Output, "null");
  }
  Out (Output, ",\"leaf1\":");
  if (Max >= 1) {
    Out (Output, "{\"signature\":\"0x%08x\",\"ecx\":\"0x%08x\",\"edx\":\"0x%08x\"}",
         Signature, Features[0], Features[1]);
  } else {
    Out (Output, "null");
  }
  Out (Output, "}");
}

STATIC VOID
WriteProtocolProbes (JSON_OUTPUT *Output)
{
  STATIC CONST struct {
    CONST CHAR8 *Name;
    EFI_GUID *Guid;
  } Probes[] = {
    {"hii_database", &gEfiHiiDatabaseProtocolGuid},
    {"hii_string", &gEfiHiiStringProtocolGuid},
    {"hii_config_routing", &gEfiHiiConfigRoutingProtocolGuid},
    {"form_browser_2", &gEfiFormBrowser2ProtocolGuid},
    {"pci_io", &gEfiPciIoProtocolGuid},
    {"acpi_sdt", &gEfiAcpiSdtProtocolGuid},
    {"smbios", &gEfiSmbiosProtocolGuid},
    {"simple_file_system", &gEfiSimpleFileSystemProtocolGuid},
  };
  UINTN Index;
  VOID *Interface;
  Out (Output, ",\"protocol_probes\":[");
  for (Index = 0; Index < ARRAY_SIZE (Probes); Index++) {
    Out (Output, "%a{\"name\":\"%a\",\"guid\":\"%g\",\"status\":", Index ? "," : "",
         Probes[Index].Name, Probes[Index].Guid);
    JsonStatus (Output, gBS->LocateProtocol (Probes[Index].Guid, NULL, &Interface));
    Out (Output, "}");
  }
  Out (Output, "]");
}

STATIC VOID
WriteProtocolInventory (JSON_OUTPUT *Output)
{
  EFI_HANDLE *Handles = NULL;
  EFI_GUID **Protocols;
  UINTN Count = 0, Index, GuidCount, Entry;
  EFI_STATUS Status, Probe;
  Status = gBS->LocateHandleBuffer (AllHandles, NULL, NULL, &Count, &Handles);
  Out (Output, ",\"protocol_inventory\":{\"status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"available_handles\":%u,\"handles\":[", Count);
  for (Index = 0; !EFI_ERROR (Status) && Index < MIN (Count, MAX_PROTOCOL_HANDLES) &&
       !EFI_ERROR (Output->Status); Index++) {
    Protocols = NULL;
    GuidCount = 0;
    Probe = gBS->ProtocolsPerHandle (Handles[Index], &Protocols, &GuidCount);
    Out (Output, "%a{\"status\":", Index ? "," : "");
    JsonStatus (Output, Probe);
    Out (Output, ",\"guids\":[");
    for (Entry = 0; !EFI_ERROR (Probe) && Protocols != NULL &&
         Entry < MIN (GuidCount, MAX_PROTOCOLS_PER_HANDLE); Entry++) {
      if (Protocols[Entry] != NULL) {
        Out (Output, "%a\"%g\"", Entry ? "," : "", Protocols[Entry]);
      } else {
        Out (Output, "%anull", Entry ? "," : "");
      }
    }
    Out (Output, "],\"truncated\":%a}", GuidCount > MAX_PROTOCOLS_PER_HANDLE ? "true" : "false");
    if (Protocols != NULL) {
      FreePool (Protocols);
    }
  }
  Out (Output, "],\"truncated\":%a}", Count > MAX_PROTOCOL_HANDLES ? "true" : "false");
  if (Handles != NULL) {
    FreePool (Handles);
  }
}

STATIC VOID
WritePci (JSON_OUTPUT *Output)
{
  EFI_HANDLE *Handles = NULL;
  UINTN Count = 0, Index, Segment, Bus, Device, Function;
  UINT8 Config[16];
  EFI_PCI_IO_PROTOCOL *Pci;
  EFI_STATUS Status, Location, Read;
  Status = gBS->LocateHandleBuffer (ByProtocol, &gEfiPciIoProtocolGuid, NULL, &Count, &Handles);
  Out (Output, ",\"pci\":{\"status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"available_handles\":%u,\"items\":[", Count);
  for (Index = 0; !EFI_ERROR (Status) && Index < MIN (Count, MAX_PCI) && !EFI_ERROR (Output->Status); Index++) {
    Read = gBS->HandleProtocol (Handles[Index], &gEfiPciIoProtocolGuid, (VOID **)&Pci);
    Location = Read;
    if (!EFI_ERROR (Read)) {
      Location = Pci->GetLocation (Pci, &Segment, &Bus, &Device, &Function);
      Read = Pci->Pci.Read (Pci, EfiPciIoWidthUint8, 0, sizeof Config, Config);
    }
    Out (Output, "%a{\"read_status\":", Index ? "," : "");
    JsonStatus (Output, Read);
    Out (Output, ",\"location_status\":");
    JsonStatus (Output, Location);
    if (!EFI_ERROR (Location)) {
      Out (Output, ",\"bdf\":\"%04x:%02x:%02x.%x\"", Segment, Bus, Device, Function);
    }
    if (!EFI_ERROR (Read)) {
      Out (Output, ",\"vendor\":\"%04x\",\"device\":\"%04x\",\"class\":\"%02x%02x%02x\"",
           ReadUnaligned16 ((CONST UINT16 *)Config), ReadUnaligned16 ((CONST UINT16 *)(Config + 2)),
           Config[11], Config[10], Config[9]);
      if ((Config[14] & 0x7f) == 0) {
        UINT8 Subsystem[4];
        EFI_STATUS SubStatus = Pci->Pci.Read (Pci, EfiPciIoWidthUint8, 0x2c, sizeof Subsystem, Subsystem);
        Out (Output, ",\"subsystem_status\":");
        JsonStatus (Output, SubStatus);
        if (!EFI_ERROR (SubStatus)) {
          Out (Output, ",\"subsystem_vendor\":\"%04x\",\"subsystem_device\":\"%04x\"",
               ReadUnaligned16 ((CONST UINT16 *)Subsystem), ReadUnaligned16 ((CONST UINT16 *)(Subsystem + 2)));
        }
      }
    }
    Out (Output, "}");
  }
  if (Handles != NULL) {
    FreePool (Handles);
  }
  Out (Output, "],\"truncated\":%a}", Count > MAX_PCI ? "true" : "false");
}

STATIC EFI_STATUS
AcpiHeader (JSON_OUTPUT *Output, CONST MEMORY_SNAPSHOT *Map, EFI_ACPI_SDT_HEADER *Table)
{
  if (!Readable (Map, Table, sizeof (*Table)) || Table->Length < sizeof (*Table) ||
      Table->Length > 1024 * 1024 || !Readable (Map, Table, Table->Length)) {
    return EFI_COMPROMISED_DATA;
  }
  Out (Output, ",\"signature\":");
  JsonAscii (Output, (CONST CHAR8 *) &Table->Signature, 4);
  Out (Output, ",\"bytes\":%u,\"revision\":%u,\"checksum_ok\":%a,\"oem\":",
       Table->Length, Table->Revision,
       CalculateSum8 ((CONST UINT8 *)Table, Table->Length) == 0 ? "true" : "false");
  JsonAscii (Output, Table->OemId, sizeof Table->OemId);
  Out (Output, ",\"oem_table\":");
  JsonAscii (Output, Table->OemTableId, sizeof Table->OemTableId);
  return EFI_SUCCESS;
}

STATIC VOID
WriteAcpi (JSON_OUTPUT *Output, CONST MEMORY_SNAPSHOT *Map)
{
  EFI_ACPI_SDT_PROTOCOL *Acpi;
  EFI_ACPI_SDT_HEADER *Table;
  EFI_ACPI_TABLE_VERSION Version;
  EFI_STATUS Status, HeaderStatus;
  UINTN Index, Key;
  Status = gBS->LocateProtocol (&gEfiAcpiSdtProtocolGuid, NULL, (VOID **)&Acpi);
  Out (Output, ",\"acpi\":{\"protocol_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"tables\":[");
  for (Index = 0; !EFI_ERROR (Status) && Index < MAX_TABLES && !EFI_ERROR (Output->Status); Index++) {
    Status = Acpi->GetAcpiTable (Index, &Table, &Version, &Key);
    if (EFI_ERROR (Status)) {
      break;
    }
    Out (Output, "%a{\"index\":%u", Index ? "," : "", Index);
    HeaderStatus = AcpiHeader (Output, Map, Table);
    Out (Output, ",\"status\":");
    JsonStatus (Output, HeaderStatus);
    Out (Output, "}");
  }
  Out (Output, "],\"end_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"truncated\":%a}", Index == MAX_TABLES ? "true" : "false");
}

STATIC VOID
WriteSmbiosStrings (JSON_OUTPUT *Output, CONST MEMORY_SNAPSHOT *Map, CONST EFI_SMBIOS_TABLE_HEADER *Record)
{
  CONST UINT8 *Data = (CONST UINT8 *)Record;
  UINTN End, Begin = Record->Length, Index;
  BOOLEAN First = TRUE;
  for (End = Begin; End < Begin + 4096 && Readable (Map, Record, End + 2); End++) {
    if (Data[End] == 0 && Data[End + 1] == 0) {
      Out (Output, ",\"strings\":[");
      for (Index = Begin; Index <= End; Index++) {
        if (Data[Index] == 0 && Index > Begin) {
          Out (Output, "%a", First ? "" : ",");
          JsonAscii (Output, (CONST CHAR8 *)(Data + Begin), Index - Begin);
          First = FALSE;
          Begin = Index + 1;
        }
      }
      Out (Output, "]");
      return;
    }
  }
  Out (Output, ",\"strings\":null");
}

STATIC VOID
WriteSmbios (JSON_OUTPUT *Output, CONST MEMORY_SNAPSHOT *Map)
{
  EFI_SMBIOS_PROTOCOL *Smbios;
  EFI_SMBIOS_HANDLE Handle = 0xfffe, Previous;
  EFI_SMBIOS_TABLE_HEADER *Record;
  EFI_STATUS Status, ReadStatus;
  UINTN Index;
  Status = gBS->LocateProtocol (&gEfiSmbiosProtocolGuid, NULL, (VOID **)&Smbios);
  Out (Output, ",\"smbios\":{\"protocol_status\":");
  JsonStatus (Output, Status);
  if (!EFI_ERROR (Status)) {
    Out (Output, ",\"major\":%u,\"minor\":%u", Smbios->MajorVersion, Smbios->MinorVersion);
  }
  Out (Output, ",\"records\":[");
  for (Index = 0; !EFI_ERROR (Status) && Index < MAX_SMBIOS && !EFI_ERROR (Output->Status); Index++) {
    Previous = Handle;
    Status = Smbios->GetNext (Smbios, &Handle, NULL, &Record, NULL);
    if (EFI_ERROR (Status) || Handle == Previous) {
      if (!EFI_ERROR (Status)) {
        Status = EFI_COMPROMISED_DATA;
      }
      break;
    }
    Out (Output, "%a{\"handle\":%u", Index ? "," : "", Handle);
    ReadStatus = EFI_COMPROMISED_DATA;
    if (Readable (Map, Record, sizeof (*Record)) && Record->Length >= sizeof (*Record) &&
        Readable (Map, Record, Record->Length)) {
      Out (Output, ",\"type\":%u,\"formatted_hex\":", Record->Type);
      JsonHex (Output, (CONST UINT8 *)Record, Record->Length);
      WriteSmbiosStrings (Output, Map, Record);
      ReadStatus = EFI_SUCCESS;
    }
    Out (Output, ",\"status\":");
    JsonStatus (Output, ReadStatus);
    Out (Output, "}");
  }
  Out (Output, "],\"end_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"truncated\":%a}", Index == MAX_SMBIOS ? "true" : "false");
}

VOID
WriteSystem (JSON_OUTPUT *Output, EFI_SYSTEM_TABLE *SystemTable)
{
  UINTN Index, Count = MIN (SystemTable->NumberOfTableEntries, 1024);
  MEMORY_SNAPSHOT Map = MemorySnapshot ();
  Out (Output, "\"system\":{\"arch\":\"X64\",\"uefi_revision\":\"0x%08x\",\"firmware_revision\":%u,\"vendor\":",
       SystemTable->Hdr.Revision, SystemTable->FirmwareRevision);
  JsonString (Output, SystemTable->FirmwareVendor);
  WriteCpu (Output);
  WriteProtocolProbes (Output);
  WriteProtocolInventory (Output);
  Out (Output, ",\"configuration_tables\":[");
  for (Index = 0; Index < Count && !EFI_ERROR (Output->Status); Index++) {
    CONST EFI_CONFIGURATION_TABLE *Entry = &SystemTable->ConfigurationTable[Index];
    Out (Output, "%a{\"guid\":\"%g\",\"present\":%a}", Index ? "," : "", &Entry->VendorGuid,
         Entry->VendorTable == NULL ? "false" : "true");
  }
  Out (Output, "]");
  WritePci (Output);
  WriteAcpi (Output, &Map);
  WriteSmbios (Output, &Map);
  if (Map.Buffer != NULL) {
    FreePool (Map.Buffer);
  }
  Out (Output, "}");
}
