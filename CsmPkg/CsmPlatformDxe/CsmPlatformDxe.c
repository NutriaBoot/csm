/** @file
  Carrier of the platform CsmSupportLib.

  The platform links its CsmSupportLib instance into this driver as a NULL
  library (in the platform DSC). The library constructor installs the
  legacy region, legacy interrupt and legacy BIOS platform protocols, on
  which LegacyBiosDxe depends. The driver depends on gCsmEnabledProtocolGuid
  (CsmSettingsDxe), so with CSM Support disabled, or UEFI Secure Boot
  active, the library is not started and the CSM is not loaded.

  Copyright (c) 2026, NutriaBoot contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>

EFI_STATUS
EFIAPI
CsmPlatformDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  return EFI_SUCCESS;
}
