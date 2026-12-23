[Defines]
  PLATFORM_NAME                  = E320Inspector
  PLATFORM_GUID                  = A4589730-314C-466B-A249-E06542CF3457
  PLATFORM_VERSION               = 0.2
  DSC_SPECIFICATION              = 0x0001001B
  OUTPUT_DIRECTORY               = Build/E320Inspector
  SUPPORTED_ARCHITECTURES         = X64
  BUILD_TARGETS                  = RELEASE
  SKUID_IDENTIFIER               = DEFAULT

!ifdef VM_EXPORT
  DEFINE INSPECTOR_EXPORT = $(VM_EXPORT)
!else
  DEFINE INSPECTOR_EXPORT = 0
!endif

!ifdef HII_LANGUAGES
  DEFINE INSPECTOR_LANGUAGES = $(HII_LANGUAGES)
!else
  DEFINE INSPECTOR_LANGUAGES = 0
!endif

[BuildOptions]
  GCC:*_*_X64_CC_FLAGS = -DINSPECTOR_VM_EXPORT=$(INSPECTOR_EXPORT) -DINSPECTOR_HII_LANGUAGES=$(INSPECTOR_LANGUAGES)

[LibraryClasses]
  BaseLib|MdePkg/Library/BaseLib/BaseLib.inf
  BaseMemoryLib|MdePkg/Library/BaseMemoryLib/BaseMemoryLib.inf
  DebugLib|MdePkg/Library/BaseDebugLibNull/BaseDebugLibNull.inf
  DevicePathLib|MdePkg/Library/UefiDevicePathLib/UefiDevicePathLib.inf
  MemoryAllocationLib|MdePkg/Library/UefiMemoryAllocationLib/UefiMemoryAllocationLib.inf
  PcdLib|MdePkg/Library/BasePcdLibNull/BasePcdLibNull.inf
  PrintLib|MdePkg/Library/BasePrintLib/BasePrintLib.inf
  RegisterFilterLib|MdePkg/Library/RegisterFilterLibNull/RegisterFilterLibNull.inf
  StackCheckLib|MdePkg/Library/StackCheckLibNull/StackCheckLibNull.inf
  UefiApplicationEntryPoint|MdePkg/Library/UefiApplicationEntryPoint/UefiApplicationEntryPoint.inf
  UefiBootServicesTableLib|MdePkg/Library/UefiBootServicesTableLib/UefiBootServicesTableLib.inf
  UefiLib|MdePkg/Library/UefiLib/UefiLib.inf
  UefiRuntimeServicesTableLib|MdePkg/Library/UefiRuntimeServicesTableLib/UefiRuntimeServicesTableLib.inf

[Components]
  E320Inspector.inf
!ifdef DRIVER_FIXTURES
  tests/HiiImageFixtures.inf
!endif
