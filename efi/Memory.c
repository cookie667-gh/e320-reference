#include "Inspector.h"

#include <Library/BaseLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiBootServicesTableLib.h>

MEMORY_SNAPSHOT
MemorySnapshot (VOID)
{
  MEMORY_SNAPSHOT Map = { NULL, 0, 0 };
  UINTN Key, Capacity;
  UINT32 Version;
  EFI_STATUS Status;
  Status = gBS->GetMemoryMap (&Map.Size, NULL, &Key, &Map.Step, &Version);
  if (Status != EFI_BUFFER_TOO_SMALL || Map.Size > 1024 * 1024 || Map.Step < sizeof (EFI_MEMORY_DESCRIPTOR) ||
      Map.Step > 4096) {
    return Map;
  }
  Map.Size += Map.Step * 8;
  Capacity = Map.Size;
  Map.Buffer = AllocatePool (Capacity);
  if (Map.Buffer != NULL) {
    Status = gBS->GetMemoryMap (&Map.Size, Map.Buffer, &Key, &Map.Step, &Version);
    if (EFI_ERROR (Status) || Map.Step < sizeof (EFI_MEMORY_DESCRIPTOR) ||
        Map.Step > 4096 || Map.Size > Capacity || Map.Size % Map.Step != 0) {
      FreePool (Map.Buffer);
      Map.Buffer = NULL;
    }
  }
  return Map;
}

STATIC BOOLEAN
ReadableRange (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer, UINTN Size, BOOLEAN Protocol)
{
  UINTN Offset;
  UINT64 Address = (UINTN)Pointer;
  if (Map->Buffer == NULL || Map->Step < sizeof (EFI_MEMORY_DESCRIPTOR) || Address == 0 || Size == 0 || Address > MAX_UINTN - Size) {
    return FALSE;
  }
  for (Offset = 0; Offset < Map->Size && Map->Size - Offset >= Map->Step; Offset += Map->Step) {
    CONST EFI_MEMORY_DESCRIPTOR *D = (VOID *) ((UINT8 *)Map->Buffer + Offset);
    UINT64 Bytes;
    if (D->Type != EfiACPIReclaimMemory && D->Type != EfiACPIMemoryNVS &&
        D->Type != EfiBootServicesData && D->Type != EfiRuntimeServicesData &&
        !(Protocol && (D->Type == EfiBootServicesCode || D->Type == EfiRuntimeServicesCode ||
                       D->Type == EfiLoaderCode || D->Type == EfiLoaderData))) {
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


BOOLEAN
Readable (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer, UINTN Size)
{
  return ReadableRange (Map, Pointer, Size, FALSE);
}

BOOLEAN
ReadableProtocol (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer, UINTN Size)
{
  return ReadableRange (Map, Pointer, Size, TRUE);
}

#if INSPECTOR_HII_LANGUAGES
BOOLEAN
ReadableProtocolCode (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer)
{
  UINTN Offset;
  if (Map->Buffer == NULL || Map->Step < sizeof (EFI_MEMORY_DESCRIPTOR)) {
    return FALSE;
  }
  for (Offset = 0; Offset < Map->Size && Map->Size - Offset >= Map->Step; Offset += Map->Step) {
    EFI_MEMORY_DESCRIPTOR *Entry = (VOID *) ((UINT8 *) Map->Buffer + Offset);
    CONST MEMORY_SNAPSHOT Region = {Entry, Map->Step, Map->Step};
    if ((Entry->Type == EfiBootServicesCode || Entry->Type == EfiRuntimeServicesCode ||
         Entry->Type == EfiLoaderCode) && (Entry->Attribute & EFI_MEMORY_XP) == 0 &&
        ReadableProtocol (&Region, Pointer, 1)) {
      return TRUE;
    }
  }
  return FALSE;
}
#endif
