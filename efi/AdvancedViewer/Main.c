#include "../Inspector.h"
#include "Values.h"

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
} ITEM;

typedef struct {
  CONST CHAR16 *Title;
  UINT16 Id;
  UINT16 Start;
  UINT16 Count;
  CONST CHAR16 *Guards;
} FORM;

#include <Catalog.inc>

STATIC EFI_GUID mSetupGuid = {0x4dfbbaab, 0x1392, 0x4fde, {0xab, 0xb8, 0xc4, 0x1c, 0xc5, 0xad, 0x7d, 0x5d}};
STATIC EFI_GUID mSystemGuid = {0xe947fcf9, 0xdd01, 0x4965, {0xb8, 0x08, 0x32, 0xa7, 0xb6, 0x81, 0x56, 0x57}};
STATIC UINT8 mSetup[775], mSystem[21];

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
Line (PAGE *Page, CONST CHAR16 *Text)
{
  CHAR16 Buffer[83];
  UINTN Length;
  do {
    Length = 0;
    while (*Text != 0 && *Text != L'\n' && Length < Page->Width) {
      CHAR16 Ch = *Text++;
      Buffer[Length++] = Ch < 32 || Ch == 127 ? L' ' : Ch;
    }
    if (*Text == L'\n') {
      Text++;
    }
    if (Page->Total >= Page->Skip && Page->Visible != 0) {
      Buffer[Length++] = L'\r';
      Buffer[Length++] = L'\n';
      Buffer[Length] = 0;
      Page->Output->OutputString (Page->Output, Buffer);
      Page->Visible--;
    }
    Page->Total++;
  } while (*Text != 0);
}

STATIC VOID
Details (PAGE *Page, CONST ITEM *Item, BOOLEAN Setup, BOOLEAN System)
{
  UINT32 Value;
  CHAR16 Text[96];
  CONST UINT8 *Data = Item->Bank == 1 && Setup ? mSetup : Item->Bank == 2 && System ? mSystem : NULL;
  UINTN Size = Item->Bank == 1 ? sizeof mSetup : sizeof mSystem;
  Line (Page, Item->Title);
  if (ViewerValue (Data, Size, Item->Offset, Item->Width, 0, Item->Width * 8, &Value)) {
    UnicodeSPrint (Text, sizeof Text, L"Current raw value: %u (0x%x)", Value, Value);
    Line (Page, Text);
  } else {
    Line (Page, Item->Bank ? L"Current value unavailable." : L"Current value not applicable or unsupported.");
  }
  Line (Page, Item->Detail);
}

EFI_STATUS EFIAPI
UefiMain (EFI_HANDLE Image, EFI_SYSTEM_TABLE *System)
{
  EFI_INPUT_KEY Key;
  EFI_STATUS Status;
  UINTN Columns = 80, Rows = 25, Selected = 0, FormIndex = 0, ItemIndex = 0, Scroll = 0, ScrollStep = 1, EventIndex;
  BOOLEAN InForm = FALSE, Conditions = FALSE, Profile, Setup = FALSE, Sys = FALSE;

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
    Setup = ViewerRead (System->RuntimeServices->GetVariable, L"Setup", &mSetupGuid, mSetup, sizeof mSetup);
    Sys = ViewerRead (System->RuntimeServices->GetVariable, L"System", &mSystemGuid, mSystem, sizeof mSystem);
  }

  for (;;) {
    PAGE Page = {System->ConOut, MIN (80U, (Columns - 1) / 2), 0, Rows - 1, 0};
    CONST FORM *Form = &Forms[FormIndex];
    System->ConOut->ClearScreen (System->ConOut);
    Line (&Page, L"E320 Advanced Viewer | read-only");
    Line (&Page, Profile ? L"8NET37WW v1.21 | qualified by SMBIOS" : L"Firmware unconfirmed | static catalog only");
    if (Profile) {
      Line (&Page, Setup ? L"Setup snapshot available" : L"Setup snapshot unavailable");
      Line (&Page, Sys ? L"System snapshot available" : L"System snapshot unavailable");
    }
    if (!InForm) {
      CHAR16 Heading[48];
      UnicodeSPrint (Heading, sizeof Heading, L"Form %u / %u", (UINT32)(Selected + 1), (UINT32)ARRAY_SIZE (Forms));
      Line (&Page, Heading);
      Line (&Page, L"Up/Down: browse | Enter: open | Esc: exit");
      UINTN Window = MAX (1, Page.Visible / 2);
      UINTN Start = (Selected / Window) * Window;
      for (UINTN Index = Start; Index < MIN (Start + Window, ARRAY_SIZE (Forms)); Index++) {
        CHAR16 Name[160];
        UnicodeSPrint (Name, sizeof Name, L"%c %04x %s", Index == Selected ? L'>' : L' ',
                       Forms[Index].Id, Forms[Index].Title);
        Line (&Page, Name);
      }
    } else {
      CHAR16 Heading[64];
      PAGE Detail;
      UnicodeSPrint (Heading, sizeof Heading, L"Form 0x%04x | item %u/%u", Form->Id,
                     (UINT32)(ItemIndex + 1), Form->Count);
      Line (&Page, Heading);
      Line (&Page, L"Up/Down: item | PgUp/PgDn: text");
      Line (&Page, L"C: conditions | Enter: target | Esc: forms");
      ScrollStep = MAX (1, Page.Visible);
      Detail = (PAGE){Page.Output, Page.Width, Scroll, Page.Visible, 0};
      if (Conditions) {
        Line (&Detail, Form->Guards);
      } else {
        Details (&Detail, &Items[Form->Start + ItemIndex], Setup, Sys);
      }
      if (Scroll >= Detail.Total && Scroll != 0) {
        Scroll = 0;
        continue;
      }
    }
    do {
      Status = System->BootServices->WaitForEvent (1, &System->ConIn->WaitForKey, &EventIndex);
      if (EFI_ERROR (Status)) {
        return Status;
      }
      Status = System->ConIn->ReadKeyStroke (System->ConIn, &Key);
    } while (Status == EFI_NOT_READY);
    if (EFI_ERROR (Status)) {
      return Status;
    }
    if (Key.ScanCode == SCAN_ESC) {
      if (!InForm) {
        return EFI_SUCCESS;
      }
      InForm = Conditions = FALSE;
    } else if (InForm && (Key.UnicodeChar == L'c' || Key.UnicodeChar == L'C')) {
      Conditions = !Conditions;
      Scroll = 0;
    } else if (Key.UnicodeChar == CHAR_CARRIAGE_RETURN) {
      if (!InForm) {
        FormIndex = Selected;
        ItemIndex = Scroll = 0;
        InForm = TRUE;
      } else if (!Conditions) {
        UINT16 Target = Items[Form->Start + ItemIndex].Target;
        for (UINTN Index = 0; Target != 0 && Index < ARRAY_SIZE (Forms); Index++) {
          if (Forms[Index].Id == Target) {
            FormIndex = Selected = Index;
            ItemIndex = Scroll = 0;
            break;
          }
        }
      }
    } else if (InForm && (Key.ScanCode == SCAN_PAGE_UP || Key.ScanCode == SCAN_PAGE_DOWN)) {
      if (Key.ScanCode == SCAN_PAGE_UP) {
        Scroll -= MIN (Scroll, ScrollStep);
      } else {
        Scroll += ScrollStep;
      }
    } else if (Key.ScanCode == SCAN_UP || Key.ScanCode == SCAN_DOWN) {
      UINTN *Index = InForm ? &ItemIndex : &Selected;
      UINTN Limit = InForm ? Form->Count : ARRAY_SIZE (Forms);
      *Index = (*Index + (Key.ScanCode == SCAN_UP ? Limit - 1 : 1)) % Limit;
      Scroll = 0;
    }
  }
}
