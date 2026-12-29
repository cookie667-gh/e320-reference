#include "HiiAdvanced.h"

#include <Library/BaseLib.h>
#include <Library/MemoryAllocationLib.h>

#define ADVANCED_BLOCK_SIZE 16
#define ADVANCED_TITLE_TOKEN 0x0002

STATIC EFI_GUID mAdvancedMetadataGuid = {
  0x821d8b77, 0x246d, 0x4e96, {0x8e, 0x10, 0x34, 0x67, 0xd5, 0x6a, 0xb1, 0xba}
};

typedef struct {
  CONST CHAR8 *Status;
  CONST CHAR8 *Lookup;
  CONST CHAR8 *Interface;
  CONST CHAR8 *Reverse;
  UINTN InstanceCount;
  UINTN MatchCount;
  UINTN InventoryId;
} ADVANCED_RESULT;

STATIC ADVANCED_RESULT
CheckAdvanced (CONST HII_ENTRY *Entries, UINTN Count, BOOLEAN InventoryComplete,
               EFI_LOCATE_HANDLE_BUFFER Locate, EFI_HANDLE_PROTOCOL GetInterface)
{
  ADVANCED_RESULT Result = {
    "unresolved", "error", "not-checked", "not-checked", MAX_UINTN, MAX_UINTN, MAX_UINTN
  };
  EFI_STATUS Status;
  EFI_HANDLE *Handles = NULL, Publisher = NULL;
  UINTN Instances = 0, Index, Matched = 0;
  VOID *Interface = NULL;
  CONST UINT8 *Data;
  MEMORY_SNAPSHOT Map;
  BOOLEAN BlockReadable;
  EFI_HII_HANDLE HiiHandle = NULL;

  Status = Locate (ByProtocol, &mAdvancedMetadataGuid, NULL, &Instances, &Handles);
  if (Status == EFI_SUCCESS) {
    if (Handles == NULL) {
      Status = EFI_COMPROMISED_DATA;
    } else if (Instances == 1) {
      Publisher = Handles[0];
    }
  }
  if (Handles != NULL) {
    FreePool (Handles);
  }
  if (Status == EFI_NOT_FOUND) {
    Result.Status = "not-found";
    Result.Lookup = "not-found";
    Result.InstanceCount = 0;
    return Result;
  }
  if (Status != EFI_SUCCESS || Instances == 0) {
    return Result;
  }
  Result.Lookup = "success";
  Result.InstanceCount = Instances;
  if (Instances > 1) {
    Result.Status = "ambiguous";
    return Result;
  }
  if (Publisher == NULL) {
    Result.Lookup = "invalid-handle";
    return Result;
  }

  Status = GetInterface (Publisher, &mAdvancedMetadataGuid, &Interface);
  if (Status != EFI_SUCCESS) {
    Result.Interface = "error";
    return Result;
  }
  Map = MemorySnapshot ();
  BlockReadable = ReadableProtocol (&Map, Interface, ADVANCED_BLOCK_SIZE);
  if (!BlockReadable) {
    Result.Interface = "unreadable";
  } else {
    Data = Interface;
    // The unknown word at +0x06 is deliberately skipped.
    if (ReadUnaligned32 ((CONST UINT32 *)Data) != ADVANCED_BLOCK_SIZE ||
        ReadUnaligned16 ((CONST UINT16 *)(Data + 4)) != ADVANCED_TITLE_TOKEN) {
      Result.Interface = "invalid-layout";
    } else {
      HiiHandle = (EFI_HII_HANDLE)(UINTN)ReadUnaligned64 ((CONST UINT64 *)(Data + 8));
      Result.Interface = HiiHandle == NULL ? "null-hii-handle" : "valid";
    }
  }
  if (Map.Buffer != NULL) {
    FreePool (Map.Buffer);
  }
  if (HiiHandle == NULL) {
    return Result;
  }

  Result.MatchCount = 0;
  for (Index = 0; Index < Count; Index++) {
    if (Entries[Index].Handle == HiiHandle) {
      Matched = Index;
      Result.MatchCount++;
    }
  }
  if (Result.MatchCount > 1) {
    Result.Status = "ambiguous";
  } else if (Result.MatchCount == 0) {
    Result.Status = InventoryComplete ? "unmatched" : "unresolved";
  } else if (Entries[Matched].DriverStatus != EFI_SUCCESS) {
    Result.Reverse = "error";
  } else if (Entries[Matched].DriverHandle == NULL) {
    Result.Reverse = "no-efi-handle";
  } else if (Entries[Matched].DriverHandle != Publisher) {
    Result.Reverse = "different-efi-handle";
  } else {
    Result.Reverse = "match";
    Result.Status = "confirmed";
    Result.InventoryId = Matched;
  }
  return Result;
}

STATIC VOID
WriteCount (JSON_OUTPUT *Output, UINTN Value)
{
  if (Value == MAX_UINTN) {
    Out (Output, "null");
  } else {
    Out (Output, "%Lu", (UINT64)Value);
  }
}

VOID
WriteLenovoAdvanced (JSON_OUTPUT *Output, CONST HII_ENTRY *Entries, UINTN Count, BOOLEAN InventoryComplete,
                     EFI_LOCATE_HANDLE_BUFFER Locate, EFI_HANDLE_PROTOCOL GetInterface)
{
  ADVANCED_RESULT Result = CheckAdvanced (Entries, Count, InventoryComplete, Locate, GetInterface);
  Out (Output, "{\"status\":\"%a\",\"inventory_id\":", Result.Status);
  WriteCount (Output, Result.InventoryId);
  Out (Output, ",\"instance_count\":");
  WriteCount (Output, Result.InstanceCount);
  Out (Output, ",\"match_count\":");
  WriteCount (Output, Result.MatchCount);
  Out (Output, ",\"inventory_complete\":%a,\"checks\":{\"protocol_lookup\":\"%a\","
       "\"interface\":\"%a\",\"hii_reverse\":\"%a\"}}",
       InventoryComplete ? "true" : "false", Result.Lookup, Result.Interface, Result.Reverse);
}
