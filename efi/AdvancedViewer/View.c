#include "View.h"

UINTN
ViewerOptionMatch (CONST OPTION *Options, UINTN Count, BOOLEAN Available, UINT32 Value)
{
  UINTN Match = VIEWER_OPTION_NONE;
  if (!Available) {
    return Match;
  }
  for (UINTN Index = 0; Index < Count; Index++) {
    if (Options[Index].Value == Value) {
      if (Match != VIEWER_OPTION_NONE) {
        return VIEWER_OPTION_AMBIGUOUS;
      }
      Match = Index;
    }
  }
  return Match;
}

UINTN
ViewerPageOffset (UINTN Offset, UINTN Step, UINTN Total, BOOLEAN Next)
{
  if (Step == 0 || Total == 0) {
    return 0;
  }
  UINTN Last = ((Total - 1) / Step) * Step;
  Offset = MIN (Offset, Last);
  return Next ? Offset + MIN (Step, Last - Offset) : Offset - MIN (Step, Offset);
}

CONST CHAR16 *
ViewerWrap (CONST CHAR16 *Text, UINTN Width, CHAR16 *Buffer, BOOLEAN SingleRow)
{
  UINTN Used = 0;
  UINTN Length = 0;
  Width = MIN (VIEWER_LINE_WIDTH, MAX (2, Width));
  while (*Text != 0 && *Text != L'\n') {
    CHAR16 Ch = *Text;
    // Reserve room for consoles that render non-ASCII characters double-width.
    UINTN Cells = Ch >= 128 ? 2 : 1;
    if (Cells > Width - Used) {
      break;
    }
    Buffer[Length++] = Ch < 32 || Ch == 127 ? L' ' : Ch;
    Used += Cells;
    Text++;
  }
  if (SingleRow && *Text != 0) {
    // Replace the last character so the ellipsis always fits on this row.
    if (Length != 0) {
      Length--;
    }
    Buffer[Length++] = L'.';
    while (*Text != 0) {
      Text++;
    }
  } else if (*Text == L'\n') {
    Text++;
  }
  Buffer[Length++] = L'\r';
  Buffer[Length++] = L'\n';
  Buffer[Length] = 0;
  return Text;
}
