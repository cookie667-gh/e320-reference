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

int
main (void)
{
  UINT8 Bytes[] = {0x12, 0x34, 0x56, 0x78};
  UINT8 Buffer[775];
  UINT32 Value;
  STATIC CONST UINT8 Known[] = "\x00\x06\x00\x00\x00\x01" "8NET37WW (1.21)\x00\x00" "\x7f\x04\x00\x00\x00\x00";
  STATIC CONST UINT8 Space[] = "\x00\x06\x00\x00\x00\x01" "8NET37WW (1.21 )\x00\x00" "\x7f\x04\x00\x00\x00\x00";
  STATIC CONST UINT8 Other[] = "\x00\x06\x00\x00\x00\x01" "8NET37WW (1.20)\x00\x00" "\x7f\x04\x00\x00\x00\x00";
  assert (ViewerProfile (Known, sizeof Known) && ViewerProfile (Space, sizeof Space));
  assert (!ViewerProfile (Other, sizeof Other) && !ViewerProfile (Known, sizeof Known - 5));
  assert (!ViewerProfile (NULL, 0));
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
