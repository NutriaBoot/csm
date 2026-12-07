/** @file
  Setup page "CSM" (variable L"CsmSettings", Include/Guid/CsmSettings.h)
  and the decision whether the CSM is loaded in this boot.

  With CSM Support enabled and UEFI Secure Boot not active, the driver
  installs gCsmEnabledProtocolGuid. CsmPlatformDxe (the platform
  CsmSupportLib) depends on it, and LegacyBiosDxe on the protocols of
  CsmSupportLib, so with CSM Support disabled, or Secure Boot active, no
  part of the CSM is started. A change counts from the next boot.

  The question, its values and default are those of the AMI Aptio V Setup
  "CSM Support" (Disabled, Enabled default). As there, the CSM is not
  loaded while Secure Boot is active.

  Copyright (c) 2026, NutriaBoot contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <Guid/CsmSettings.h>
#include <Guid/GlobalVariable.h>
#include <Protocol/DevicePath.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/HiiLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

extern UINT8  CsmSettingsVfrBin[];
extern UINT8  CsmSettingsDxeStrings[];
extern UINT8  CsmSettingsFontPackage[];

#pragma pack(1)
typedef struct {
  VENDOR_DEVICE_PATH          Vendor;
  EFI_DEVICE_PATH_PROTOCOL    End;
} HII_VENDOR_DEVICE_PATH;
#pragma pack()

STATIC HII_VENDOR_DEVICE_PATH  mHiiDevicePath = {
  {
    { HARDWARE_DEVICE_PATH, HW_VENDOR_DP, { (UINT8)sizeof (VENDOR_DEVICE_PATH), (UINT8)(sizeof (VENDOR_DEVICE_PATH) >> 8) } },
    CSM_SETTINGS_GUID
  },
  { END_DEVICE_PATH_TYPE, END_ENTIRE_DEVICE_PATH_SUBTYPE, { (UINT8)sizeof (EFI_DEVICE_PATH_PROTOCOL), 0 } }
};

/**
  TRUE when UEFI Secure Boot is active (L"SecureBoot" is 1).
**/
STATIC
BOOLEAN
IsSecureBootActive (
  VOID
  )
{
  UINT8       Value;
  UINTN       Size;
  EFI_STATUS  Status;

  Size   = sizeof (Value);
  Status = gRT->GetVariable (EFI_SECURE_BOOT_MODE_NAME, &gEfiGlobalVariableGuid, NULL, &Size, &Value);
  return (BOOLEAN)(!EFI_ERROR (Status) && (Size == sizeof (Value)) && (Value == 1));
}

EFI_STATUS
EFIAPI
CsmSettingsDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS    Status;
  CSM_SETTINGS  Settings = CSM_SETTINGS_DEFAULTS;
  CSM_SETTINGS  Read;
  UINTN         Size;
  BOOLEAN       SecureBoot;
  EFI_HANDLE    Handle;

  Size   = sizeof (Read);
  Status = gRT->GetVariable (CSM_SETTINGS_VARIABLE_NAME, &gCsmSettingsGuid, NULL, &Size, &Read);
  if (!EFI_ERROR (Status) && (Size == sizeof (Read)) && CSM_SETTINGS_VALID (&Read)) {
    CopyMem (&Settings, &Read, sizeof (Settings));
  } else {
    Status = gRT->SetVariable (
                    CSM_SETTINGS_VARIABLE_NAME,
                    &gCsmSettingsGuid,
                    EFI_VARIABLE_NON_VOLATILE | EFI_VARIABLE_BOOTSERVICE_ACCESS,
                    sizeof (Settings),
                    &Settings
                    );
    DEBUG ((DEBUG_INFO, "CsmSettings: default written: %r\n", Status));
  }

  SecureBoot = IsSecureBootActive ();
  DEBUG ((DEBUG_INFO, "CsmSettings: CSM support %u, Secure Boot %u\n", Settings.CsmSupport, SecureBoot));

  if ((Settings.CsmSupport == 1) && !SecureBoot) {
    Handle = NULL;
    Status = gBS->InstallMultipleProtocolInterfaces (&Handle, &gCsmEnabledProtocolGuid, NULL, NULL);
    ASSERT_EFI_ERROR (Status);
  }

  Handle = NULL;
  Status = gBS->InstallMultipleProtocolInterfaces (&Handle, &gEfiDevicePathProtocolGuid, &mHiiDevicePath, NULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  if (HiiAddPackages (&gCsmSettingsGuid, Handle, CsmSettingsVfrBin, CsmSettingsDxeStrings, CsmSettingsFontPackage, NULL) == NULL) {
    return EFI_OUT_OF_RESOURCES;
  }

  return EFI_SUCCESS;
}
