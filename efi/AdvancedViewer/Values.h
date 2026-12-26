#ifndef E320_VIEWER_VALUES_H
#define E320_VIEWER_VALUES_H
#include <Uefi.h>

typedef enum {
  ProfileUnavailable, ProfileMissing, ProfileDuplicate, ProfileUnreadable,
  ProfileBadEntry, ProfileBadTable, ProfileWrongVersion, ProfileMatched
} VIEWER_PROFILE;

VIEWER_PROFILE ViewerProfile (CONST UINT8 *Table, UINTN Size, UINTN Count);

#define VIEWER_VARIABLE_LIMIT 4096
#define VIEWER_SETUP_MINIMUM  735
#define VIEWER_SYSTEM_MINIMUM 21

typedef enum {
  ReadSkipped, ReadNoService, ReadMissing, ReadFailed, ReadInvalidSize, ReadUnstable,
  ReadMismatch, ReadVerified
} VIEWER_READ_STATE;

typedef enum { ReadProbe, ReadData, ReadCompare } VIEWER_READ_PHASE;

typedef struct {
  VIEWER_READ_PHASE Phase;
  EFI_STATUS Status;
  UINTN Offered;
  UINTN Size;
  UINT32 Attributes;
} VIEWER_READ_STEP;

#define VIEWER_READ_ATTEMPTS 3
#define VIEWER_NO_ATTRIBUTES MAX_UINT32

typedef struct {
  VIEWER_READ_STATE State;
  UINTN Size;
  UINTN Steps;
  VIEWER_READ_STEP Trace[1 + 2 * VIEWER_READ_ATTEMPTS];
} VIEWER_READ_REPORT;

VOID ViewerRead (EFI_GET_VARIABLE Get, CHAR16 *Name, EFI_GUID *Guid, UINT8 *Buffer,
                 UINTN Capacity, UINTN Minimum, VIEWER_READ_REPORT *Report);

typedef enum { FieldUnmapped, FieldNoSnapshot, FieldInvalid, FieldValid } VIEWER_FIELD;
VIEWER_FIELD ViewerField (BOOLEAN Mapped, CONST VIEWER_READ_REPORT *Report, CONST UINT8 *Buffer,
                          UINTN Offset, UINT8 Width, UINT32 *Value);

BOOLEAN ViewerValue (CONST UINT8 *Buffer, UINTN Size, UINTN Offset, UINT8 Width,
                     UINT8 StartBit, UINT8 BitCount, UINT32 *Value);

#endif
