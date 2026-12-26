#include "View.h"
#include <assert.h>

STATIC VOID
ExpectRow (CONST CHAR16 *Actual, CONST CHAR16 *Expected)
{
  while (*Expected != 0) {
    assert (*Actual++ == *Expected++);
  }
  assert (*Actual == 0);
}

STATIC UINTN mAttribute, mColorCalls;
STATIC BOOLEAN mReject;

STATIC EFI_STATUS EFIAPI
SetAttributeFixture (EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *Output, UINTN Attribute)
{
  mColorCalls++;
  if (mReject && Attribute != EFI_LIGHTGRAY) {
    return EFI_UNSUPPORTED;
  }
  mAttribute = Attribute;
  Output->Mode->Attribute = (INT32)Attribute;
  return EFI_SUCCESS;
}

STATIC VOID
TestColor (VOID)
{
  EFI_SIMPLE_TEXT_OUTPUT_MODE Mode = {0};
  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL Output = {0};
  Mode.Attribute = EFI_LIGHTGRAY;
  Output.Mode = &Mode;
  VIEWER_COLOR Color = ViewerColorInit (&Output);
  assert (!Color.Enabled);
  ViewerColorSet (&Color, ViewerSelection);
  assert (mColorCalls == 0);

  Output.SetAttribute = SetAttributeFixture;
  Color = ViewerColorInit (&Output);
  ViewerColorSet (&Color, ViewerSelection);
  assert (mAttribute == EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE));
  ViewerColorSet (&Color, ViewerAvailable);
  assert (mAttribute == EFI_LIGHTCYAN);
  ViewerColorSet (&Color, ViewerUnavailable);
  assert (mAttribute == EFI_YELLOW);
  ViewerColorRestore (&Color);
  assert (mAttribute == EFI_LIGHTGRAY && !Color.Dirty);

  ViewerColorSet (&Color, ViewerSelection);
  mReject = TRUE;
  ViewerColorSet (&Color, ViewerAvailable);
  assert (!Color.Enabled && !Color.Dirty && mAttribute == EFI_LIGHTGRAY);
  UINTN Calls = mColorCalls;
  ViewerColorSet (&Color, ViewerSelection);
  assert (mColorCalls == Calls);
}

STATIC VOID
TestNavigation (VOID)
{
  STATIC CONST FORM Forms[] = {
    {L"HDD Configuration", 0x0F, 1, 0, 49, L""},
    {L"HDD Configuration", 0x37, 0x0F, 49, 9, L""}
  };
  VIEWER_NAV Nav = {0};
  assert (!ViewerOpenForm (&Nav, Forms, 2, 0x55));
  assert (ViewerEnter (&Nav, Forms, 2, 0) && Nav.Screen == ViewerEntries);
  assert (Nav.Frames[0].Form == 0 && Nav.Depth == 1);
  Nav.Frames[0].Item = ViewerMoveSelection (2, 49, 10, TRUE);
  assert (Nav.Frames[0].Item == 12);
  assert (ViewerEnter (&Nav, Forms, 2, 0x37) && Nav.Screen == ViewerEntries);
  assert (Nav.Frames[1].Form == 1 && Nav.Depth == 2);
  assert (!ViewerOpenForm (&Nav, Forms, 2, 0x0F));
  assert (ViewerBack (&Nav) && Nav.Screen == ViewerEntries && Nav.Depth == 1);
  assert (Nav.Frames[0].Item == 12);
  assert (ViewerEnter (&Nav, Forms, 2, 0) && Nav.Screen == ViewerDetail);
  Nav.Resume = Nav.Screen;
  Nav.Screen = ViewerDiagnostics;
  assert (ViewerBack (&Nav) && Nav.Screen == ViewerDetail);
  assert (ViewerBack (&Nav) && Nav.Screen == ViewerEntries);
  assert (ViewerBack (&Nav) && Nav.Screen == ViewerOverview && Nav.Depth == 0);
  assert (!ViewerBack (&Nav));
  assert (ViewerMoveSelection (0, 0, 10, TRUE) == 0);
  assert (ViewerMoveSelection (7, 9, 10, TRUE) == 8);
  assert (ViewerMoveSelection (2, 9, 10, FALSE) == 0);
  assert (ViewerMoveSelection (0, 9, 1, FALSE) == 0);
}

int
main (void)
{
  STATIC CONST OPTION Choices[] = {
    {10, L"Ten", L"", FALSE}, {0, L"Disabled", L"", FALSE}, {5, L"Five", L"", FALSE},
    {10, L"Duplicate", L"SUPPRESS_IF", FALSE}, {17, L"Shares hidden value", L"", TRUE}
  };
  CHAR16 Buffer[VIEWER_LINE_WIDTH + 3];
  CONST CHAR16 *Rest;

  assert (ViewerOptionMatch (Choices, 4, FALSE, 0) == VIEWER_OPTION_NONE);
  assert (ViewerOptionMatch (Choices, 4, TRUE, 0) == 1);
  assert (ViewerOptionMatch (Choices, 4, TRUE, 5) == 2);
  assert (ViewerOptionMatch (Choices, 4, TRUE, 10) == VIEWER_OPTION_AMBIGUOUS);
  assert (ViewerOptionMatch (Choices, 4, TRUE, 11) == VIEWER_OPTION_NONE);
  assert (ViewerOptionMatch (NULL, 0, TRUE, 0) == VIEWER_OPTION_NONE);
  assert (ViewerOptionMatch (Choices, 3, TRUE, 10) == 0);
  assert (ViewerOptionMatch (Choices, 5, TRUE, 17) == VIEWER_OPTION_AMBIGUOUS);
  TestNavigation ();
  TestColor ();

  assert (ViewerPageOffset (0, 5, 12, TRUE) == 5);
  assert (ViewerPageOffset (5, 5, 12, TRUE) == 10);
  assert (ViewerPageOffset (10, 5, 12, TRUE) == 10);
  assert (ViewerPageOffset (10, 5, 12, FALSE) == 5);
  assert (ViewerPageOffset (5, 5, 12, FALSE) == 0);
  assert (ViewerPageOffset (0, 5, 12, FALSE) == 0);
  assert (ViewerPageOffset (5, 5, 10, TRUE) == 5);
  assert (ViewerPageOffset (0, 1, 0, TRUE) == 0);
  assert (ViewerPageOffset (0, 0, 7, TRUE) == 0);
  assert (ViewerPageOffset (MAX_UINTN - 1, 2, MAX_UINTN, TRUE) == MAX_UINTN - 1);

  Rest = ViewerWrap (L"[*] 3 | 日本語\n    condition", 12, Buffer, FALSE);
  ExpectRow (Buffer, L"[*] 3 | 日本\r\n");
  Rest = ViewerWrap (Rest, 12, Buffer, FALSE);
  ExpectRow (Buffer, L"語\r\n");
  Rest = ViewerWrap (Rest, 12, Buffer, FALSE);
  ExpectRow (Buffer, L"    conditio\r\n");
  Rest = ViewerWrap (Rest, 12, Buffer, FALSE);
  ExpectRow (Buffer, L"n\r\n");
  assert (*Rest == 0);

  Rest = ViewerWrap (L"abcdefgh", 5, Buffer, TRUE);
  ExpectRow (Buffer, L"abcd.\r\n");
  assert (*Rest == 0);
  Rest = ViewerWrap (L"\nxyz", 10, Buffer, FALSE);
  ExpectRow (Buffer, L"\r\n");
  ExpectRow (Rest, L"xyz");
  Rest = ViewerWrap (L"", 5, Buffer, FALSE);
  ExpectRow (Buffer, L"\r\n");
  assert (*Rest == 0);
  return 0;
}
