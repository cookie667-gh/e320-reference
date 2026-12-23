#include "../HiiLanguages.h"

#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Protocol/HiiString.h>

#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
  Simple, Retry, Unterminated, BadCode, SecondaryCodes, InvalidLanguage, InvalidRequired,
  Oversize, InconsistentSuccess, RetryLimit, Missing, ErrorThenGood, UnknownOwner, MissingType,
  SecondaryMismatch, SecondaryUnterminated, AmbiguousPrimary, SecondaryRetry, TooManyCodes,
  NonExecutable, CapacityViolation, SecondaryMissing, EmptySecondary, RetryShrank, DataAfterNul,
  SeveralHandles, MissingAll, UnconfirmedQuery, BadInterface, NullInterface, LocateError,
  EmptyInventory, NullHandle
} TEST_CASE;

STATIC TEST_CASE mCase;
STATIC UINTN mLocates, mLanguages, mSecondary, mWrites;
STATIC EFI_HII_STRING_PROTOCOL mProtocol;
STATIC EFI_HANDLE mOwner = (EFI_HANDLE)(UINTN)1;
STATIC EFI_HII_HANDLE mFirst = (EFI_HII_HANDLE)(UINTN)2;
STATIC EFI_HII_HANDLE mSecond = (EFI_HII_HANDLE)(UINTN)3;
EFI_GUID gEfiHiiStringProtocolGuid = EFI_HII_STRING_PROTOCOL_GUID;

VOID *EFIAPI
SetMem (VOID *Buffer, UINTN Length, UINT8 Value)
{
  return memset (Buffer, Value, Length);
}

INTN EFIAPI
CompareMem (CONST VOID *First, CONST VOID *Second, UINTN Length)
{
  return memcmp (First, Second, Length);
}

UINT64 EFIAPI
LShiftU64 (UINT64 Operand, UINTN Count)
{
  return Operand << Count;
}

VOID EFIAPI
Out (JSON_OUTPUT *Output, CONST CHAR8 *Format, ...)
{
  CHAR8 Pattern[256];
  UINTN Source = 0, Target = 0;
  va_list Args;
  (VOID)Output;
  while (Format[Source] != 0) {
    if (Format[Source] == '%') {
      Pattern[Target++] = '%';
      Source++;
      switch (Format[Source]) {
        case 'a':
          Pattern[Target++] = 's';
          break;
        case 'u':
          Pattern[Target++] = 'z';
          Pattern[Target++] = 'u';
          break;
        default:
          abort ();
      }
      Source++;
    } else {
      Pattern[Target++] = Format[Source++];
    }
    assert (Target < sizeof Pattern);
  }
  Pattern[Target] = 0;
  va_start (Args, Format);
  vprintf (Pattern, Args);
  va_end (Args);
  mWrites++;
}

VOID
JsonStatus (JSON_OUTPUT *Output, EFI_STATUS Status)
{
  (VOID)Output;
  printf ("{\"code\":\"0x%016llx\"}", (unsigned long long)Status);
}

VOID
JsonAscii (JSON_OUTPUT *Output, CONST CHAR8 *Text, UINTN Length)
{
  UINTN Index;
  (VOID)Output;
  for (Index = 0; Index < Length; Index++) {
    assert ((Text[Index] >= 'a' && Text[Index] <= 'z') || (Text[Index] >= 'A' && Text[Index] <= 'Z') ||
            (Text[Index] >= '0' && Text[Index] <= '9') || Text[Index] == '-');
  }
  printf ("\"%.*s\"", (int)Length, Text);
}

STATIC EFI_STATUS EFIAPI
RejectGet (CONST EFI_HII_STRING_PROTOCOL *This, CONST CHAR8 *Language, EFI_HII_HANDLE Handle,
           EFI_STRING_ID Id, EFI_STRING Output, UINTN *Size, EFI_FONT_INFO **Font)
{
  abort ();
}

STATIC EFI_STATUS EFIAPI
RejectNew (CONST EFI_HII_STRING_PROTOCOL *This, EFI_HII_HANDLE Handle, EFI_STRING_ID *Id,
           CONST CHAR8 *Language, CONST CHAR16 *Name, CONST EFI_STRING String, CONST EFI_FONT_INFO *Font)
{
  abort ();
}

STATIC EFI_STATUS EFIAPI
RejectSet (CONST EFI_HII_STRING_PROTOCOL *This, EFI_HII_HANDLE Handle, EFI_STRING_ID Id,
           CONST CHAR8 *Language, CONST EFI_STRING String, CONST EFI_FONT_INFO *Font)
{
  abort ();
}

STATIC EFI_STATUS
Respond (CHAR8 *Buffer, UINTN *Size, CONST CHAR8 *Text, BOOLEAN KeepCapacity)
{
  UINTN Needed = strlen (Text) + 1;
  if (*Size < Needed) {
    // Includes a partial response. The inspected Lenovo GetLanguages can do this.
    memcpy (Buffer, Text, *Size);
    *Size = Needed;
    return EFI_BUFFER_TOO_SMALL;
  }
  memcpy (Buffer, Text, Needed);
  if (!KeepCapacity) {
    *Size = Needed;
  }
  return EFI_SUCCESS;
}

#define LONG_TAG "en-x-abcdefgh-abcdefgh-abcdefgh-abcdefgh-abcdefgh-abcdefgh-abc"
#define LONG_LIST LONG_TAG ";es;ja"
#define LONG_SECONDARY LONG_TAG ";ja"
#define LONG_PRIMARY_LIST "en-US;" LONG_SECONDARY

STATIC EFI_STATUS EFIAPI
FixtureLanguages (CONST EFI_HII_STRING_PROTOCOL *This, EFI_HII_HANDLE Handle, CHAR8 *Buffer, UINTN *Size)
{
  assert (This == &mProtocol && Buffer != NULL && Size != NULL && *Size <= 1024);
  assert (Handle == ((mCase == ErrorThenGood || mCase == SeveralHandles) && mLanguages == 1 ? mSecond : mFirst));
  mLanguages++;
  if (Handle == mSecond) {
    return Respond (Buffer, Size, "ja-JP", FALSE);
  }
  switch (mCase) {
    case Retry:
      assert (*Size == (mLanguages == 1 ? 64 : sizeof LONG_LIST));
      return Respond (Buffer, Size, LONG_LIST, FALSE);
    case SecondaryRetry:
      assert (*Size == (mLanguages == 1 ? 64 : sizeof LONG_PRIMARY_LIST));
      return Respond (Buffer, Size, LONG_PRIMARY_LIST, FALSE);
    case RetryShrank:
      if (mLanguages == 1) {
        *Size = 72;
        return EFI_BUFFER_TOO_SMALL;
      }
      return Respond (Buffer, Size, "en-US", TRUE);
    case DataAfterNul:
      Respond (Buffer, Size, "en-US", TRUE);
      Buffer[6] = 'a';
      return EFI_SUCCESS;
    case Unterminated:
      memset (Buffer, 'a', *Size);
      return EFI_SUCCESS;
    case BadCode:
      return Respond (Buffer, Size, "en-US;fr_12", FALSE);
    case SecondaryCodes:
    case InvalidLanguage:
    case SecondaryMismatch:
    case SecondaryUnterminated:
    case EmptySecondary:
      return Respond (Buffer, Size, "en-US;fr-FR;ja-JP", FALSE);
    case AmbiguousPrimary:
      return Respond (Buffer, Size, "en;en-US", TRUE);
    case InvalidRequired:
      return EFI_BUFFER_TOO_SMALL;
    case Oversize:
      *Size = 1025;
      return EFI_BUFFER_TOO_SMALL;
    case InconsistentSuccess:
      Respond (Buffer, Size, "en-US", FALSE);
      *Size += 1;
      return EFI_SUCCESS;
    case RetryLimit:
      *Size += 1;
      return EFI_BUFFER_TOO_SMALL;
    case CapacityViolation:
      Buffer[*Size] = 'a';
      return EFI_DEVICE_ERROR;
    case TooManyCodes:
      return Respond (Buffer, Size,
                      "en;en;en;en;en;en;en;en;en;en;en;en;en;en;en;en;en;"
                      "en;en;en;en;en;en;en;en;en;en;en;en;en;en;en;en", FALSE);
    case ErrorThenGood:
      return EFI_DEVICE_ERROR;
    default:
      return Respond (Buffer, Size, "en-US", TRUE);
  }
}

STATIC EFI_STATUS EFIAPI
FixtureSecondary (CONST EFI_HII_STRING_PROTOCOL *This, EFI_HII_HANDLE Handle, CONST CHAR8 *Primary,
                  CHAR8 *Buffer, UINTN *Size)
{
  assert (This == &mProtocol && Primary != NULL && Buffer != NULL && Size != NULL && *Size <= 1024);
  assert (Handle == (mCase == ErrorThenGood || (mCase == SeveralHandles && mSecondary == 1) ? mSecond : mFirst));
  mSecondary++;
  switch (mCase) {
    case SecondaryCodes:
      if (mSecondary == 1) {
        assert (strcmp (Primary, "en-US") == 0);
        return Respond (Buffer, Size, "fr-FR", TRUE);
      }
      assert (strcmp (Primary, "ja-JP") == 0);
      return EFI_INVALID_LANGUAGE;
    case EmptySecondary:
      if (mSecondary == 1) {
        assert (strcmp (Primary, "en-US") == 0);
        return Respond (Buffer, Size, "", FALSE);
      }
      assert (strcmp (Primary, "fr-FR") == 0);
      return Respond (Buffer, Size, "ja-JP", TRUE);
    case SecondaryRetry:
      assert (strcmp (Primary, "en-US") == 0 && *Size == (mSecondary == 1 ? 64 : sizeof LONG_SECONDARY));
      return Respond (Buffer, Size, LONG_SECONDARY, FALSE);
    case SecondaryMismatch:
      assert (strcmp (Primary, "en-US") == 0);
      return Respond (Buffer, Size, "ko-KR", FALSE);
    case SecondaryUnterminated:
      assert (strcmp (Primary, "en-US") == 0);
      memset (Buffer, 'a', *Size);
      return EFI_SUCCESS;
    case AmbiguousPrimary:
      assert (strcmp (Primary, "en") == 0);
      return Respond (Buffer, Size, "", FALSE);
    default:
      assert (strcmp (Primary, Handle == mSecond ? "ja-JP" : mCase == Retry ? LONG_TAG : "en-US") == 0);
      return EFI_INVALID_LANGUAGE;
  }
}

STATIC EFI_STATUS EFIAPI
RejectHandleProtocol (EFI_HANDLE Handle, EFI_GUID *Guid, VOID **Interface)
{
  abort ();
}

STATIC EFI_STATUS EFIAPI
FixtureLocateProtocol (EFI_GUID *Guid, VOID *Registration, VOID **Interface)
{
  assert (Guid == &gEfiHiiStringProtocolGuid && Registration == NULL && Interface != NULL && *Interface == NULL);
  mLocates++;
  assert (mLocates == 1);
  switch (mCase) {
    case Missing:
      return EFI_NOT_FOUND;
    case LocateError:
      return EFI_DEVICE_ERROR;
    case NullInterface:
      return EFI_SUCCESS;
    case BadInterface:
      *Interface = (VOID *)(UINTN)(MAX_UINTN - 3);
      return EFI_SUCCESS;
    default:
      *Interface = &mProtocol;
      return EFI_SUCCESS;
  }
}

STATIC EFI_BOOT_SERVICES mBootServices = {
  .HandleProtocol = RejectHandleProtocol,
  .LocateProtocol = FixtureLocateProtocol,
};
EFI_BOOT_SERVICES *gBS = &mBootServices;

int
main (void)
{
  STATIC CONST struct {
    TEST_CASE Case;
    CONST CHAR8 *Name;
    UINTN Languages, Secondary;
  } Cases[] = {
    {Simple, "simple", 1, 1}, {Retry, "retry", 2, 1},
    {Unterminated, "unterminated", 1, 0}, {BadCode, "bad-code", 1, 0},
    {SecondaryCodes, "secondary", 1, 2}, {InvalidLanguage, "invalid-language", 1, 1},
    {InvalidRequired, "invalid-required", 1, 0}, {Oversize, "oversize", 1, 0},
    {InconsistentSuccess, "inconsistent-success", 1, 0}, {RetryLimit, "retry-limit", 2, 0},
    {Missing, "missing", 0, 0}, {ErrorThenGood, "error-then-good", 2, 1},
    {UnknownOwner, "unknown-owner", 1, 1}, {MissingType, "missing-type", 0, 0},
    {SecondaryMismatch, "secondary-mismatch", 1, 1}, {SecondaryUnterminated, "secondary-unterminated", 1, 1},
    {AmbiguousPrimary, "ambiguous-primary", 1, 1}, {SecondaryRetry, "secondary-retry", 2, 2},
    {TooManyCodes, "too-many", 2, 0}, {NonExecutable, "non-executable", 0, 0},
    {CapacityViolation, "capacity-violation", 1, 0}, {SecondaryMissing, "secondary-missing", 1, 0},
    {EmptySecondary, "secondary-empty", 1, 2},
    {RetryShrank, "retry-shrank", 2, 0}, {DataAfterNul, "data-after-nul", 1, 0},
    {SeveralHandles, "several-handles", 2, 2}, {MissingAll, "missing-all", 0, 0},
    {UnconfirmedQuery, "unconfirmed-query", 0, 0}, {BadInterface, "bad-interface", 0, 0},
    {NullInterface, "null-interface", 0, 0}, {LocateError, "locate-error", 0, 0},
    {EmptyInventory, "empty-inventory", 0, 0}, {NullHandle, "null-handle", 0, 0}
  };
  EFI_MEMORY_DESCRIPTOR Descriptors[] = {
    {.Type = EfiBootServicesData, .PhysicalStart = (UINTN)&mProtocol, .NumberOfPages = 1},
    {.Type = EfiBootServicesCode, .PhysicalStart = (UINTN)FixtureLanguages, .NumberOfPages = 1},
    {.Type = EfiBootServicesCode, .PhysicalStart = (UINTN)FixtureSecondary, .NumberOfPages = 1}
  };
  CONST MEMORY_SNAPSHOT Map = {Descriptors, sizeof Descriptors, sizeof Descriptors[0]};
  UINTN Index;
  for (Index = 0; Index < ARRAY_SIZE (Cases); Index++) {
    HII_ENTRY Entries[] = {{mFirst, 4, TRUE, EFI_SUCCESS, mOwner}, {mSecond, 4, TRUE, EFI_SUCCESS, mOwner}};
    JSON_OUTPUT Output = {.Status = EFI_SUCCESS};
    UINTN Count = 1;
    mCase = Cases[Index].Case;
    mProtocol = (EFI_HII_STRING_PROTOCOL){RejectNew, RejectGet, RejectSet, FixtureLanguages, FixtureSecondary};
    mLocates = mLanguages = mSecondary = mWrites = 0;
    Descriptors[1].Attribute = mCase == NonExecutable ? EFI_MEMORY_XP : 0;
    if (mCase == UnknownOwner) {
      Entries[0].DriverStatus = EFI_DEVICE_ERROR;
      Entries[0].DriverHandle = NULL;
    } else if (mCase == MissingType) {
      Entries[0].Types = 0;
    } else if (mCase == SecondaryMissing) {
      mProtocol.GetSecondaryLanguages = NULL;
    } else if (mCase == MissingAll) {
      Entries[0].InAll = FALSE;
    } else if (mCase == NullHandle) {
      Entries[0].Handle = NULL;
    } else if (mCase == EmptyInventory) {
      Count = 0;
    } else if (mCase == SeveralHandles || mCase == ErrorThenGood || mCase == Missing) {
      Count = 2;
    }
    Output.StringService = LocateHiiString (gBS->LocateProtocol);
    printf ("{\"case\":\"%s\"", Cases[Index].Name);
    WriteHiiLanguages (&Output, Entries, Count, mCase == UnconfirmedQuery ? 0 : 4, &Map);
    puts ("}");
    assert (mLocates == 1 && mLanguages == Cases[Index].Languages &&
            mSecondary == Cases[Index].Secondary && mWrites > 0);
  }
  return 0;
}
