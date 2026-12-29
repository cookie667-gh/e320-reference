#include "../Inspector.h"
#include "Values.h"
#include "View.h"

#include <Guid/SmBios.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>

typedef struct {
  CONST CHAR16 *Title;
  CONST CHAR16 *Detail;
  UINT16 Bank;
  UINT16 Offset;
  UINT8 Width;
  UINT16 Target;
  UINT16 FirstOption;
  UINT16 OptionCount;
  CONST CHAR16 *Help;
  CONST CHAR16 *Text;
} ITEM;

#include <Catalog.inc>

STATIC EFI_GUID mSetupGuid = {0x4dfbbaab, 0x1392, 0x4fde, {0xab, 0xb8, 0xc4, 0x1c, 0xc5, 0xad, 0x7d, 0x5d}};
STATIC EFI_GUID mSystemGuid = {0xe947fcf9, 0xdd01, 0x4965, {0xb8, 0x08, 0x32, 0xa7, 0xb6, 0x81, 0x56, 0x57}};
STATIC UINT8 mSetup[VIEWER_VARIABLE_LIMIT], mSystem[VIEWER_VARIABLE_LIMIT];

STATIC BOOLEAN
Checksum (CONST UINT8 *Data, UINTN Length)
{
  UINT8 Sum = 0;
  while (Length-- != 0) {
    Sum += *Data++;
  }
  return Sum == 0;
}

STATIC VIEWER_PROFILE
ConfirmProfile (CONST EFI_SYSTEM_TABLE *System)
{
  MEMORY_SNAPSHOT Map = MemorySnapshot ();
  CONST UINT8 *Entry = NULL, *Table;
  UINTN Index, Matches = 0, Size;
  VIEWER_PROFILE Result;
  for (Index = 0; System->ConfigurationTable != NULL && System->NumberOfTableEntries <= 1024 &&
                  Index < System->NumberOfTableEntries; Index++) {
    CONST EFI_CONFIGURATION_TABLE *Config = &System->ConfigurationTable[Index];
    if (CompareGuid (&Config->VendorGuid, &gEfiSmbiosTableGuid)) {
      Entry = Config->VendorTable;
      Matches++;
    }
  }
  if (System->ConfigurationTable == NULL || System->NumberOfTableEntries > 1024 || Map.Buffer == NULL) {
    Result = ProfileUnavailable;
  } else if (Matches == 0) {
    Result = ProfileMissing;
  } else if (Matches != 1) {
    Result = ProfileDuplicate;
  } else if (!Readable (&Map, Entry, 31)) {
    Result = ProfileUnreadable;
  } else if (Entry[5] != 31 || Entry[0] != '_' || Entry[1] != 'S' || Entry[2] != 'M' || Entry[3] != '_' ||
             Entry[16] != '_' || Entry[17] != 'D' || Entry[18] != 'M' || Entry[19] != 'I' || Entry[20] != '_' ||
             !Checksum (Entry, 31) || !Checksum (Entry + 16, 15)) {
    Result = ProfileBadEntry;
  } else {
    Size = (UINTN)Entry[22] | ((UINTN)Entry[23] << 8);
    Table = (CONST UINT8 *)(UINTN)((UINT32)Entry[24] | ((UINT32)Entry[25] << 8) |
                                  ((UINT32)Entry[26] << 16) | ((UINT32)Entry[27] << 24));
    Result = Readable (&Map, Table, Size) ?
             ViewerProfile (Table, Size, (UINTN)Entry[28] | ((UINTN)Entry[29] << 8)) : ProfileUnreadable;
  }
  if (Map.Buffer != NULL) {
    FreePool (Map.Buffer);
  }
  return Result;
}

typedef struct {
  EFI_SIMPLE_TEXT_OUTPUT_PROTOCOL *Output;
  UINTN Width;
  UINTN Skip;
  UINTN Visible;
  UINTN Total;
} PAGE;

STATIC VOID
RenderLines (PAGE *Page, CONST CHAR16 *Text, BOOLEAN SingleRow)
{
  CHAR16 Buffer[VIEWER_LINE_WIDTH + 3];
  do {
    Text = ViewerWrap (Text, Page->Width, Buffer, SingleRow);
    if (Page->Total >= Page->Skip && Page->Visible != 0) {
      Page->Output->OutputString (Page->Output, Buffer);
      Page->Visible--;
    }
    Page->Total++;
  } while (*Text != 0);
}

STATIC VOID
Line (PAGE *Page, CONST CHAR16 *Text)
{
  RenderLines (Page, Text, FALSE);
}

typedef struct {
  VIEWER_READ_REPORT Setup;
  VIEWER_READ_REPORT System;
} SNAPSHOT;

STATIC VIEWER_FIELD
ItemValue (CONST ITEM *Item, CONST SNAPSHOT *Snapshot, UINT32 *Value)
{
  return ViewerField (Item->Bank == 1 || Item->Bank == 2,
                      Item->Bank == 1 ? &Snapshot->Setup : &Snapshot->System,
                      Item->Bank == 1 ? mSetup : mSystem, Item->Offset, Item->Width, Value);
}

STATIC VOID
Details (PAGE *Page, CONST ITEM *Item, CONST SNAPSHOT *Snapshot)
{
  UINT32 Value = 0;
  CHAR16 Text[96];
  BOOLEAN Available = ItemValue (Item, Snapshot, &Value) == FieldValid;

  Line (Page, Item->Title);
  if (Available) {
    UnicodeSPrint (Text, sizeof Text, L"Current raw value: %u (0x%x)", Value, Value);
    Line (Page, Text);
  } else {
    if (Item->Bank || Item->OptionCount) {
      Line (Page, L"Current value unavailable.");
    }
  }

  if (Item->OptionCount != 0) {
    CONST OPTION *Choices = &Options[Item->FirstOption];
    UINTN Match = ViewerOptionMatch (Choices, Item->OptionCount, Available, Value);

    UnicodeSPrint (Text, sizeof Text, L"-- Options (%u) --", Item->OptionCount);
    Line (Page, Text);
    Line (Page, L"[*] = stored-value match");
    if (Available && Match == VIEWER_OPTION_AMBIGUOUS) {
      Line (Page, L"Stored value matches multiple options.");
    } else if (Available && Match == VIEWER_OPTION_NONE) {
      Line (Page, L"Stored value has no matching visible option.");
    }
    for (UINTN Index = 0; Index < Item->OptionCount; Index++) {
      CHAR16 Row[OPTION_LINE_CAPACITY];
      CONST CHAR16 *Prefix = Index == Match ? L"[*] " : L"    ";
      UnicodeSPrint (Row, sizeof Row, L"%s%s", Prefix, Choices[Index].Label);
      Line (Page, Row);
    }
  }

  if (Item->Help[0] != 0) {
    Line (Page, Item->Help);
  }
  if (Item->Text[0] != 0) {
    Line (Page, Item->Text);
  }
}

STATIC VOID
ListLabel (CHAR16 *LineText, UINTN Size, CONST FORM *Form, CONST ITEM *Item,
           CONST SNAPSHOT *Snapshot, BOOLEAN Selected, VIEWER_TONE *Tone)
{
  CHAR16 Mark = Selected ? L'>' : L' ';
  UINT32 Value = 0;
  *Tone = ViewerNormal;
  if (Item == NULL) {
    UnicodeSPrint (LineText, Size, L"%c %s", Mark, Form->Title);
  } else if (Item->Target != 0) {
    UnicodeSPrint (LineText, Size, L"%c %s >", Mark, Item->Title);
  } else if (Item->Bank || Item->OptionCount) {
    if (ItemValue (Item, Snapshot, &Value) == FieldValid) {
      UnicodeSPrint (LineText, Size, L"%c %s: %u", Mark, Item->Title, Value);
      *Tone = ViewerAvailable;
    } else {
      UnicodeSPrint (LineText, Size, L"%c %s: unavailable", Mark, Item->Title);
      *Tone = ViewerUnavailable;
    }
  } else {
    UnicodeSPrint (LineText, Size, L"%c %s", Mark, Item->Title);
  }
}

STATIC UINTN
BrowseRows (PAGE *Page, VIEWER_COLOR *Color, CONST FORM *Form, CONST SNAPSHOT *Snapshot,
            UINTN Selected, UINTN Count)
{
  UINTN Budget = Page->Visible - 1;
  UINTN Start = 0, Step = 0, Used = 0;
  CHAR16 Text[192];
  VIEWER_TONE Tone;
  PAGE Measure = {NULL, Page->Width, 0, 0, 0};

  for (UINTN Index = 0; Index < Count; Index++) {
    ListLabel (Text, sizeof Text, Form == NULL ? &Forms[Index] : Form,
               Form == NULL ? NULL : &Items[Form->Start + Index], Snapshot, Index == Selected, &Tone);
    Measure.Total = 0;
    Line (&Measure, Text);
    if (Used + Measure.Total > Budget && Index != Start) {
      if (Index > Selected) {
        break;
      }
      Used = 0;
      Start = Index;
    }
    Used += Measure.Total;
  }
  Page->Visible = Budget;
  for (UINTN Index = Start; Index < Count && Page->Visible != 0; Index++) {
    ListLabel (Text, sizeof Text, Form == NULL ? &Forms[Index] : Form,
               Form == NULL ? NULL : &Items[Form->Start + Index], Snapshot, Index == Selected, &Tone);
    Measure.Total = 0;
    Line (&Measure, Text);
    if (Index != Start && Measure.Total > Page->Visible) {
      break;
    }
    ViewerColorSet (Color, Index == Selected ? ViewerSelection : Tone);
    Line (Page, Text);
    Step++;
  }
  ViewerColorSet (Color, ViewerNormal);
  Page->Visible = 1;
  if (Count == 0) {
    Line (Page, L"No visible entries.");
  } else {
    UnicodeSPrint (Text, sizeof Text, L"%u/%u", (UINT32)(Selected + 1), (UINT32)Count);
    Line (Page, Text);
  }
  return MAX (1, Step);
}

STATIC VOID
VariableDiagnostics (PAGE *Page, CONST CHAR16 *Name, CONST VIEWER_READ_REPORT *Report,
                     UINTN Declared, UINTN Minimum)
{
  STATIC CONST CHAR16 *CONST States[] = {
    L"skipped: firmware profile failed", L"runtime service unavailable", L"variable not found",
    L"read failed", L"invalid size", L"size did not stabilize", L"inconsistent reads", L"verified"
  };
  STATIC CONST CHAR16 *CONST Phases[] = {L"Probe", L"Read", L"Verify"};
  CHAR16 Text[144];
  UnicodeSPrint (Text, sizeof Text, L"%s: %s (%u verified bytes)", Name, States[Report->State], (UINT32)Report->Size);
  Line (Page, Text);
  UnicodeSPrint (Text, sizeof Text, L"IFR %u bytes | accepted %u-%u", (UINT32)Declared, (UINT32)Minimum,
                 VIEWER_VARIABLE_LIMIT);
  Line (Page, Text);
  for (UINTN Index = 0; Index < Report->Steps; Index++) {
    CONST VIEWER_READ_STEP *Step = &Report->Trace[Index];
    UnicodeSPrint (Text, sizeof Text, L"%s EFI=0x%016Lx size %Lu->%Lu", Phases[Step->Phase],
                   (UINT64)Step->Status, (UINT64)Step->Offered, (UINT64)Step->Size);
    Line (Page, Text);
    if ((Step->Status == EFI_SUCCESS || Step->Status == EFI_BUFFER_TOO_SMALL) &&
        Step->Attributes != VIEWER_NO_ATTRIBUTES) {
      UnicodeSPrint (Text, sizeof Text, L"  Attributes 0x%08x", Step->Attributes);
      Line (Page, Text);
    }
  }
}

STATIC VOID
Diagnostics (PAGE *Page, VIEWER_PROFILE Profile, CONST SNAPSHOT *Snapshot,
             CONST FORM *Form, CONST ITEM *Item)
{
  STATIC CONST CHAR16 *CONST Profiles[] = {
    L"configuration table or memory map unavailable", L"SMBIOS 2.x absent", L"multiple SMBIOS 2.x entries",
    L"SMBIOS memory unreadable", L"invalid SMBIOS entry point", L"malformed SMBIOS structure table",
    L"BIOS version mismatch", L"8NET37WW v1.21 matched"
  };
  STATIC CONST CHAR16 *CONST Fields[] = {
    L"no validated variable mapping", L"snapshot unavailable", L"invalid field access",
    L"valid byte-aligned little-endian field"
  };
  CHAR16 Text[144];
  UINT32 Ignored;
  UnicodeSPrint (Text, sizeof Text, L"Profile: %s", Profiles[Profile]);
  Line (Page, Text);
  VariableDiagnostics (Page, L"Setup", &Snapshot->Setup, 775, VIEWER_SETUP_MINIMUM);
  VariableDiagnostics (Page, L"System", &Snapshot->System, 21, VIEWER_SYSTEM_MINIMUM);
  if (Form != NULL) {
    UnicodeSPrint (Text, sizeof Text, L"IFR Form 0x%04x | parent 0x%04x", Form->Id, Form->Parent);
    Line (Page, Text);
  }
  if (Item != NULL) {
    Line (Page, Item->Title);
    UnicodeSPrint (Text, sizeof Text, L"Field: %s", Fields[ItemValue (Item, Snapshot, &Ignored)]);
    Line (Page, Text);
    Line (Page, Item->Detail);
    for (UINTN Index = 0; Index < Item->OptionCount; Index++) {
      CONST OPTION *Option = &Options[Item->FirstOption + Index];
      if (Option->Guards[0] != 0) {
        Line (Page, Option->Label);
        Line (Page, Option->Guards);
      }
    }
  }
}

EFI_STATUS EFIAPI
UefiMain (EFI_HANDLE Image, EFI_SYSTEM_TABLE *System)
{
  EFI_INPUT_KEY Key;
  EFI_STATUS Status;
  UINTN Columns = 80, Rows = 25, Scroll = 0, SavedScroll = 0, Step = 1, DetailTotal = 0, EventIndex;
  VIEWER_NAV Nav = {0};
  VIEWER_COLOR Color;
  SNAPSHOT Snapshot = {0};
  VIEWER_PROFILE Profile;

  (VOID)Image;
  if (System->ConIn == NULL || System->ConOut == NULL || System->BootServices == NULL ||
      System->ConIn->WaitForKey == NULL || System->ConOut->Mode == NULL) {
    return EFI_UNSUPPORTED;
  }
  Status = System->ConOut->QueryMode (System->ConOut, System->ConOut->Mode->Mode, &Columns, &Rows);
  if (EFI_ERROR (Status) || Columns < 40 || Rows < 12) {
    return EFI_UNSUPPORTED;
  }
  Profile = ConfirmProfile (System);
  if (Profile == ProfileMatched) {
    EFI_GET_VARIABLE Get = System->RuntimeServices != NULL ? System->RuntimeServices->GetVariable : NULL;
    ViewerRead (Get, L"Setup", &mSetupGuid, mSetup, sizeof mSetup, VIEWER_SETUP_MINIMUM, &Snapshot.Setup);
    ViewerRead (Get, L"System", &mSystemGuid, mSystem, sizeof mSystem, VIEWER_SYSTEM_MINIMUM, &Snapshot.System);
  }
  Color = ViewerColorInit (System->ConOut);

  for (;;) {
    PAGE Page = {System->ConOut, MIN (VIEWER_LINE_WIDTH, Columns - 1), 0, MIN (25U, Rows) - 1, 0};
    VIEWER_FRAME *Frame = Nav.Depth != 0 ? &Nav.Frames[Nav.Depth - 1] : NULL;
    CONST FORM *Form = Frame != NULL ? &Forms[Frame->Form] : NULL;
    CONST ITEM *Item = Form != NULL && Form->Count != 0 ? &Items[Form->Start + Frame->Item] : NULL;
    CHAR16 Heading[64];
    BOOLEAN Diagnostic = Nav.Screen == ViewerDiagnostics;
    BOOLEAN List = Nav.Screen == ViewerOverview || Nav.Screen == ViewerEntries;
    UINTN Count = Form != NULL ? Form->Count : ARRAY_SIZE (Forms);
    UINTN *Selected = Frame != NULL ? &Frame->Item : &Nav.Overview;

    ViewerColorSet (&Color, ViewerNormal);
    System->ConOut->ClearScreen (System->ConOut);
    Line (&Page, L"E320 Advanced Viewer v0.5 | read-only");
    if (Diagnostic) {
      Line (&Page, L"Diagnostics | Esc: back");
    } else if (Profile != ProfileMatched) {
      ViewerColorSet (&Color, ViewerUnavailable);
      Line (&Page, L"Firmware unconfirmed | catalog only");
      ViewerColorSet (&Color, ViewerNormal);
    }
    if (!Diagnostic && Form != NULL) {
      Line (&Page, Form->Title);
    }
    if (List) {
      Line (&Page, L"Arrows / PgUp / PgDn: browse");
      Line (&Page, Form == NULL ? L"Enter: open | D: diagnostics | Esc: exit" :
                                  L"Enter: open | D: diagnostics | Esc: back");
      Step = BrowseRows (&Page, &Color, Form, &Snapshot, *Selected, Count);
    } else {
      PAGE Detail;
      Line (&Page, L"PgUp / PgDn: page | Esc: back");
      if (!Diagnostic) {
        Line (&Page, L"D: diagnostics");
      }
      Step = MAX (1, Page.Visible - 1);
      Detail = (PAGE){Page.Output, Page.Width, Scroll, Step, 0};
      if (Diagnostic) {
        Diagnostics (&Detail, Profile, &Snapshot, Form, Item);
      } else if (Nav.Screen == ViewerConditions) {
        Line (&Detail, L"-- Form conditions --");
        Line (&Detail, Form->Guards);
      } else {
        Details (&Detail, Item, &Snapshot);
      }
      DetailTotal = Detail.Total;
      UnicodeSPrint (Heading, sizeof Heading, L"Page %u/%u", (UINT32)(Scroll / Step + 1),
                     (UINT32)((DetailTotal - 1) / Step + 1));
      Page.Visible = 1;
      Line (&Page, Heading);
    }
    do {
      Status = System->BootServices->WaitForEvent (1, &System->ConIn->WaitForKey, &EventIndex);
      if (EFI_ERROR (Status)) {
        break;
      }
      Status = System->ConIn->ReadKeyStroke (System->ConIn, &Key);
    } while (Status == EFI_NOT_READY);
    if (EFI_ERROR (Status)) {
      break;
    }
    if (Key.ScanCode == SCAN_ESC) {
      if (!ViewerBack (&Nav)) {
        Status = EFI_SUCCESS;
        break;
      }
      Scroll = Diagnostic ? SavedScroll : 0;
    } else if (!Diagnostic && (Key.UnicodeChar == L'd' || Key.UnicodeChar == L'D')) {
      Nav.Resume = Nav.Screen;
      Nav.Screen = ViewerDiagnostics;
      SavedScroll = Scroll;
      Scroll = 0;
    } else if (Nav.Screen == ViewerEntries && (Key.UnicodeChar == L'c' || Key.UnicodeChar == L'C')) {
      Nav.Screen = ViewerConditions;
      Scroll = 0;
    } else if (Key.UnicodeChar == CHAR_CARRIAGE_RETURN) {
      if (ViewerEnter (&Nav, Forms, ARRAY_SIZE (Forms), Item != NULL ? Item->Target : 0)) {
        Scroll = 0;
      }
    } else if (Key.ScanCode == SCAN_PAGE_UP || Key.ScanCode == SCAN_PAGE_DOWN) {
      BOOLEAN Forward = Key.ScanCode == SCAN_PAGE_DOWN;
      if (List) {
        *Selected = ViewerMoveSelection (*Selected, Count, Step, Forward);
      } else {
        Scroll = ViewerPageOffset (Scroll, Step, DetailTotal, Forward);
      }
    } else if (List && (Key.ScanCode == SCAN_UP || Key.ScanCode == SCAN_DOWN)) {
      *Selected = ViewerMoveSelection (*Selected, Count, 1, Key.ScanCode == SCAN_DOWN);
    }
  }
  ViewerColorRestore (&Color);
  return Status;
}
