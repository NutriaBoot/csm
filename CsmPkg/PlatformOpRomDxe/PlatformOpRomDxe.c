/** @file
  Legacy option ROMs kept in the firmware volume for PCI devices that have
  none of their own (for example the VGA BIOS of an integrated graphics
  controller).

  The driver installs the EFI_PCI_OVERRIDE_PROTOCOL. Its GetPciRom() is
  called by the PCI bus driver for every PCI device it registers. The files
  listed in PcdCsmPlatformOpRomFiles (FFS file GUIDs, RAW section with the
  PCI option ROM image) are searched in order; the first image whose PCI
  data structure has the vendor ID of the device and its device ID (or, for
  PCI data structure revision 3, the device ID in its device list) becomes
  the option ROM of the device (EFI_PCI_IO_PROTOCOL.RomImage). LegacyBiosDxe
  starts it for a legacy boot, as it would start a ROM read from the ROM BAR.

  The driver depends on gCsmEnabledProtocolGuid, so the ROMs are attached
  only in a boot in which the CSM is loaded. The other functions of the
  protocol do nothing.

  Copyright (c) 2026, NutriaBoot contributors.
  SPDX-License-Identifier: BSD-2-Clause-Patent
**/

#include <Uefi.h>
#include <IndustryStandard/Pci.h>
#include <Protocol/PciIo.h>
#include <Protocol/PciOverride.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PcdLib.h>
#include <Library/UefiBootServicesTableLib.h>

/**
  TRUE when the option ROM image is for the device.

  @param[in] Image     The image.
  @param[in] Size      Its size in bytes.
  @param[in] VendorId  Vendor ID of the device.
  @param[in] DeviceId  Device ID of the device.
**/
STATIC
BOOLEAN
RomMatches (
  IN CONST UINT8  *Image,
  IN UINTN        Size,
  IN UINT16       VendorId,
  IN UINT16       DeviceId
  )
{
  CONST PCI_EXPANSION_ROM_HEADER   *Header;
  CONST PCI_3_0_DATA_STRUCTURE     *Pcir;
  CONST UINT16                     *List;
  UINTN                            Offset;

  if (Size < sizeof (PCI_EXPANSION_ROM_HEADER)) {
    return FALSE;
  }

  Header = (CONST PCI_EXPANSION_ROM_HEADER *)Image;
  if (Header->Signature != PCI_EXPANSION_ROM_HEADER_SIGNATURE) {
    return FALSE;
  }

  Offset = Header->PcirOffset;
  if ((Offset == 0) || ((Offset & 3) != 0) || (Offset + sizeof (PCI_DATA_STRUCTURE) > Size)) {
    return FALSE;
  }

  Pcir = (CONST PCI_3_0_DATA_STRUCTURE *)(Image + Offset);
  if ((Pcir->Signature != PCI_DATA_STRUCTURE_SIGNATURE) || (Pcir->VendorId != VendorId)) {
    return FALSE;
  }

  if (Pcir->DeviceId == DeviceId) {
    return TRUE;
  }

  if ((Pcir->Revision < 3) || (Pcir->DeviceListOffset == 0)) {
    return FALSE;
  }

  for (Offset += Pcir->DeviceListOffset; Offset + sizeof (UINT16) <= Size; Offset += sizeof (UINT16)) {
    List = (CONST UINT16 *)(Image + Offset);
    if (*List == 0) {
      break;
    }

    if (*List == DeviceId) {
      return TRUE;
    }
  }

  return FALSE;
}

STATIC
EFI_STATUS
EFIAPI
GetPciRom (
  IN  CONST EFI_PCI_PLATFORM_PROTOCOL  *This,
  IN        EFI_HANDLE                 PciHandle,
  OUT       VOID                       **RomImage,
  OUT       UINTN                      *RomSize
  )
{
  EFI_STATUS           Status;
  EFI_PCI_IO_PROTOCOL  *PciIo;
  UINT16               Ids[2];
  CONST EFI_GUID       *Files;
  UINTN                Count;
  UINTN                Index;
  VOID                 *Image;
  UINTN                Size;

  Status = gBS->HandleProtocol (PciHandle, &gEfiPciIoProtocolGuid, (VOID **)&PciIo);
  if (EFI_ERROR (Status)) {
    return EFI_NOT_FOUND;
  }

  Status = PciIo->Pci.Read (PciIo, EfiPciIoWidthUint16, PCI_VENDOR_ID_OFFSET, 2, Ids);
  if (EFI_ERROR (Status) || (Ids[0] == 0xFFFF)) {
    return EFI_NOT_FOUND;
  }

  Files = (CONST EFI_GUID *)PcdGetPtr (PcdCsmPlatformOpRomFiles);
  Count = PcdGetSize (PcdCsmPlatformOpRomFiles) / sizeof (EFI_GUID);
  for (Index = 0; Index < Count; Index++) {
    if (IsZeroGuid (&Files[Index])) {
      continue;
    }

    Image  = NULL;
    Status = GetSectionFromAnyFv (&Files[Index], EFI_SECTION_RAW, 0, &Image, &Size);
    if (EFI_ERROR (Status)) {
      continue;
    }

    if (RomMatches (Image, Size, Ids[0], Ids[1])) {
      DEBUG ((DEBUG_INFO, "PlatformOpRom: %g (%u bytes) for %04x:%04x\n", &Files[Index], Size, Ids[0], Ids[1]));
      *RomImage = Image;
      *RomSize  = Size;
      return EFI_SUCCESS;
    }

    FreePool (Image);
  }

  return EFI_NOT_FOUND;
}

STATIC
EFI_STATUS
EFIAPI
PlatformNotify (
  IN EFI_PCI_PLATFORM_PROTOCOL                      *This,
  IN EFI_HANDLE                                     HostBridge,
  IN EFI_PCI_HOST_BRIDGE_RESOURCE_ALLOCATION_PHASE  Phase,
  IN EFI_PCI_EXECUTION_PHASE                        ExecPhase
  )
{
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
PlatformPrepController (
  IN EFI_PCI_PLATFORM_PROTOCOL                     *This,
  IN EFI_HANDLE                                    HostBridge,
  IN EFI_HANDLE                                    RootBridge,
  IN EFI_PCI_ROOT_BRIDGE_IO_PROTOCOL_PCI_ADDRESS   PciAddress,
  IN EFI_PCI_CONTROLLER_RESOURCE_ALLOCATION_PHASE  Phase,
  IN EFI_PCI_EXECUTION_PHASE                       ExecPhase
  )
{
  return EFI_SUCCESS;
}

STATIC
EFI_STATUS
EFIAPI
GetPlatformPolicy (
  IN  CONST EFI_PCI_PLATFORM_PROTOCOL  *This,
  OUT       EFI_PCI_PLATFORM_POLICY    *PciPolicy
  )
{
  return EFI_UNSUPPORTED;
}

STATIC EFI_PCI_OVERRIDE_PROTOCOL  mPciOverride = {
  PlatformNotify,
  PlatformPrepController,
  GetPlatformPolicy,
  GetPciRom
};

EFI_STATUS
EFIAPI
PlatformOpRomDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_HANDLE  Handle;

  Handle = NULL;
  return gBS->InstallMultipleProtocolInterfaces (&Handle, &gEfiPciOverrideProtocolGuid, &mPciOverride, NULL);
}
