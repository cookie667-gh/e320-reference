#ifndef E320_VIEWER_VIEW_H
#define E320_VIEWER_VIEW_H

#include <Uefi.h>

typedef struct {
  UINT32 Value;
  CONST CHAR16 *Label;
  CONST CHAR16 *Guards;
  BOOLEAN Shadowed;
} OPTION;

typedef struct {
  CONST CHAR16 *Title;
  UINT16 Id;
  UINT16 Parent;
  UINT16 Start;
  UINT16 Count;
  CONST CHAR16 *Guards;
} FORM;

typedef enum {
  ViewerOverview,
  ViewerEntries,
  ViewerDetail,
  ViewerConditions,
  ViewerDiagnostics
} VIEWER_SCREEN;

typedef struct {
  UINTN Form;
  UINTN Item;
} VIEWER_FRAME;

#define VIEWER_MAX_DEPTH 35

typedef struct {
  VIEWER_SCREEN Screen;
  VIEWER_SCREEN Resume;
  UINTN Overview;
  UINTN Depth;
  VIEWER_FRAME Frames[VIEWER_MAX_DEPTH];
} VIEWER_NAV;

typedef struct {
  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *Output;
  UINTN Original;
  UINTN Current;
  BOOLEAN Enabled;
  BOOLEAN Dirty;
} VIEWER_COLOR;

typedef enum {
  ViewerNormal,
  ViewerSelection,
  ViewerAvailable,
  ViewerUnavailable
} VIEWER_TONE;

#define VIEWER_OPTION_NONE      MAX_UINTN
#define VIEWER_OPTION_AMBIGUOUS (MAX_UINTN - 1)
#define VIEWER_LINE_WIDTH      80

UINTN ViewerOptionMatch (CONST OPTION *Options, UINTN Count, BOOLEAN Available, UINT32 Value);
UINTN ViewerPageOffset (UINTN Offset, UINTN Step, UINTN Total, BOOLEAN Next);
CONST CHAR16 *ViewerWrap (CONST CHAR16 *Text, UINTN Width, CHAR16 *Buffer, BOOLEAN SingleRow);

UINTN ViewerMoveSelection (UINTN Index, UINTN Count, UINTN Step, BOOLEAN Forward);
BOOLEAN ViewerOpenForm (VIEWER_NAV *Nav, CONST FORM *Forms, UINTN Count, UINT16 Id);
BOOLEAN ViewerEnter (VIEWER_NAV *Nav, CONST FORM *Forms, UINTN Count, UINT16 ItemTarget);
BOOLEAN ViewerBack (VIEWER_NAV *Nav);
VIEWER_COLOR ViewerColorInit (EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *Output);
VOID ViewerColorSet (VIEWER_COLOR *Color, VIEWER_TONE Tone);
VOID ViewerColorRestore (VIEWER_COLOR *Color);

#endif
