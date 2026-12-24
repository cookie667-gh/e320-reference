#ifndef E320_INSPECTOR_H
#define E320_INSPECTOR_H

#include <Uefi.h>
#include <Protocol/SimpleFileSystem.h>

typedef struct {
  EFI_STATUS Status;
  VOID *Interface;
} HII_PROTOCOL_PROBE;

typedef struct {
  EFI_FILE_PROTOCOL *File;
  EFI_STATUS Status;
#if INSPECTOR_HII_LANGUAGES
  HII_PROTOCOL_PROBE StringService;
#endif
} JSON_OUTPUT;

typedef struct {
  EFI_MEMORY_DESCRIPTOR *Buffer;
  UINTN Size;
  UINTN Step;
} MEMORY_SNAPSHOT;

MEMORY_SNAPSHOT MemorySnapshot (VOID);
BOOLEAN Readable (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer, UINTN Size);
BOOLEAN ReadableProtocol (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer, UINTN Size);
#if INSPECTOR_HII_LANGUAGES
BOOLEAN ReadableProtocolCode (CONST MEMORY_SNAPSHOT *Map, CONST VOID *Pointer);
#endif

VOID EFIAPI Out (JSON_OUTPUT *Output, CONST CHAR8 *Format, ...);
VOID JsonString (JSON_OUTPUT *Output, CONST CHAR16 *Text);
VOID JsonAscii (JSON_OUTPUT *Output, CONST CHAR8 *Text, UINTN Length);
VOID JsonHex (JSON_OUTPUT *Output, CONST UINT8 *Data, UINTN Size);
VOID JsonStatus (JSON_OUTPUT *Output, EFI_STATUS Status);
EFI_STATUS SaveBinary (EFI_FILE_PROTOCOL *Directory, CHAR16 *Name, CONST VOID *Data, UINTN Size);
EFI_STATUS OpenBootUsb (EFI_HANDLE Image, EFI_FILE_PROTOCOL **Root);
EFI_STATUS NewReportDirectory (EFI_FILE_PROTOCOL *Root, EFI_FILE_PROTOCOL **Directory, CHAR16 *Name, UINTN NameSize);
VOID WriteSystem (JSON_OUTPUT *Output, EFI_SYSTEM_TABLE *SystemTable);
VOID WriteHii (JSON_OUTPUT *Output, CONST EFI_SYSTEM_TABLE *SystemTable, EFI_FILE_PROTOCOL *Directory);
VOID WriteVariables (JSON_OUTPUT *Output);

#endif
