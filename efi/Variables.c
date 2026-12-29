#include "Inspector.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

#define MAX_NAME_BYTES 8192
#define MAX_VALUE_BYTES (64U * 1024U)
#define MAX_TOTAL_BYTES (256U * 1024U)
#define MAX_VARIABLES 2048

VOID
WriteVariables (JSON_OUTPUT *Output)
{
  EFI_GUID Guid, PreviousGuid;
  CHAR16 *Name, *Previous;
  UINT8 *Data;
  UINTN NameBytes, ValueBytes, Count, Total = 0;
  UINT32 Attributes;
  EFI_STATUS Status = EFI_SUCCESS, ReadStatus;
  CONST CHAR8 *Content;
  BOOLEAN NameValid, SizeKnown, Limited = FALSE;

  Out (Output, "\"variables\":{\"items\":[");
  Name = AllocateZeroPool (MAX_NAME_BYTES);
  Previous = AllocateZeroPool (MAX_NAME_BYTES);
  ZeroMem (&Guid, sizeof Guid);
  if (Name == NULL || Previous == NULL) {
    Status = EFI_OUT_OF_RESOURCES;
  } else if (gRT->GetNextVariableName == NULL || gRT->GetVariable == NULL) {
    Status = EFI_UNSUPPORTED;
  }
  for (Count = 0; !EFI_ERROR (Status) && Count < MAX_VARIABLES && !EFI_ERROR (Output->Status); Count++) {
    CopyMem (Previous, Name, MAX_NAME_BYTES);
    CopyMem (&PreviousGuid, &Guid, sizeof Guid);
    NameBytes = MAX_NAME_BYTES;
    Status = gRT->GetNextVariableName (&NameBytes, Name, &Guid);
    if (EFI_ERROR (Status)) {
      Limited = Status == EFI_BUFFER_TOO_SMALL;
      break;
    }
    NameValid = NameBytes >= 2 && NameBytes <= MAX_NAME_BYTES && NameBytes % 2 == 0 &&
                Name[NameBytes / 2 - 1] == 0 && Name[0] != 0 &&
                StrnLenS (Name, NameBytes / 2) == NameBytes / 2 - 1;
    if (!NameValid || (CompareGuid (&PreviousGuid, &Guid) && StrCmp (Previous, Name) == 0)) {
      Status = EFI_COMPROMISED_DATA;
      break;
    }

    Attributes = 0;
    ValueBytes = 0;
    Data = NULL;
    ReadStatus = gRT->GetVariable (Name, &Guid, &Attributes, &ValueBytes, NULL);
    SizeKnown = ReadStatus == EFI_SUCCESS || ReadStatus == EFI_BUFFER_TOO_SMALL;
    Content = ReadStatus == EFI_SUCCESS ? "read" : "unavailable";
    if (ReadStatus == EFI_BUFFER_TOO_SMALL) {
      Content = "limit";
      if (ValueBytes != 0 && ValueBytes <= MAX_VALUE_BYTES && ValueBytes <= MAX_TOTAL_BYTES - Total) {
        UINTN Capacity = ValueBytes;
        Data = AllocatePool (Capacity);
        ReadStatus = Data == NULL ? EFI_OUT_OF_RESOURCES :
                     gRT->GetVariable (Name, &Guid, &Attributes, &ValueBytes, Data);
        if (!EFI_ERROR (ReadStatus) && ValueBytes > Capacity) {
          ReadStatus = EFI_COMPROMISED_DATA;
        }
        Content = EFI_ERROR (ReadStatus) ? "unavailable" : "read";
      }
    } else if (ReadStatus == EFI_SUCCESS && ValueBytes != 0) {
      ReadStatus = EFI_COMPROMISED_DATA;
      Content = "unavailable";
    }
    Out (Output, "%a{\"name\":", Count ? "," : "");
    JsonString (Output, Name);
    Out (Output, ",\"guid\":\"%g\",\"bytes\":", &Guid);
    if (SizeKnown) {
      Out (Output, "%Lu", (UINT64) ValueBytes);
    } else {
      Out (Output, "null");
    }
    Out (Output, ",\"attributes\":");
    if (!EFI_ERROR (ReadStatus) || ReadStatus == EFI_BUFFER_TOO_SMALL) {
      Out (Output, "%u", Attributes);
    } else {
      Out (Output, "null");
    }
    Out (Output, ",\"status\":");
    JsonStatus (Output, ReadStatus);
    Out (Output, ",\"content\":\"%a\",\"data_hex\":", Content);
    if (!EFI_ERROR (ReadStatus)) {
      JsonHex (Output, Data, ValueBytes);
      Total += ValueBytes;
    } else {
      Out (Output, "null");
    }
    Out (Output, "}");
    if (Data != NULL) {
      FreePool (Data);
    }
  }
  if (Name != NULL) {
    FreePool (Name);
  }
  if (Previous != NULL) {
    FreePool (Previous);
  }
  Out (Output, "],\"enumeration_status\":");
  JsonStatus (Output, Status);
  Out (Output, ",\"complete\":%a,\"limit_reached\":%a,\"content_bytes\":%u}",
       Status == EFI_NOT_FOUND ? "true" : "false",
       Limited || Count == MAX_VARIABLES ? "true" : "false", Total);
}
