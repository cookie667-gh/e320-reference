#include "Inspector.h"

#include <Library/BaseLib.h>
#include <Library/DevicePathLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/BlockIo.h>
#include <Protocol/LoadedImage.h>

STATIC EFI_STATUS
WriteBytes (EFI_FILE_PROTOCOL *File, CONST VOID *Data, UINTN Size)
{
  UINTN Written = Size;
  EFI_STATUS Status = File->Write (File, &Written, (VOID *)Data);
  return !EFI_ERROR (Status) && Written != Size ? EFI_DEVICE_ERROR : Status;
}

VOID
EFIAPI
Out (JSON_OUTPUT *Output, CONST CHAR8 *Format, ...)
{
  CHAR8 Buffer[768];
  VA_LIST Args;
  UINTN Count;
  if (EFI_ERROR (Output->Status)) {
    return;
  }
  VA_START (Args, Format);
  Count = AsciiVSPrint (Buffer, sizeof Buffer, Format, Args);
  VA_END (Args);
  if (Count >= sizeof Buffer - 1) {
    Output->Status = EFI_BAD_BUFFER_SIZE;
    return;
  }
  Output->Status = WriteBytes (Output->File, Buffer, Count);
}

STATIC VOID
Escape (JSON_OUTPUT *Output, UINT16 C)
{
  if (C == '"' || C == '\\') {
    Out (Output, "\\%c", C);
  } else if (C >= 0x20 && C < 0x7f) {
    Out (Output, "%c", C);
  } else {
    Out (Output, "\\u%04x", C);
  }
}

VOID
JsonString (JSON_OUTPUT *Output, CONST CHAR16 *Text)
{
  UINTN Index;
  if (Text == NULL) {
    Out (Output, "null");
    return;
  }
  Out (Output, "\"");
  for (Index = 0; Index < 4096 && Text[Index] != 0; Index++) {
    Escape (Output, Text[Index]);
  }
  Out (Output, "\"");
}

VOID
JsonAscii (JSON_OUTPUT *Output, CONST CHAR8 *Text, UINTN Length)
{
  UINTN Index;
  Out (Output, "\"");
  for (Index = 0; Index < Length && Text[Index] != 0; Index++) {
    Escape (Output, (UINT8) Text[Index]);
  }
  Out (Output, "\"");
}

VOID
JsonHex (JSON_OUTPUT *Output, CONST UINT8 *Data, UINTN Size)
{
  STATIC CONST CHAR8 Digits[] = "0123456789abcdef";
  CHAR8 Chunk[257];
  UINTN Start, Index, Count;
  Out (Output, "\"");
  for (Start = 0; Start < Size && !EFI_ERROR (Output->Status); Start += Count) {
    Count = MIN (128U, Size - Start);
    for (Index = 0; Index < Count; Index++) {
      Chunk[Index * 2] = Digits[Data[Start + Index] >> 4];
      Chunk[Index * 2 + 1] = Digits[Data[Start + Index] & 15];
    }
    Chunk[Count * 2] = 0;
    Out (Output, "%a", Chunk);
  }
  Out (Output, "\"");
}

VOID
JsonStatus (JSON_OUTPUT *Output, EFI_STATUS Status)
{
  Out (Output, "{\"code\":\"0x%016Lx\",\"message\":\"%r\"}", (UINT64) Status, Status);
}

EFI_STATUS
SaveBinary (EFI_FILE_PROTOCOL *Directory, CHAR16 *Name, CONST VOID *Data, UINTN Size)
{
  EFI_FILE_PROTOCOL *File;
  EFI_STATUS Status, CloseStatus;
  Status = Directory->Open (Directory, &File, Name, EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE |
                            EFI_FILE_MODE_CREATE, 0);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  Status = WriteBytes (File, Data, Size);
  if (!EFI_ERROR (Status)) {
    Status = File->Flush (File);
  }
  CloseStatus = File->Close (File);
  return EFI_ERROR (Status) ? Status : CloseStatus;
}

STATIC BOOLEAN
IsUsbPath (EFI_DEVICE_PATH_PROTOCOL *Path)
{
  EFI_DEVICE_PATH_PROTOCOL *Node;
  if (!IsDevicePathValid (Path, 4096)) {
    return FALSE;
  }
  for (Node = Path; !IsDevicePathEnd (Node); Node = NextDevicePathNode (Node)) {
    if (DevicePathType (Node) == MESSAGING_DEVICE_PATH &&
        (DevicePathSubType (Node) == MSG_USB_DP || DevicePathSubType (Node) == MSG_USB_WWID_DP ||
         DevicePathSubType (Node) == MSG_USB_CLASS_DP)) {
      return TRUE;
    }
  }
  return FALSE;
}

STATIC EFI_STATUS
CheckFat (EFI_BLOCK_IO_PROTOCOL *Block)
{
  EFI_BLOCK_IO_MEDIA *Media = Block->Media;
  EFI_STATUS Status;
  UINT8 *Buffer;
  UINTN Pages, Alignment;
  UINT32 Bytes, Cluster, Reserved, Fats, Root, Total, Fat, Metadata, Clusters, RootCluster;
  BOOLEAN Valid = FALSE;
  if (Media == NULL || !Media->MediaPresent || Media->ReadOnly) {
    return EFI_WRITE_PROTECTED;
  }
  Bytes = Media->BlockSize;
  Alignment = MAX (1U, Media->IoAlign);
  if ((Bytes != 512 && Bytes != 1024 && Bytes != 2048 && Bytes != 4096) ||
      Alignment > 65536 || (Alignment & (Alignment - 1)) != 0) {
    return EFI_UNSUPPORTED;
  }
  Pages = EFI_SIZE_TO_PAGES (Bytes);
  Buffer = AllocateAlignedPages (Pages, Alignment);
  if (Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  Status = Block->ReadBlocks (Block, Media->MediaId, 0, Bytes, Buffer);
  if (!EFI_ERROR (Status)) {
    Cluster = Buffer[13];
    Reserved = ReadUnaligned16 ((CONST UINT16 *) (Buffer + 14));
    Fats = Buffer[16];
    Root = ReadUnaligned16 ((CONST UINT16 *) (Buffer + 17));
    Total = ReadUnaligned16 ((CONST UINT16 *) (Buffer + 19));
    Fat = ReadUnaligned16 ((CONST UINT16 *) (Buffer + 22));
    RootCluster = ReadUnaligned32 ((CONST UINT32 *) (Buffer + 44));
    if (Total == 0) {
      Total = ReadUnaligned32 ((CONST UINT32 *) (Buffer + 32));
    }
    if (Fat == 0 && Root == 0) {
      Fat = ReadUnaligned32 ((CONST UINT32 *) (Buffer + 36));
    }
    if ((Buffer[0] == 0xe9 || (Buffer[0] == 0xeb && Buffer[2] == 0x90)) &&
        Buffer[510] == 0x55 && Buffer[511] == 0xaa &&
        ReadUnaligned16 ((CONST UINT16 *) (Buffer + 11)) == Bytes &&
        Reserved != 0 && (Fats == 1 || Fats == 2) && Fat != 0 && Fat < MAX_UINT32 / 4 &&
        Cluster >= 1 && Cluster <= 128 && (Cluster & (Cluster - 1)) == 0 &&
        Total != 0 && (UINT64)(Total - 1) <= Media->LastBlock) {
      Metadata = Reserved + Fats * Fat + (Root * 32 + Bytes - 1) / Bytes;
      if (Total > Metadata) {
        Clusters = (Total - Metadata) / Cluster;
        Valid = Clusters > 0 && (Clusters < 65525 ? Root != 0 :
          Root == 0 && RootCluster >= 2 && RootCluster - 2 < Clusters);
      }
    }
    Status = Valid ? EFI_SUCCESS : EFI_UNSUPPORTED;
  }
  FreeAlignedPages (Buffer, Pages);
  return Status;
}

EFI_STATUS
OpenBootUsb (EFI_HANDLE Image, EFI_FILE_PROTOCOL **Root)
{
  EFI_LOADED_IMAGE_PROTOCOL *Loaded;
  EFI_DEVICE_PATH_PROTOCOL *Path;
  EFI_BLOCK_IO_PROTOCOL *Block;
  EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *Fs;
  EFI_STATUS Status;
  Status = gBS->HandleProtocol (Image, &gEfiLoadedImageProtocolGuid, (VOID **)&Loaded);
  if (EFI_ERROR (Status) || Loaded->DeviceHandle == NULL) {
    return EFI_NOT_FOUND;
  }
  Status = gBS->HandleProtocol (Loaded->DeviceHandle, &gEfiDevicePathProtocolGuid, (VOID **)&Path);
  if (EFI_ERROR (Status) || !IsUsbPath (Path)) {
    return EFI_ACCESS_DENIED;
  }
  Status = gBS->HandleProtocol (Loaded->DeviceHandle, &gEfiBlockIoProtocolGuid, (VOID **)&Block);
  if (!EFI_ERROR (Status)) {
    Status = CheckFat (Block);
  }
  if (EFI_ERROR (Status)) {
    return Status;
  }
  Status = gBS->HandleProtocol (Loaded->DeviceHandle, &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs);
  return EFI_ERROR (Status) ? Status : Fs->OpenVolume (Fs, Root);
}

EFI_STATUS
NewReportDirectory (EFI_FILE_PROTOCOL *Root, EFI_FILE_PROTOCOL **Directory, CHAR16 *Name, UINTN NameSize)
{
  UINTN Index;
  EFI_FILE_PROTOCOL *Existing;
  EFI_STATUS Status;
  for (Index = 1; Index <= 9999; Index++) {
    UnicodeSPrint (Name, NameSize, L"E320-%04u", Index);
    Status = Root->Open (Root, &Existing, Name, EFI_FILE_MODE_READ, 0);
    if (!EFI_ERROR (Status)) {
      Existing->Close (Existing);
      continue;
    }
    if (Status != EFI_NOT_FOUND) {
      return Status;
    }
    return Root->Open (Root, Directory, Name, EFI_FILE_MODE_CREATE | EFI_FILE_MODE_READ |
                       EFI_FILE_MODE_WRITE, EFI_FILE_DIRECTORY);
  }
  return EFI_VOLUME_FULL;
}
