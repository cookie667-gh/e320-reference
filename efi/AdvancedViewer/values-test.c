#include "Values.h"
#include <assert.h>
#include <string.h>

typedef struct {
  EFI_STATUS Status;
  UINTN Offered;
  UINTN Reported;
  UINT32 Attributes;
  UINT8 Byte;
  BOOLEAN Partial;
} READ_STEP;

STATIC CONST READ_STEP *mSteps;
STATIC UINTN mCalls, mCount;
STATIC EFI_GUID mGuid = {0x4dfbbaab, 0x1392, 0x4fde, {0xab, 0xb8, 0xc4, 0x1c, 0xc5, 0xad, 0x7d, 0x5d}};

STATIC EFI_STATUS EFIAPI
Fixture (CHAR16 *Name, EFI_GUID *Guid, UINT32 *Attrs, UINTN *Size, VOID *Data)
{
  assert (Name[0] == L'S' && Name[4] == L'p' && Name[5] == 0 && Guid == &mGuid);
  assert (mCalls < mCount);
  CONST READ_STEP *Step = &mSteps[mCalls++];
  assert (*Size == Step->Offered);
  if (Data == NULL) {
    assert (Attrs != NULL && *Size == 0);
    if (Step->Status == EFI_BUFFER_TOO_SMALL) {
      *Attrs = 7;
    }
  } else if (Step->Status == EFI_SUCCESS) {
    UINTN Write = MIN (Step->Offered, Step->Reported);
    *Attrs = Step->Attributes;
    memset (Data, Step->Byte, Write - (Step->Partial && Write != 0));
  }
  *Size = Step->Reported;
  return Step->Status;
}

#define PROBE(N) {EFI_BUFFER_TOO_SMALL, 0, N, 0, 0, FALSE}
#define GOOD(N) {EFI_SUCCESS, N, N, 7, 0x42, FALSE}
#define GROW(Old, New) {EFI_BUFFER_TOO_SMALL, Old, New, 0, 0, FALSE}

STATIC VOID
RunRead (CONST READ_STEP *Steps, UINTN Count, UINTN Minimum, UINTN Capacity, UINTN Expected, VIEWER_READ_STATE State)
{
  UINT8 Buffer[VIEWER_VARIABLE_LIMIT + 1];
  VIEWER_READ_REPORT Report;
  mSteps = Steps;
  mCalls = 0;
  mCount = Count;
  Buffer[Capacity] = 0xBD;
  ViewerRead (Fixture, L"Setup", &mGuid, Buffer, Capacity, Minimum, &Report);
  assert (Report.State == State && Report.Size == Expected && Report.Steps == Count);
  for (UINTN Index = 0; Index < Count; Index++) {
    assert (Report.Trace[Index].Status == Steps[Index].Status);
    assert (Report.Trace[Index].Offered == Steps[Index].Offered);
    assert (Report.Trace[Index].Size == Steps[Index].Reported);
  }
  assert (Report.Trace[0].Phase == ReadProbe);
  if (Count >= 3 && Expected != 0) {
    assert (Report.Trace[Count - 1].Phase == ReadCompare);
    assert (Report.Trace[Count - 1].Attributes == 7);
  }
  assert (mCalls == Count && Buffer[Capacity] == 0xBD);
  if (Expected != 0) {
    assert (Buffer[Expected - 1] == 0x42);
  }
}

#define READ(Minimum, Capacity, Expected, State, ...) do { \
  CONST READ_STEP Steps[] = {__VA_ARGS__}; \
  RunRead (Steps, sizeof Steps / sizeof Steps[0], Minimum, Capacity, Expected, State); \
} while (0)

STATIC VOID
TestRead (VOID)
{
  READ (735, 4096, 735, ReadVerified, PROBE (735), GOOD (735), GOOD (735));
  READ (735, 4096, 4096, ReadVerified, PROBE (4096), GOOD (4096), GOOD (4096));
  READ (21, 4096, 21, ReadVerified, PROBE (21), GOOD (21), GOOD (21));
  READ (21, 4096, 37, ReadVerified, PROBE (37), GOOD (37), GOOD (37));
  READ (735, 4096, 0, ReadInvalidSize, PROBE (734));
  READ (21, 4096, 0, ReadInvalidSize, PROBE (20));
  READ (735, 4096, 0, ReadInvalidSize, PROBE (4097));
  READ (735, 775, 0, ReadInvalidSize, PROBE (776));
  READ (735, 4096, 0, ReadMissing, {EFI_NOT_FOUND, 0, 0, 0, 0, FALSE});
  READ (735, 4096, 0, ReadInvalidSize, {EFI_SUCCESS, 0, 0, 0, 0, FALSE});
  READ (735, 4096, 775, ReadVerified, PROBE (735), GROW (735, 775), GOOD (775), GOOD (775));
  READ (735, 4096, 780, ReadVerified, PROBE (775), GOOD (775), GROW (775, 780), GOOD (780), GOOD (780));
  READ (735, 4096, 0, ReadInvalidSize, PROBE (775), GROW (775, 4097));
  READ (735, 4096, 0, ReadInvalidSize, PROBE (775), GROW (775, 775));
  READ (735, 4096, 0, ReadUnstable, PROBE (775), GROW (775, 776), GROW (776, 777), GROW (777, 778));
  READ (735, 4096, 735, ReadVerified, PROBE (775), {EFI_SUCCESS, 775, 735, 7, 0x42, FALSE}, GOOD (735));
  READ (735, 4096, 0, ReadInvalidSize, PROBE (775), {EFI_SUCCESS, 775, 734, 7, 0x42, FALSE});
  READ (735, 4096, 0, ReadInvalidSize, PROBE (775), {EFI_SUCCESS, 775, 776, 7, 0x42, FALSE});
  READ (735, 4096, 0, ReadMismatch, PROBE (775), GOOD (775), {EFI_SUCCESS, 775, 774, 7, 0x42, FALSE});
  READ (735, 4096, 0, ReadMismatch, PROBE (775), GOOD (775), {EFI_SUCCESS, 775, 775, 3, 0x42, FALSE});
  READ (735, 4096, 0, ReadMismatch, PROBE (775), GOOD (775), {EFI_SUCCESS, 775, 775, 7, 0x43, FALSE});
  READ (735, 4096, 0, ReadFailed, PROBE (775), GOOD (775), {EFI_DEVICE_ERROR, 775, 775, 7, 0, FALSE});
  READ (735, 4096, 0, ReadMismatch, PROBE (775), {EFI_SUCCESS, 775, 775, 7, 0x42, TRUE},
        {EFI_SUCCESS, 775, 775, 7, 0x42, TRUE});
  READ (735, 4096, 0, ReadMismatch, PROBE (775), GOOD (775), {EFI_SUCCESS, 775, 775, 7, 0x42, TRUE});
  READ (735, 4096, 0, ReadMissing, PROBE (775), {EFI_NOT_FOUND, 775, 775, 0, 0, FALSE});
  READ (735, 4096, 0, ReadFailed, PROBE (775), {EFI_SECURITY_VIOLATION, 775, 775, 0, 0, FALSE});
  VIEWER_READ_REPORT Report = {0};
  UINT8 Buffer[2] = {0xAA, 0x55};
  UINT32 Value = 0;
  ViewerRead (NULL, L"Setup", &mGuid, Buffer, sizeof Buffer, 1, &Report);
  assert (Report.State == ReadNoService && Report.Steps == 0);
  assert (ViewerField (FALSE, &Report, Buffer, 0, 1, &Value) == FieldUnmapped);
  assert (ViewerField (TRUE, &Report, Buffer, 0, 1, &Value) == FieldNoSnapshot);
  Report.State = ReadVerified;
  Report.Size = sizeof Buffer;
  assert (ViewerField (TRUE, &Report, Buffer, 1, 2, &Value) == FieldInvalid && Value == 0);
  assert (ViewerField (TRUE, &Report, Buffer, 0, 2, &Value) == FieldValid && Value == 0x55AA);

}

#define BIOS "\x00\x12\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
#define VERSION "8NET37WW (1.21)"
#define END "\x7f\x04\x00\x00\x00\x00"
#define BOOT_TABLE(Version) BIOS Version "\x00\x00" END

STATIC BOOLEAN
ProfileMatches (CONST UINT8 *Table, UINTN Size, UINTN Count)
{
  return ViewerProfile (Table, Size, Count) == ProfileMatched;
}

STATIC VOID
TestProfile (VOID)
{
  STATIC CONST UINT8 Known[] = BOOT_TABLE(VERSION);
  STATIC CONST UINT8 Padded[] = BOOT_TABLE("8NET37WW (1.21 )");
  STATIC CONST CHAR8 *CONST Rejected[] = {
    "8NET37WW (1.20)", "8NET37WW (1.22)", "8NET37WW (1.11)", "8NET37WW (1.30)",
    "8NET37WW (1.22 )", "8NET37W (1.21)", "8NET37WW (1.211)", "X8NET37WW (1.21)",
    "8NET37WW (1.21)X", "8NET37WW (1.2", "", " 8NET37WW (1.21)", "8NET37WW (1.21) ",
    "8NET37WW  (1.21)", "8NET37WW (1.21  )", "8NET37WW [1.21]", "8NET37WW (1.21]",
    "8NET37WW ( 1.21)", "8NET37WW 1.21", "8NET37WW (1.21\t)"
  };
  STATIC CONST UINT8 Strings[] = BIOS "LENOVO\x00" VERSION "\x00" "07/16/2013\x00\x00" END;
  STATIC CONST UINT8 Double[] = BIOS VERSION "\x00\x00" BOOT_TABLE(VERSION);
  STATIC CONST UINT8 AfterEnd[] = BOOT_TABLE(VERSION) BOOT_TABLE(VERSION);
  STATIC CONST UINT8 EndWithStrings[] = BIOS VERSION "\x00\x00" "\x7f\x04\x00\x00" "x\x00\x00";
  STATIC CONST UINT8 LongEnd[] = BIOS VERSION "\x00\x00" "\x7f\x05\x00\x00\x00\x00\x00";
  UINT8 Table[128];
  UINTN Index, Length, Offset = sizeof BIOS - 1, KnownSize = sizeof Known - 1;

  STATIC CONST UINT8 Wrong[] = BOOT_TABLE("8NET37WW (1.22)");
  assert (ViewerProfile (Wrong, sizeof Wrong - 1, 2) == ProfileWrongVersion);
  assert (ViewerProfile (Double, sizeof Double - 1, 3) == ProfileBadTable);
  assert (ProfileMatches (Known, KnownSize, 2));
  assert (ProfileMatches (Padded, sizeof Padded - 1, 2));
  for (Index = 0; Index < sizeof Rejected / sizeof Rejected[0]; Index++) {
    Length = strlen (Rejected[Index]);
    memcpy (Table, BIOS, Offset);
    memcpy (Table + Offset, Rejected[Index], Length);
    memcpy (Table + Offset + Length, "\x00\x00" END, sizeof END + 1);
    assert (!ProfileMatches (Table, Offset + Length + sizeof END + 1, 2));
  }
  for (Index = 0; Index < KnownSize; Index++) {
    assert (!ProfileMatches (Known, Index, 2));
  }
  assert (!ProfileMatches (NULL, 0, 0));
  assert (!ProfileMatches (Known, KnownSize, 1));
  assert (!ProfileMatches (Known, KnownSize, 3));
  assert (!ProfileMatches (Known, sizeof Known, 2));
  assert (!ProfileMatches (Double, sizeof Double - 1, 3));
  assert (!ProfileMatches (AfterEnd, sizeof AfterEnd - 1, 4));
  assert (!ProfileMatches (EndWithStrings, sizeof EndWithStrings - 1, 2));
  assert (!ProfileMatches (LongEnd, sizeof LongEnd - 1, 2));
  assert (!ProfileMatches ((CONST UINT8 *)END, sizeof END - 1, 1));

  memcpy (Table, Strings, sizeof Strings - 1);
  assert (!ProfileMatches (Table, sizeof Strings - 1, 2));
  Table[4] = 1;
  Table[5] = 2;
  Table[8] = 3;
  assert (ProfileMatches (Table, sizeof Strings - 1, 2));
  Table[4] = 4;
  assert (!ProfileMatches (Table, sizeof Strings - 1, 2));
  Table[4] = 1;
  Table[8] = 4;
  assert (!ProfileMatches (Table, sizeof Strings - 1, 2));
  Table[8] = 3;
  Table[5] = 0;
  assert (!ProfileMatches (Table, sizeof Strings - 1, 2));
  Table[5] = 4;
  assert (!ProfileMatches (Table, sizeof Strings - 1, 2));
  Table[5] = 255;
  assert (!ProfileMatches (Table, sizeof Strings - 1, 2));
  memcpy (Table, Known, KnownSize);
  Table[1] = 6;
  assert (!ProfileMatches (Table, KnownSize, 2));
}

int
main (void)
{
  UINT8 Bytes[] = {0x12, 0x34, 0x56, 0x78};
  UINT32 Value;

  TestProfile ();
  assert (ViewerValue (Bytes, 4, 1, 1, 0, 8, &Value) && Value == 0x34);
  assert (ViewerValue (Bytes, 4, 1, 2, 0, 16, &Value) && Value == 0x5634);
  assert (ViewerValue (Bytes, 4, 0, 4, 0, 32, &Value) && Value == 0x78563412);
  assert (ViewerValue (Bytes, 4, 1, 2, 4, 8, &Value) && Value == 0x63);
  assert (!ViewerValue (Bytes, 4, 1, 3, 0, 24, &Value));
  assert (!ViewerValue (Bytes, 4, 1, 4, 0, 32, &Value));
  assert (!ViewerValue (NULL, 4, 0, 1, 0, 8, &Value));
  assert (!ViewerValue (Bytes, 4, MAX_UINTN, 1, 0, 8, &Value));
  assert (!ViewerValue (Bytes, 4, 0, 1, 7, 2, &Value));
  TestRead ();
  return 0;
}
