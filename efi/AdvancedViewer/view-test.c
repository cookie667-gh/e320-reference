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

int
main (void)
{
  STATIC CONST OPTION Choices[] = {
    {10, L"Ten", L""}, {0, L"Disabled", L""}, {5, L"Five", L""}, {10, L"Duplicate", L"SUPPRESS_IF"}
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
