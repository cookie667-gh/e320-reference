#include "HiiLanguages.h"

#if INSPECTOR_HII_LANGUAGES

#include <Library/BaseMemoryLib.h>
#include <Protocol/HiiString.h>

#define LANGUAGE_INITIAL_BYTES 64
#define LANGUAGE_MAX_BYTES 1024
#define LANGUAGE_MAX_CODES 32
#define LANGUAGE_MAX_TAG 63

typedef struct {
  CHAR8 Buffer[LANGUAGE_MAX_BYTES + 1];
  CONST CHAR8 *Codes[LANGUAGE_MAX_CODES];
  UINTN Lengths[LANGUAGE_MAX_CODES];
  UINTN Count;
  EFI_STATUS Status;
  CONST CHAR8 *Issue;
} LANGUAGE_REPLY;

STATIC CHAR8
Lower (CHAR8 Character)
{
  return Character >= 'A' && Character <= 'Z' ? Character + ('a' - 'A') : Character;
}

STATIC BOOLEAN
Alpha (CHAR8 Character)
{
  return Lower (Character) >= 'a' && Lower (Character) <= 'z';
}

STATIC BOOLEAN
Digit (CHAR8 Character)
{
  return Character >= '0' && Character <= '9';
}

typedef struct {
  UINTN Start;
  UINTN Width;
  UINTN Letters;
  UINTN Digits;
  CHAR8 First;
} LANGUAGE_SUBTAG;

STATIC BOOLEAN
ValidTag (CONST CHAR8 *Tag, UINTN Length)
{
  LANGUAGE_SUBTAG Parts[(LANGUAGE_MAX_TAG + 1) / 2] = {{0}};
  UINTN Index, Count = 1, Part, FirstVariant, Previous, Offset;
  UINT64 Extensions = 0;
  if (Length == 0 || Length > LANGUAGE_MAX_TAG) {
    return FALSE;
  }
  for (Index = 0; Index < Length; Index++) {
    LANGUAGE_SUBTAG *Current = &Parts[Count - 1];
    if (Tag[Index] == '-') {
      if (Current->Width == 0 || Count == ARRAY_SIZE (Parts)) {
        return FALSE;
      }
      Count++;
    } else {
      if (++Current->Width > 8 || (!Alpha (Tag[Index]) && !Digit (Tag[Index]))) {
        return FALSE;
      }
      if (Current->Width == 1) {
        Current->First = Lower (Tag[Index]);
        Current->Start = Index;
      }
      Current->Letters += Alpha (Tag[Index]);
      Current->Digits += Digit (Tag[Index]);
    }
  }
  if (Parts[Count - 1].Width == 0 || Parts[0].Width != Parts[0].Letters) {
    return FALSE;
  }
  if (Parts[0].Width == 1) {
    return Parts[0].First == 'x' && Count > 1;
  }
  Part = 1;
  if (Parts[0].Width <= 3) {
    while (Part < Count && Part <= 3 && Parts[Part].Letters == 3 && Parts[Part].Width == 3) {
      Part++;
    }
  }
  if (Part < Count && Parts[Part].Letters == 4 && Parts[Part].Width == 4) {
    Part++;
  }
  if (Part < Count && ((Parts[Part].Letters == 2 && Parts[Part].Width == 2) ||
                       (Parts[Part].Digits == 3 && Parts[Part].Width == 3))) {
    Part++;
  }
  FirstVariant = Part;
  while (Part < Count && (Parts[Part].Width >= 5 ||
                          (Parts[Part].Width == 4 && Digit (Parts[Part].First)))) {
    for (Previous = FirstVariant; Previous < Part; Previous++) {
      if (Parts[Previous].Width != Parts[Part].Width) {
        continue;
      }
      for (Offset = 0; Offset < Parts[Part].Width; Offset++) {
        if (Lower (Tag[Parts[Previous].Start + Offset]) != Lower (Tag[Parts[Part].Start + Offset])) {
          break;
        }
      }
      if (Offset == Parts[Part].Width) {
        return FALSE;
      }
    }
    Part++;
  }
  while (Part < Count && Parts[Part].Width == 1) {
    CHAR8 Code = Parts[Part].First;
    UINTN Bit = Digit (Code) ? Code - '0' : Code - 'a' + 10;
    Part++;
    if (Code == 'x') {
      return Part < Count;
    }
    if ((Extensions & (1ULL << Bit)) != 0 || Part == Count || Parts[Part].Width < 2) {
      return FALSE;
    }
    Extensions |= 1ULL << Bit;
    do {
      Part++;
    } while (Part < Count && Parts[Part].Width >= 2);
  }
  return Part == Count;
}

STATIC VOID
ParseReply (LANGUAGE_REPLY *Reply, UINTN Capacity, UINTN Size, BOOLEAN AllowEmpty, BOOLEAN Retried)
{
  UINTN End = 0, Start, Index;
  if (Size == 0 || Size > Capacity) {
    Reply->Issue = "invalid-success-size";
    return;
  }
  while (End < Size && Reply->Buffer[End] != 0) {
    End++;
  }
  if (End == Size) {
    Reply->Issue = "missing-nul";
    return;
  }
  // Lenovo reports capacity on success. A changed size must describe the string exactly.
  if ((Size != Capacity && End + 1 != Size) || (Retried && End + 1 != Capacity)) {
    Reply->Issue = "inconsistent-success-size";
    return;
  }
  for (Index = End + 1; Index < Capacity; Index++) {
    if (Reply->Buffer[Index] != 0 && (UINT8)Reply->Buffer[Index] != 0xFF) {
      Reply->Issue = "data-after-nul";
      return;
    }
  }
  if (End == 0 && AllowEmpty) {
    return;
  }
  Start = 0;
  for (Index = 0; Index <= End; Index++) {
    if (Index != End && Reply->Buffer[Index] != ';') {
      continue;
    }
    if (Reply->Count == LANGUAGE_MAX_CODES) {
      Reply->Issue = "language-count-limit";
      break;
    }
    if (!ValidTag (Reply->Buffer + Start, Index - Start)) {
      Reply->Issue = "invalid-language-code";
      break;
    }
    Reply->Codes[Reply->Count] = Reply->Buffer + Start;
    Reply->Lengths[Reply->Count++] = Index - Start;
    Reply->Buffer[Index] = '\0';
    Start = Index + 1;
  }
  if (Reply->Issue != NULL) {
    Reply->Count = 0;
  }
}

STATIC VOID
Query (CONST EFI_HII_STRING_PROTOCOL *Protocol, EFI_HII_HANDLE Handle, CONST CHAR8 *Primary,
       LANGUAGE_REPLY *Reply)
{
  UINTN Attempt, Capacity = LANGUAGE_INITIAL_BYTES, Size, Index;
  Reply->Count = 0;
  Reply->Issue = NULL;
  for (Attempt = 0; Attempt < 2; Attempt++) {
    SetMem (Reply->Buffer, sizeof Reply->Buffer, 0xFF);
    Size = Capacity;
    Reply->Status = Primary == NULL ?
      Protocol->GetLanguages (Protocol, Handle, Reply->Buffer, &Size) :
      Protocol->GetSecondaryLanguages (Protocol, Handle, Primary, Reply->Buffer, &Size);
    for (Index = Capacity; Index < sizeof Reply->Buffer; Index++) {
      if ((UINT8)Reply->Buffer[Index] != 0xFF) {
        Reply->Issue = "write-past-capacity";
        return;
      }
    }
    if (Reply->Status != EFI_BUFFER_TOO_SMALL) {
      if (Reply->Status == EFI_SUCCESS) {
        ParseReply (Reply, Capacity, Size, Primary != NULL, Attempt != 0);
      }
      return;
    }
    if (Size <= Capacity || Size > LANGUAGE_MAX_BYTES) {
      Reply->Issue = "invalid-required-size";
      return;
    }
    Capacity = Size;
  }
  Reply->Issue = "retry-limit";
}

STATIC VOID
WriteCodes (JSON_OUTPUT *Output, CONST LANGUAGE_REPLY *Reply)
{
  UINTN Index;
  Out (Output, "[");
  for (Index = 0; Index < Reply->Count; Index++) {
    if (Index != 0) {
      Out (Output, ",");
    }
    JsonAscii (Output, Reply->Codes[Index], Reply->Lengths[Index]);
  }
  Out (Output, "]");
}

STATIC BOOLEAN
PreviousPrefix (CONST LANGUAGE_REPLY *Languages, UINTN Index)
{
  UINTN Previous, Offset;
  // Lenovo can match a shorter header against a longer requested code.
  for (Previous = 0; Previous < Index; Previous++) {
    if (Languages->Lengths[Previous] > Languages->Lengths[Index]) {
      continue;
    }
    for (Offset = 0; Offset < Languages->Lengths[Previous]; Offset++) {
      if (Lower (Languages->Codes[Previous][Offset]) != Lower (Languages->Codes[Index][Offset])) {
        break;
      }
    }
    if (Offset == Languages->Lengths[Previous]) {
      return TRUE;
    }
  }
  return FALSE;
}

STATIC BOOLEAN
ContiguousSuffix (CONST LANGUAGE_REPLY *Languages, UINTN First, CONST LANGUAGE_REPLY *Secondary)
{
  UINTN Index;
  if (Secondary->Count > Languages->Count - First) {
    return FALSE;
  }
  for (Index = 0; Index < Secondary->Count; Index++) {
    if (Secondary->Lengths[Index] != Languages->Lengths[First + Index] ||
        CompareMem (Secondary->Codes[Index], Languages->Codes[First + Index], Secondary->Lengths[Index]) != 0) {
      return FALSE;
    }
  }
  return TRUE;
}

STATIC CONST CHAR8 *
WriteSecondary (JSON_OUTPUT *Output, CONST EFI_HII_STRING_PROTOCOL *Protocol, EFI_HII_HANDLE Handle,
                CONST LANGUAGE_REPLY *Languages, CONST MEMORY_SNAPSHOT *Map)
{
  LANGUAGE_REPLY Secondary;
  UINTN Index = 0;
  Out (Output, ",\"secondary\":[");
  if (!ReadableProtocolCode (Map, (CONST VOID *)(UINTN)Protocol->GetSecondaryLanguages)) {
    Out (Output, "]");
    return "secondary-method-unavailable";
  }
  while (Index < Languages->Count && !EFI_ERROR (Output->Status)) {
    CONST CHAR8 *Issue;
    if (PreviousPrefix (Languages, Index)) {
      Out (Output, "]");
      return "primary-language-ambiguous";
    }
    Query (Protocol, Handle, Languages->Codes[Index], &Secondary);
    Issue = Secondary.Issue;
    if (Issue == NULL && Secondary.Status == EFI_SUCCESS && !ContiguousSuffix (Languages, Index + 1, &Secondary)) {
      Issue = "secondary-list-inconsistent";
    }
    if (Issue == NULL && Secondary.Status != EFI_SUCCESS) {
      Issue = Secondary.Status == EFI_INVALID_LANGUAGE ? "no-secondary-list-reported" : "secondary-query-failed";
    }
    Out (Output, "%a{\"primary\":", Index == 0 ? "" : ",");
    JsonAscii (Output, Languages->Codes[Index], Languages->Lengths[Index]);
    Out (Output, ",\"status\":");
    JsonStatus (Output, Secondary.Status);
    Out (Output, ",\"codes\":");
    if (Issue == NULL) {
      WriteCodes (Output, &Secondary);
    } else {
      Out (Output, "null,\"reason\":\"%a\"", Issue);
    }
    Out (Output, "}");
    if (Issue != NULL) {
      Out (Output, "]");
      // INVALID_LANGUAGE can mean no secondary codes, but it does not prove the next boundary.
      if (Secondary.Issue == NULL && Secondary.Status == EFI_INVALID_LANGUAGE) {
        return Index + 1 == Languages->Count ? NULL : "primary-boundaries-unverified";
      }
      return Issue;
    }
    Index += 1 + Secondary.Count;
  }
  Out (Output, "]");
  return NULL;
}

HII_PROTOCOL_PROBE
LocateHiiString (EFI_LOCATE_PROTOCOL Locate)
{
  HII_PROTOCOL_PROBE Probe = {EFI_NOT_STARTED, NULL};
  Probe.Status = Locate (&gEfiHiiStringProtocolGuid, NULL, &Probe.Interface);
  return Probe;
}

STATIC VOID
WriteHandleLanguages (JSON_OUTPUT *Output, CONST HII_ENTRY *Entry, UINT32 StringsBit,
                      CONST MEMORY_SNAPSHOT *Map, CONST EFI_HII_STRING_PROTOCOL *Protocol,
                      CONST CHAR8 *ServiceState, CONST CHAR8 *ServiceIssue)
{
  LANGUAGE_REPLY Languages = {.Status = EFI_NOT_STARTED};
  CONST CHAR8 *State = "unavailable", *Issue;
  BOOLEAN HasLanguages = FALSE;

  if (Entry->Handle == NULL || !Entry->InAll || (Entry->Types & StringsBit) == 0) {
    Issue = "all-or-strings-membership-unverified";
  } else if (ServiceIssue != NULL) {
    State = ServiceState;
    Issue = ServiceIssue;
  } else {
    Query (Protocol, Entry->Handle, NULL, &Languages);
    Issue = Languages.Issue;
    if (Issue == NULL && Languages.Status != EFI_SUCCESS) {
      Issue = "language-query-failed";
    }
    HasLanguages = Issue == NULL;
    State = HasLanguages ? "complete" : "error";
  }

  Out (Output, ",\"get_languages_status\":");
  JsonStatus (Output, Languages.Status);
  Out (Output, ",\"codes\":");
  if (HasLanguages) {
    WriteCodes (Output, &Languages);
    Issue = WriteSecondary (Output, Protocol, Entry->Handle, &Languages, Map);
    if (Issue != NULL) {
      State = "partial";
    }
  } else {
    Out (Output, "null,\"secondary\":[]");
  }
  Out (Output, ",\"state\":\"%a\"", State);
  if (Issue != NULL) {
    Out (Output, ",\"reason\":\"%a\"", Issue);
  }
}

VOID
WriteHiiLanguages (JSON_OUTPUT *Output, CONST HII_ENTRY *Entries, UINTN Count, UINT32 StringsBit,
                   CONST MEMORY_SNAPSHOT *Map)
{
  UINTN Index;
  HII_PROTOCOL_PROBE Probe = Output->StringService;
  CONST EFI_HII_STRING_PROTOCOL *Protocol = Probe.Interface;
  CONST CHAR8 *State = "error", *Issue = NULL;

  if (Probe.Status == EFI_NOT_FOUND || Probe.Status == EFI_UNSUPPORTED) {
    State = "unavailable";
    Issue = "global-string-protocol-not-found";
  } else if (Probe.Status != EFI_SUCCESS) {
    Issue = "global-string-lookup-failed";
  } else if (Protocol == NULL) {
    Issue = "global-string-interface-null";
  } else if (!ReadableProtocol (Map, Protocol, sizeof *Protocol)) {
    Issue = "global-string-interface-unreadable";
  } else if (!ReadableProtocolCode (Map, (CONST VOID *)(UINTN)Protocol->GetLanguages)) {
    Issue = "global-get-languages-unreadable";
  } else {
    State = "available";
  }

  Out (Output, ",\"string_service\":{\"scope\":\"global\",\"state\":\"%a\",\"locate_status\":", State);
  JsonStatus (Output, Probe.Status);
  if (Issue != NULL) {
    Out (Output, ",\"reason\":\"%a\"", Issue);
  }
  Out (Output, "},\"string_languages\":[");
  for (Index = 0; Index < Count && !EFI_ERROR (Output->Status); Index++) {
    Out (Output, "%a{\"id\":%u", Index == 0 ? "" : ",", Index);
    if (!EFI_ERROR (Output->Status)) {
      WriteHandleLanguages (Output, &Entries[Index], StringsBit, Map, Protocol, State, Issue);
    }
    Out (Output, "}");
  }
  Out (Output, "]");
}

#endif
