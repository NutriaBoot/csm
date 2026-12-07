#!/usr/bin/env bash
# Build the CSM16 binary (SeaBIOS with CONFIG_CSM) into CsmPkg/Csm16/Csm16.bin.
# SeaBIOS is LGPLv3. The binary built without --sdcard is kept in the
# repository (Csm16.options); the work tree is kept under $WORKSPACE/seabios.
# Usage: scripts/build-csm16.sh [--sdcard] [--force]
#   --sdcard  include SD card / eMMC support (PCI SD host controllers)
set -eo pipefail
CSM_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SEABIOS_URL="${SEABIOS_URL:-https://github.com/coreboot/seabios}"
SEABIOS_TAG="${SEABIOS_TAG:-rel-1.17.0}"
OUT="$CSM_ROOT/CsmPkg/Csm16/Csm16.bin"
STAMP="$CSM_ROOT/CsmPkg/Csm16/Csm16.options"
SDCARD=n; FORCE=""
for a in "$@"; do
  case "$a" in
    --sdcard) SDCARD=y ;;
    --force) FORCE=1 ;;
    *) echo "unknown option: $a" >&2; exit 2 ;;
  esac
done
OPTIONS="$SEABIOS_TAG sdcard=$SDCARD"
# Rebuild when the binary is missing or was built with other options.
if [ -f "$OUT" ] && [ -z "$FORCE" ] && [ "$(cat "$STAMP" 2>/dev/null)" = "$OPTIONS" ]; then
  exit 0
fi
if [ -n "$WORKSPACE" ]; then
  WS="$WORKSPACE"
elif [ -f "$CSM_ROOT/../edk2-setup/scripts/workspace.sh" ]; then
  . "$CSM_ROOT/../edk2-setup/scripts/workspace.sh"
  WS="$WORKSPACE"
else
  WS="$CSM_ROOT/../workspace"
fi
SRC="$WS/seabios"
mkdir -p "$WS"
if [ ! -d "$SRC/.git" ]; then
  git clone -q "$SEABIOS_URL" "$SRC"
fi
git -C "$SRC" fetch -q --tags origin
git -C "$SRC" -c advice.detachedHead=false checkout -q "$SEABIOS_TAG"
# LegacyBiosDxe shadows CSM16 below 1 MiB above the option ROM area, so it
# must fit in 128 KiB: drop what a CSM does not need (the UEFI side shows the
# splash and owns the TPM) and rarely used storage / old USB controllers.
# SD card / eMMC support (about 3 KiB) is optional.
cat > "$SRC/.config" <<'CFG'
CONFIG_CSM=y
CONFIG_QEMU_HARDWARE=y
CONFIG_ROM_SIZE=128
# CONFIG_BOOTSPLASH is not set
# CONFIG_TCGBIOS is not set
# CONFIG_PVSCSI is not set
# CONFIG_ESP_SCSI is not set
# CONFIG_LSI_SCSI is not set
# CONFIG_MEGASAS is not set
# CONFIG_MPT_SCSI is not set
# CONFIG_USB_UAS is not set
# CONFIG_USB_UHCI is not set
# CONFIG_USB_OHCI is not set
CFG
if [ "$SDCARD" = y ]; then
  echo "CONFIG_SDCARD=y" >> "$SRC/.config"
else
  echo "# CONFIG_SDCARD is not set" >> "$SRC/.config"
fi
make -C "$SRC" -s olddefconfig
make -C "$SRC" -s -j"$(nproc)"
cp "$SRC/out/Csm16.bin" "$OUT"
echo "$OPTIONS" > "$STAMP"
echo "CSM16: $OUT (SeaBIOS $SEABIOS_TAG, sdcard=$SDCARD)"
