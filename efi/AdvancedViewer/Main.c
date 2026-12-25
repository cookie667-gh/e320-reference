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
  CONST CHAR16 *Kind;
  UINT16 FirstOption;
  UINT16 OptionCount;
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

STATIC BOOLEAN
Confirmed (CONST EFI_SYSTEM_TABLE *System)
{
  MEMORY_SNAPSHOT Map = MemorySnapshot ();
  CONST UINT8 *Entry = NULL, *Table;
  UINTN Index, Matches = 0, Size;
  BOOLEAN Result = FALSE;
  for (Index = 0; System->ConfigurationTable != NULL && System->NumberOfTableEntries <= 1024 &&
                  Index < System->NumberOfTableEntries; Index++) {
    CONST EFI_CONFIGURATION_TABLE *Config = &System->ConfigurationTable[Index];
    if (CompareGuid (&Config->VendorGuid, &gEfiSmbiosTableGuid)) {
      Entry = Config->VendorTable;
      Matches++;
    }
  }
  if (Matches == 1 && Readable (&Map, Entry, 31) && Entry[5] == 31 &&
      Entry[0] == '_' && Entry[1] == 'S' && Entry[2] == 'M' && Entry[3] == '_' &&
      Entry[16] == '_' && Entry[17] == 'D' && Entry[18] == 'M' && Entry[19] == 'I' && Entry[20] == '_' &&
      Checksum (Entry, 31) && Checksum (Entry + 16, 15)) {
    Size = (UINTN)Entry[22] | ((UINTN)Entry[23] << 8);
    Table = (CONST UINT8 *)(UINTN)((UINT32)Entry[24] | ((UINT32)Entry[25] << 8) |
                                  ((UINT32)Entry[26] << 16) | ((UINT32)Entry[27] << 24));
    Result = Readable (&Map, Table, Size) &&
             ViewerProfile (Table, Size, (UINTN)Entry[28] | ((UINTN)Entry[29] << 8));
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
  UINTN Setup;
  UINTN System;
} SNAPSHOT;

STATIC BOOLEAN
ItemValue (CONST ITEM *Item, SNAPSHOT Snapshot, UINT32 *Value)
{
  CONST UINT8 *Data = Item->Bank == 1 ? mSetup : Item->Bank == 2 ? mSystem : NULL;
  UINTN Size = Item->Bank == 1 ? Snapshot.Setup : Snapshot.System;
  return ViewerValue (Data, Size, Item->Offset, Item->Width, 0, Item->Width * 8, Value);
}

STATIC VOID
Details (PAGE *Page, CONST ITEM *Item, SNAPSHOT Snapshot)
{
  UINT32 Value = 0;
  CHAR16 Text[96];
  BOOLEAN Available = ItemValue (Item, Snapshot, &Value);

  Line (Page, Item->Title);
  if (Available) {
    UnicodeSPrint (Text, sizeof Text, L"Current raw value: %u (0x%x)", Value, Value);
    Line (Page, Text);
  } else {
    Line (Page, Item->Bank ? L"Current value unavailable." : L"Current value not applicable or unsupported.");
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
      if (Choices[Index].Guards[0] != 0) {
        Line (Page, Choices[Index].Guards);
      }
    }
  }

  Line (Page, L"-- Diagnostics --");
  Line (Page, Item->Detail);
}

STATIC VOID
FormLabel (CHAR16 *Buffer, UINTN Size, CONST FORM *Form, CHAR16 Marker)
{
  if (Form->Parent != 0) {
    UnicodeSPrint (Buffer, Size, L"%c 0x%04x <0x%04x %s", Marker, Form->Id, Form->Parent, Form->Title);
  } else {
    UnicodeSPrint (Buffer, Size, L"%c 0x%04x %s", Marker, Form->Id, Form->Title);
  }
}

STATIC VOID
EntryRow (PAGE *Page, VIEWER_COLOR *Color, CONST ITEM *Item, SNAPSHOT Snapshot, BOOLEAN Selected)
{
  CHAR16 Text[192], ValueText[32];
  CHAR16 Mark = Selected ? L'>' : L' ';
  VIEWER_TONE Tone = ViewerNormal;
  UINT32 Value = 0;

  if (Item->Target != 0) {
    UnicodeSPrint (Text, sizeof Text, L"%c [Menu 0x%04x] %s", Mark, Item->Target, Item->Title);
  } else if (Item->Bank || Item->OptionCount) {
    if (ItemValue (Item, Snapshot, &Value)) {
      UnicodeSPrint (ValueText, sizeof ValueText, L"%u", Value);
      Tone = ViewerAvailable;
    } else {
      UnicodeSPrint (ValueText, sizeof ValueText, L"unavailable");
      Tone = ViewerUnavailable;
    }
    UnicodeSPrint (Text, sizeof Text, L"%c [Q] %s | %s", Mark, ValueText, Item->Title);
  } else {
    UnicodeSPrint (Text, sizeof Text, L"%c [%s] %s", Mark, Item->Kind, Item->Title);
  }
  ViewerColorSet (Color, Selected ? ViewerSelection : Tone);
  RenderLines (Page, Text, TRUE);
}

EFI_STATUS EFIAPI
UefiMain (EFI_HANDLE Image, EFI_SYSTEM_TABLE *System)
{
  EFI_INPUT_KEY Key;
  EFI_STATUS Status;
  UINTN Columns = 80, Rows = 25, Scroll = 0, Step = 1, DetailTotal = 0, EventIndex;
  VIEWER_NAV Nav = {0};
  VIEWER_COLOR Color;
  SNAPSHOT Snapshot = {0, 0};
  BOOLEAN Profile;

  (VOID)Image;
  if (System->ConIn == NULL || System->ConOut == NULL || System->BootServices == NULL ||
      System->ConIn->WaitForKey == NULL || System->ConOut->Mode == NULL) {
    return EFI_UNSUPPORTED;
  }
  Status = System->ConOut->QueryMode (System->ConOut, System->ConOut->Mode->Mode, &Columns, &Rows);
  if (EFI_ERROR (Status) || Columns < 40 || Rows < 12) {
    return EFI_UNSUPPORTED;
  }
  Profile = Confirmed (System);
  if (Profile && System->RuntimeServices != NULL) {
    Snapshot.Setup = ViewerRead (System->RuntimeServices->GetVariable, L"Setup", &mSetupGuid,
                                 mSetup, sizeof mSetup, VIEWER_SETUP_MINIMUM);
    Snapshot.System = ViewerRead (System->RuntimeServices->GetVariable, L"System", &mSystemGuid,
                                  mSystem, sizeof mSystem, VIEWER_SYSTEM_MINIMUM);
  }
  Color = ViewerColorInit (System->ConOut);

  for (;;) {
    PAGE Page = {System->ConOut, MIN (VIEWER_LINE_WIDTH, Columns - 1), 0, MIN (25U, Rows) - 1, 0};
    VIEWER_FRAME *Frame = Nav.Depth != 0 ? &Nav.Frames[Nav.Depth - 1] : NULL;
    CONST FORM *Form = Frame != NULL ? &Forms[Frame->Form] : NULL;
    CONST ITEM *Item = Form != NULL && Form->Count != 0 ? &Items[Form->Start + Frame->Item] : NULL;
    CHAR16 Heading[192];
    BOOLEAN List = Nav.Screen == ViewerOverview || Nav.Screen == ViewerEntries;
    UINTN Count = Form != NULL ? Form->Count : ARRAY_SIZE (Forms);
    UINTN *Selected = Frame != NULL ? &Frame->Item : &Nav.Overview;

    ViewerColorSet (&Color, ViewerNormal);
    System->ConOut->ClearScreen (System->ConOut);
    Line (&Page, L"E320 Advanced Viewer v0.4 | read-only");
    if (!Profile) {
      ViewerColorSet (&Color, ViewerUnavailable);
      Line (&Page, L"Firmware unconfirmed | catalog only");
      ViewerColorSet (&Color, ViewerNormal);
    }
    if (Form != NULL) {
      FormLabel (Heading, sizeof Heading, Form, L' ');
      RenderLines (&Page, Heading, TRUE);
    }
    if (List) {
      UINTN Start;
      Line (&Page, L"Arrows / PgUp / PgDn: browse");
      Line (&Page, Form == NULL ? L"Enter: form | Esc: exit" : L"Enter: detail | C: guards | Esc: back");
      Step = Page.Visible - 1;
      Start = (*Selected / Step) * Step;
      for (UINTN Index = Start; Index < MIN (Start + Step, Count); Index++) {
        if (Form == NULL) {
          ViewerColorSet (&Color, Index == *Selected ? ViewerSelection : ViewerNormal);
          FormLabel (Heading, sizeof Heading, &Forms[Index], Index == *Selected ? L'>' : L' ');
          RenderLines (&Page, Heading, TRUE);
        } else {
          EntryRow (&Page, &Color, &Items[Form->Start + Index], Snapshot, Index == *Selected);
        }
      }
      ViewerColorSet (&Color, ViewerNormal);
      if (Count == 0) {
        Line (&Page, L"No visible entries.");
      } else {
        UnicodeSPrint (Heading, sizeof Heading, L"%u/%u", (UINT32)(*Selected + 1), (UINT32)Count);
        Line (&Page, Heading);
      }
    } else {
      PAGE Detail;
      if (Nav.Screen == ViewerDetail) {
        UnicodeSPrint (Heading, sizeof Heading, L"%s %u/%u", Item->Kind, (UINT32)(Frame->Item + 1), Form->Count);
        Line (&Page, Heading);
        Line (&Page, Item->Target != 0 ? L"Enter: open submenu | Esc: back" : L"PgUp / PgDn: page | Esc: back");
      } else {
        Line (&Page, L"PgUp / PgDn: page | Esc: back");
      }
      Step = Page.Visible - 1;
      Detail = (PAGE){Page.Output, Page.Width, Scroll, Step, 0};
      if (Nav.Screen == ViewerConditions) {
        Line (&Detail, L"-- Form conditions --");
        Line (&Detail, Form->Guards);
      } else {
        Details (&Detail, Item, Snapshot);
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
      Scroll = 0;
    } else if (Nav.Screen == ViewerEntries && (Key.UnicodeChar == L'c' || Key.UnicodeChar == L'C')) {
      Nav.Screen = ViewerConditions;
      Scroll = 0;
    } else if (Key.UnicodeChar == CHAR_CARRIAGE_RETURN) {
      if (Nav.Screen == ViewerOverview) {
        ViewerOpenForm (&Nav, Forms, ARRAY_SIZE (Forms), Forms[Nav.Overview].Id);
      } else if (Nav.Screen == ViewerEntries && Item != NULL) {
        Nav.Screen = ViewerDetail;
      } else if (Nav.Screen == ViewerDetail && Item->Target != 0) {
        ViewerOpenForm (&Nav, Forms, ARRAY_SIZE (Forms), Item->Target);
      }
      Scroll = 0;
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
