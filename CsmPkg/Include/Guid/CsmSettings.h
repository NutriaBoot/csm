/** @file
  Setup settings of the CSM (CsmSettingsDxe) and the protocol that tells
  that the CSM is to be loaded in this boot.

  Variable L"CsmSettings" (gCsmSettingsGuid, non-volatile, boot service
  access): CSM_SETTINGS.

  gCsmEnabledProtocolGuid (no interface) is installed by CsmSettingsDxe when
  CsmSupport is 1 and UEFI Secure Boot is not active (variable L"SecureBoot"
  is not 1). CsmPlatformDxe, which carries the platform CsmSupportLib,
  depends on it, so LegacyBiosDxe (which depends on the protocols of
  CsmSupportLib) is not dispatched otherwise.

  Copyright (c) 2026, NutriaBoot contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#ifndef CSM_SETTINGS_H_
#define CSM_SETTINGS_H_

#define CSM_SETTINGS_GUID \
  { 0x62c69f92, 0x907a, 0x4f16, { 0xba, 0x41, 0xbd, 0x3e, 0x3a, 0x38, 0x6c, 0xb4 } }

#define CSM_ENABLED_PROTOCOL_GUID \
  { 0x395f487f, 0x4949, 0x4c5b, { 0xad, 0x4e, 0x80, 0xfe, 0x77, 0x87, 0x02, 0xad } }

#define CSM_SETTINGS_VARIABLE_NAME  L"CsmSettings"

#pragma pack(1)
typedef struct {
  UINT8    CsmSupport;     ///< 0 Disabled, 1 Enabled (default)
} CSM_SETTINGS;
#pragma pack()

#define CSM_SETTINGS_DEFAULTS  { 1 }

#define CSM_SETTINGS_VALID(Settings)  ((Settings)->CsmSupport <= 1)

#ifndef VFRCOMPILE
extern EFI_GUID  gCsmSettingsGuid;
extern EFI_GUID  gCsmEnabledProtocolGuid;
#endif

#endif
