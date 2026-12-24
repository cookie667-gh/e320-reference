#include "Values.h"
#include <assert.h>
#include <string.h>

STATIC UINTN mCalls;
STATIC UINT8 mScenario;
STATIC EFI_GUID mGuid = {0x4dfbbaab, 0x1392, 0x4fde, {0xab, 0xb8, 0xc4, 0x1c, 0xc5, 0xad, 0x7d, 0x5d}};

STATIC EFI_STATUS EFIAPI
Fixture (CHAR16 *Name, EFI_GUID *Guid, UINT32 *Attrs, UINTN *Size, VOID *Data)
{
  assert (Name[0] == L'S' && Name[4] == L'p' && Name[5] == 0 && Guid == &mGuid);
  assert (*Size == 775);
  mCalls++;
  *Attrs = mScenario == 6 && mCalls == 2 ? 3 : 7;
  memset (Data, 0x5a, *Size);
  if (mScenario == 1) return EFI_NOT_FOUND;
  if (mScenario == 2 || (mScenario == 4 && mCalls == 2)) *Size -= 1;
  if (mScenario == 3) {
    *Size += 1;
    return EFI_BUFFER_TOO_SMALL;
  }
  if (mScenario == 5 && mCalls == 2) ((UINT8 *)Data)[0]++;
  return EFI_SUCCESS;
}

#define BIOS "\x00\x12\x00\x00\x00\x01\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00\x00"
#define VERSION "8NET37WW (1.21)"
#define END "\x7f\x04\x00\x00\x00\x00"
#define BOOT_TABLE(Version) BIOS Version "\x00\x00" END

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

  assert (ViewerProfile (Known, KnownSize, 2));
  assert (ViewerProfile (Padded, sizeof Padded - 1, 2));
  for (Index = 0; Index < sizeof Rejected / sizeof Rejected[0]; Index++) {
    Length = strlen (Rejected[Index]);
    memcpy (Table, BIOS, Offset);
    memcpy (Table + Offset, Rejected[Index], Length);
    memcpy (Table + Offset + Length, "\x00\x00" END, sizeof END + 1);
    assert (!ViewerProfile (Table, Offset + Length + sizeof END + 1, 2));
  }
  for (Index = 0; Index < KnownSize; Index++) {
    assert (!ViewerProfile (Known, Index, 2));
  }
  assert (!ViewerProfile (NULL, 0, 0));
  assert (!ViewerProfile (Known, KnownSize, 1));
  assert (!ViewerProfile (Known, KnownSize, 3));
  assert (!ViewerProfile (Known, sizeof Known, 2));
  assert (!ViewerProfile (Double, sizeof Double - 1, 3));
  assert (!ViewerProfile (AfterEnd, sizeof AfterEnd - 1, 4));
  assert (!ViewerProfile (EndWithStrings, sizeof EndWithStrings - 1, 2));
  assert (!ViewerProfile (LongEnd, sizeof LongEnd - 1, 2));
  assert (!ViewerProfile ((CONST UINT8 *)END, sizeof END - 1, 1));

  memcpy (Table, Strings, sizeof Strings - 1);
  assert (!ViewerProfile (Table, sizeof Strings - 1, 2));
  Table[4] = 1;
  Table[5] = 2;
  Table[8] = 3;
  assert (ViewerProfile (Table, sizeof Strings - 1, 2));
  Table[4] = 4;
  assert (!ViewerProfile (Table, sizeof Strings - 1, 2));
  Table[4] = 1;
  Table[8] = 4;
  assert (!ViewerProfile (Table, sizeof Strings - 1, 2));
  Table[8] = 3;
  Table[5] = 0;
  assert (!ViewerProfile (Table, sizeof Strings - 1, 2));
  Table[5] = 4;
  assert (!ViewerProfile (Table, sizeof Strings - 1, 2));
  Table[5] = 255;
  assert (!ViewerProfile (Table, sizeof Strings - 1, 2));
  memcpy (Table, Known, KnownSize);
  Table[1] = 6;
  assert (!ViewerProfile (Table, KnownSize, 2));
}

int
main (void)
{
  UINT8 Bytes[] = {0x12, 0x34, 0x56, 0x78};
  UINT8 Buffer[775];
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
  for (mScenario = 0; mScenario < 7; mScenario++) {
    mCalls = 0;
    assert (ViewerRead (Fixture, L"Setup", &mGuid, Buffer, sizeof Buffer) == (mScenario == 0));
    assert (mCalls == (mScenario >= 1 && mScenario <= 3 ? 1 : 2));
  }
  return 0;
}
