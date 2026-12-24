#ifndef E320_VIEWER_VIEW_H
#define E320_VIEWER_VIEW_H

#include <Uefi.h>

typedef struct {
  UINT32 Value;
  CONST CHAR16 *Label;
  CONST CHAR16 *Guards;
} OPTION;

#define VIEWER_OPTION_NONE      MAX_UINTN
#define VIEWER_OPTION_AMBIGUOUS (MAX_UINTN - 1)
#define VIEWER_LINE_WIDTH      80

UINTN ViewerOptionMatch (CONST OPTION *Options, UINTN Count, BOOLEAN Available, UINT32 Value);
UINTN ViewerPageOffset (UINTN Offset, UINTN Step, UINTN Total, BOOLEAN Next);
CONST CHAR16 *ViewerWrap (CONST CHAR16 *Text, UINTN Width, CHAR16 *Buffer, BOOLEAN SingleRow);

#endif
