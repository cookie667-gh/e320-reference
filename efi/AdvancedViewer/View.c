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
      if (Match != VIEWER_OPTION_NONE || Options[Index].Shadowed) {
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

UINTN
ViewerMoveSelection (UINTN Index, UINTN Count, UINTN Step, BOOLEAN Forward)
{
  if (Count == 0) {
    return 0;
  }
  Index = MIN (Index, Count - 1);
  return Forward ? Index + MIN (Step, Count - 1 - Index) : Index - MIN (Step, Index);
}

BOOLEAN
ViewerOpenForm (VIEWER_NAV *Nav, CONST FORM *Forms, UINTN Count, UINT16 Id)
{
  if (Id == 0 || Nav->Depth == VIEWER_MAX_DEPTH) {
    return FALSE;
  }
  for (UINTN Form = 0; Form < Count; Form++) {
    if (Forms[Form].Id != Id) {
      continue;
    }
    for (UINTN Level = 0; Level < Nav->Depth; Level++) {
      if (Nav->Frames[Level].Form == Form) {
        return FALSE;
      }
    }
    Nav->Frames[Nav->Depth++] = (VIEWER_FRAME){Form, 0};
    Nav->Screen = ViewerEntries;
    return TRUE;
  }
  return FALSE;
}

BOOLEAN
ViewerEnter (VIEWER_NAV *Nav, CONST FORM *Forms, UINTN Count, UINT16 ItemTarget)
{
  if (Nav->Screen == ViewerOverview && Nav->Overview < Count) {
    return ViewerOpenForm (Nav, Forms, Count, Forms[Nav->Overview].Id);
  }
  if (Nav->Screen == ViewerEntries && Nav->Depth != 0 &&
      Nav->Frames[Nav->Depth - 1].Item < Forms[Nav->Frames[Nav->Depth - 1].Form].Count) {
    if (ItemTarget != 0) {
      return ViewerOpenForm (Nav, Forms, Count, ItemTarget);
    }
    Nav->Screen = ViewerDetail;
    return TRUE;
  }
  return FALSE;
}

BOOLEAN
ViewerBack (VIEWER_NAV *Nav)
{
  if (Nav->Screen == ViewerOverview) {
    return FALSE;
  }
  if (Nav->Screen == ViewerEntries) {
    Nav->Screen = --Nav->Depth == 0 ? ViewerOverview : ViewerEntries;
  } else if (Nav->Screen == ViewerDiagnostics) {
    Nav->Screen = Nav->Resume;
  } else {
    Nav->Screen = ViewerEntries;
  }
  return TRUE;
}

VIEWER_COLOR
ViewerColorInit (EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *Output)
{
  VIEWER_COLOR Color = {Output, 0, 0, FALSE, FALSE};
  if (Output->SetAttribute != NULL && Output->Mode != NULL &&
      Output->Mode->Attribute >= 0 && Output->Mode->Attribute <= 0x7F) {
    Color.Original = Color.Current = (UINTN)Output->Mode->Attribute;
    Color.Enabled = TRUE;
  }
  return Color;
}

VOID
ViewerColorRestore (VIEWER_COLOR *Color)
{
  if (Color->Dirty && !EFI_ERROR (Color->Output->SetAttribute (Color->Output, Color->Original))) {
    Color->Dirty = FALSE;
    Color->Current = Color->Original;
  }
}

VOID
ViewerColorSet (VIEWER_COLOR *Color, VIEWER_TONE Tone)
{
  UINTN Attribute = Color->Original;
  if (!Color->Enabled) {
    return;
  }
  switch (Tone) {
    case ViewerSelection:
      Attribute = EFI_TEXT_ATTR (EFI_WHITE, EFI_BLUE);
      if (Attribute == Color->Original) {
        Attribute = EFI_TEXT_ATTR (EFI_BLACK, EFI_LIGHTGRAY);
      }
      break;
    case ViewerAvailable:
      Attribute = EFI_TEXT_ATTR (EFI_LIGHTCYAN, (Color->Original >> 4) & 7);
      if ((Attribute & 7) == ((Color->Original >> 4) & 7)) {
        Attribute = Color->Original;
      }
      break;
    case ViewerUnavailable:
      Attribute = EFI_TEXT_ATTR (EFI_YELLOW, (Color->Original >> 4) & 7);
      if ((Attribute & 7) == ((Color->Original >> 4) & 7)) {
        Attribute = Color->Original;
      }
      break;
    case ViewerNormal:
      break;
  }
  if (Attribute == Color->Current) {
    return;
  }
  Color->Dirty = TRUE;
  if (EFI_ERROR (Color->Output->SetAttribute (Color->Output, Attribute))) {
    Color->Enabled = FALSE;
    ViewerColorRestore (Color);
  } else {
    Color->Current = Attribute;
    Color->Dirty = Attribute != Color->Original;
  }
}
