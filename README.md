# NutriaBoot CSM

<img src="docs/images/logo.svg" width="96" alt="NutriaBoot logo">

CsmPkg adds a Compatibility Support Module (CSM) to EDK II, so that x86
firmware can boot operating systems and disks that use a legacy BIOS (MBR
boot sectors, INT 13h, VGA BIOS). EDK II removed its CSM in 2023; this
package carries those modules as an external package, without changes to
upstream EDK II. It is part of NutriaBoot and is built through
[NutriaBoot Setup](https://github.com/NutriaBoot/setup).

## Screenshots

Boot menu of a TUI build with a legacy boot option.

![Boot menu](docs/images/boot-menu.png)

A legacy MBR boot sector running after it was chosen.

![Legacy boot](docs/images/legacy-boot.png)

## Status

Legacy boot from an MBR disk works on QEMU (OVMF X64, Q35, without SMM),
from the boot menu of both the text and the touch interface. Not tested on
real hardware. x86 only.

## Contents

    CsmPkg/LegacyBiosDxe                 EFI_LEGACY_BIOS_PROTOCOL, 16-bit thunk, BBS
    CsmPkg/BiosVideoDxe                  graphics output through the VGA BIOS (VBE)
    CsmPkg/8259InterruptControllerDxe    PIC driver (EFI_LEGACY_8259_PROTOCOL)
    CsmPkg/8254TimerDxe                  PIT timer driver
    CsmPkg/Csm16                         CSM16 binary (SeaBIOS, built by scripts/build-csm16.sh)
    CsmPkg/CsmSettingsDxe                Setup page "CSM": CSM Support (load the CSM or not)
    CsmPkg/CsmPlatformDxe                carrier of the platform CsmSupportLib
    CsmPkg/PlatformOpRomDxe              legacy option ROMs from the firmware volume
    CsmPkg/Library/LegacyBootManagerLib  legacy boot options for the boot manager
    CsmPkg/Library/CsmSupportLibQemu     QEMU platform support (legacy region, IRQ routing)
    scripts/build-csm16.sh               builds the CSM16 binary from SeaBIOS
    tests/                               QEMU test

The modules come from EDK II `OvmfPkg` at edk2-stable202311, the last
release that included them. The protocol and GUID values are unchanged.
Changes from that release:

- Protocol, GUID and PCD declarations that were removed from `OvmfPkg.dec`
  are declared in `CsmPkg.dec`; the PCDs use the `gCsmPkgTokenSpaceGuid`
  token space.
- Legacy boot options without a description are named by device type and
  PCI location, for example "Harddisk (PCI 00:09.0)", so that several disks
  can be told apart.
- Legacy boot options created at a boot are placed after the UEFI boot
  options, so that adding the CSM does not change which device boots by
  default. Boot options the user has ordered are not moved.
- LegacyBiosDxe accepts that page 0 cannot be allocated. Since EDK II commit
  91bb5cee36 ("MdeModulePkg: Don't Allocate Page 0", June 2025) the DXE core
  refuses to allocate page 0 and never hands it out, so the interrupt vector
  table and BIOS data area can still use it.

## CSM16

The 16-bit part of the CSM is SeaBIOS built with `CONFIG_CSM=y`.
`CsmPkg/Csm16/Csm16.bin` is SeaBIOS rel-1.17.0 built by
`scripts/build-csm16.sh` without `--sdcard` (`Csm16.options` records the
options), so a build needs no network access. The script fetches SeaBIOS
(`SEABIOS_TAG`, default rel-1.17.0) and rebuilds the binary when other
options are asked for; it keeps the build tree in the build workspace.
SeaBIOS is licensed under the LGPLv3 (source:
https://github.com/coreboot/seabios, tag rel-1.17.0); firmware images that
include it are subject to its license.

The image must fit in 128 KiB, the space LegacyBiosDxe reserves below 1 MiB.
The script therefore leaves out the boot splash, TPM support, rarely used
SCSI controllers, SD cards and UHCI/OHCI USB controllers. Build with
`--csm-sdcard` instead of `--csm` to keep SD card and eMMC support (PCI SD
host controllers, about 3 KiB), for x86 tablets that boot from eMMC.

## Building

Check out this repository as `edk2-csm` next to `edk2-setup`, `edk2-tui`,
`edk2-gui` and `edk2-virtual-keyboard` (see the NutriaBoot Setup README),
then build with `--csm`:

    git clone https://github.com/NutriaBoot/csm edk2-csm
    cd edk2-setup
    scripts/build-platform.sh ovmf-x64 TUI DEBUG --csm

`--csm` builds the CSM16 binary if it is missing or was built with other
options, and changes the derived
platform as follows:

- adds the drivers above and `NullMemoryTestDxe`;
- replaces the local APIC timer with the 8254 / 8259 drivers and
  `QemuVideoDxe` with `BiosVideoDxe`;
- links `CsmSupportLibQemu` and `LegacyBootManagerLib` into `BdsDxe`, and
  `LegacyBootManagerLib` into the setup and boot menu applications;
- sets `PcdPciMmio64Size` to 0, because legacy option ROMs need their BARs
  below 4 GiB.

## Real hardware

The CSM modules do not depend on a chipset. A platform adds:

- a `CsmSupportLib` instance for its chipset (legacy region / PAM, PIRQ
  routing, the PCI interrupt routing table), linked as a NULL library into
  `CsmPlatformDxe`;
- `CsmSettingsDxe`, `CsmPlatformDxe`, `8259InterruptControllerDxe`,
  `LegacyBiosDxe` and `Csm16`, and `LegacyBootManagerLib` (NULL library) in
  `BdsDxe` and the boot applications. A platform that keeps its own timer
  (for example the HPET) leaves out `8254TimerDxe`: LegacyBiosDxe stops the
  timer through the Timer Architectural Protocol around each 16-bit call;
- optionally `PlatformOpRomDxe` with `PcdCsmPlatformOpRomFiles` for legacy
  option ROMs kept in the firmware volume, such as the VGA BIOS of an
  integrated graphics controller (no ROM BAR).

`CsmSettingsDxe` installs `gCsmEnabledProtocolGuid` when "CSM Support" is
enabled (default) and UEFI Secure Boot is not active. `CsmPlatformDxe` and
`PlatformOpRomDxe` depend on it, and `LegacyBiosDxe` on the protocols of the
library, so otherwise no part of the CSM starts.

## Limitations

- SMM: upstream EDK II removed the handling of the default SMBASE for CSM
  builds from OVMF `PlatformPei`. Builds with `SMM_REQUIRE` are not
  supported.
- Secure Boot must be disabled for legacy boot.
- SeaBIOS identifies a disk by its PCI device. Two disks on one controller
  (for example two SATA ports of one AHCI controller) get two boot options,
  but SeaBIOS boots the first disk of that controller for both.
- SD and eMMC (`--csm-sdcard`): the CSM makes legacy boot options only for disks that UEFI
  sees, so `SdMmcPciHcDxe` with `SdDxe` / `EmmcDxe` must accept the card
  (`EmmcDxe` needs eMMC 4.41 or later). The SD host controller must be
  visible on PCI: SeaBIOS does not find controllers that the platform has
  switched to ACPI mode, as many Bay Trail and Cherry Trail tablets do for
  their eMMC controller. Transfers use PIO and are slow.
- Real hardware needs a platform library in place of `CsmSupportLibQemu`
  (see above). SeaBIOS as CSM16 has been run on QEMU only.

## Testing

    scripts/build-platform.sh ovmf-x64 TUI DEBUG --test --csm
    scripts/collect-fw.sh ovmf-x64 TUI DEBUG --csm
    python3 ../edk2-csm/tests/csm_boot.py out/fw/ovmf-x64-tuicsm-debug TUI

`tests/csm_boot.py` attaches a disk with a small MBR boot sector
(`tests/mbr_image.py`), boots it from the boot menu and checks the text the
boot sector prints. With a GUI build and `GUI`, the boot menu is operated by
touch. A third argument picks the disk: `virtio` (default), `sd` for an SD
card on `sdhci-pci` (build with `--csm-sdcard`), or `emmc` (needs a patched QEMU; see the comment at the
top of the script).

## License

BSD-2-Clause-Patent. See [License.txt](License.txt). `CsmPkg/Csm16/Csm16.bin`
is SeaBIOS (LGPLv3).
