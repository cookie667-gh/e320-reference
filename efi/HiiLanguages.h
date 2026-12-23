#ifndef E320_HII_LANGUAGES_H
#define E320_HII_LANGUAGES_H

#include "HiiAdvanced.h"

VOID
WriteHiiLanguages (JSON_OUTPUT *Output, CONST HII_ENTRY *Entries, UINTN Count, UINT32 StringsBit,
                   CONST MEMORY_SNAPSHOT *Map, EFI_HANDLE_PROTOCOL GetInterface);

#endif
