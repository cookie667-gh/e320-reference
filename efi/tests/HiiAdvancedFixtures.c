#include "../HiiAdvanced.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/UefiLib.h>

typedef enum {
  Absent, Confirmed, UnknownHii, MultiplePublishers, BadPointer, ReverseError,
  DuplicateRows, WrongOwner, PartialInventory, BadLayout, NullHii, LookupError, InterfaceError,
  NullReverseOwner
} ADVANCED_CASE;

STATIC CONST EFI_GUID mGuid = {
  0x821d8b77, 0x246d, 0x4e96, {0x8e, 0x10, 0x34, 0x67, 0xd5, 0x6a, 0xb1, 0xba}
};
STATIC CONST EFI_HANDLE mPublisher = (EFI_HANDLE)(UINTN)0x1122334455667788ULL;
STATIC CONST EFI_HANDLE mOther = (EFI_HANDLE)(UINTN)0x8877665544332211ULL;
STATIC CONST EFI_HII_HANDLE mHii = (EFI_HII_HANDLE)(UINTN)0x5566778899AABBCCULL;
STATIC CONST EFI_HII_HANDLE mUnknownHii = (EFI_HII_HANDLE)(UINTN)0xA1B2C3D4E5F60123ULL;

STATIC ADVANCED_CASE mCase;
STATIC UINTN mLookups, mProbes, mReportLength;
STATIC CHAR8 mReport[768];
STATIC UINT8 mRecord[16];

STATIC EFI_STATUS EFIAPI
LocateFixture (EFI_LOCATE_SEARCH_TYPE SearchType, EFI_GUID *Protocol, VOID *SearchKey,
               UINTN *Count, EFI_HANDLE **Buffer)
{
  mLookups++;
  if (SearchType != ByProtocol || !CompareGuid (Protocol, &mGuid) || SearchKey != NULL) {
    return EFI_INVALID_PARAMETER;
  }
  if (mCase == Absent) {
    return EFI_NOT_FOUND;
  }
  if (mCase == LookupError) {
    return EFI_DEVICE_ERROR;
  }
  *Count = mCase == MultiplePublishers ? 2 : 1;
  *Buffer = AllocatePool (*Count * sizeof (**Buffer));
  if (*Buffer == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }
  (*Buffer)[0] = mPublisher;
  if (*Count == 2) {
    (*Buffer)[1] = mOther;
  }
  return EFI_SUCCESS;
}

STATIC EFI_STATUS EFIAPI
ReadFixture (EFI_HANDLE Handle, EFI_GUID *Protocol, VOID **Interface)
{
  mProbes++;
  if (Handle != mPublisher || !CompareGuid (Protocol, &mGuid) || mCase == InterfaceError) {
    return EFI_DEVICE_ERROR;
  }
  *Interface = mCase == BadPointer ? (VOID *)(MAX_UINTN - 3) : mRecord;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS EFIAPI
WriteFixture (EFI_FILE_PROTOCOL *File, UINTN *Size, VOID *Buffer)
{
  if (*Size >= sizeof (mReport) - mReportLength) {
    return EFI_BAD_BUFFER_SIZE;
  }
  CopyMem (mReport + mReportLength, Buffer, *Size);
  mReportLength += *Size;
  mReport[mReportLength] = 0;
  return EFI_SUCCESS;
}

EFI_STATUS
CheckAdvancedFixtures (VOID)
{
  STATIC CONST struct {
    ADVANCED_CASE Case;
    CONST CHAR8 *Name;
    UINTN Probes;
  } Cases[] = {
    {Absent, "absent", 0}, {Confirmed, "confirmed", 1}, {UnknownHii, "unknown-hii", 1},
    {MultiplePublishers, "multiple-publishers", 0}, {BadPointer, "bad-pointer", 1},
    {ReverseError, "reverse-error", 1}, {DuplicateRows, "duplicate-rows", 1},
    {WrongOwner, "wrong-owner", 1}, {PartialInventory, "partial-inventory", 1},
    {BadLayout, "bad-layout", 1}, {NullHii, "null-hii", 1}, {LookupError, "lookup-error", 0},
    {InterfaceError, "interface-error", 1}, {NullReverseOwner, "null-reverse-owner", 1}
  };
  EFI_FILE_PROTOCOL Sink = {.Write = WriteFixture};
  UINTN Index, Count;
  EFI_HII_HANDLE Embedded;

  for (Index = 0; Index < ARRAY_SIZE (Cases); Index++) {
    HII_ENTRY Entries[] = {
      {.Handle = mUnknownHii, .DriverStatus = EFI_SUCCESS, .DriverHandle = mOther},
      {.Handle = mHii, .DriverStatus = EFI_SUCCESS, .DriverHandle = mPublisher},
    };
    JSON_OUTPUT Output = {&Sink, EFI_SUCCESS};
    mCase = Cases[Index].Case;
    mLookups = mProbes = mReportLength = 0;
    Count = ARRAY_SIZE (Entries);
    Embedded = mHii;
    if (mCase == UnknownHii || mCase == PartialInventory) {
      Count = 1;
    } else if (mCase == DuplicateRows) {
      Entries[0].Handle = mHii;
    } else if (mCase == ReverseError) {
      Entries[1].DriverStatus = EFI_DEVICE_ERROR;
    } else if (mCase == WrongOwner) {
      Entries[1].DriverHandle = mOther;
    } else if (mCase == NullReverseOwner) {
      Entries[1].DriverHandle = NULL;
    } else if (mCase == NullHii) {
      Embedded = NULL;
    }
    WriteUnaligned32 ((UINT32 *)mRecord, mCase == BadLayout ? 32 : 16);
    WriteUnaligned16 ((UINT16 *)(mRecord + 4), 2);
    WriteUnaligned16 ((UINT16 *)(mRecord + 6), 0xE703);
    WriteUnaligned64 ((UINT64 *)(mRecord + 8), (UINT64)(UINTN)Embedded);
    WriteLenovoAdvanced (&Output, Entries, Count, mCase != PartialInventory, LocateFixture, ReadFixture);
    if (EFI_ERROR (Output.Status) || mLookups != 1 || mProbes != Cases[Index].Probes) {
      Print (L"E320_DRIVER_ERROR advanced case %a\n", Cases[Index].Name);
      return EFI_COMPROMISED_DATA;
    }
    Print (L"E320_ADVANCED_CASE %a %a\n", Cases[Index].Name, mReport);
  }
  return EFI_SUCCESS;
}
