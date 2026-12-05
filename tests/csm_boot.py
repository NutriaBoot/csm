"""Legacy boot through the CSM.

A disk with a real-mode MBR (tests/mbr_image.py) is attached at PCI 00:09.0
(virtio-blk, or an SD card / eMMC on an SD host controller). The test opens
the Boot Menu of NutriaBoot Setup, checks that the CSM created a legacy boot
option for that disk, boots it, and waits for the text the boot sector prints
to the screen and the serial port.

Usage: python3 tests/csm_boot.py <firmware directory of a --csm --test build> [TUI|GUI] [virtio|sd|emmc]
GUI: the Boot Menu is operated by touch (virtio-tablet).
emmc: upstream QEMU (up to 10.1 at least) cannot run it. Its emmc device cannot
be added with -device and reports EXT_CSD revision 3 without partitioning
support, which EmmcDxe rejects (it needs revision 5, eMMC 4.41, as on real
chips); with no UEFI block device the CSM makes no legacy boot option. It
needs a QEMU build that makes the device user-creatable and sets
ext_csd[EXT_CSD_REV] = 5 and ext_csd[EXT_CSD_PARTITION_SUPPORT] = 1.
Needs the edk2-setup and edk2-gui checkouts beside this one (QEMU harness and
test helpers).
"""
import re
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
SETUP = HERE.parent.parent / "edk2-setup"
sys.path.insert(0, str(SETUP / "tests"))
sys.path.insert(0, str(HERE.parent.parent / "edk2-gui" / "tests"))
sys.path.insert(0, str(HERE))
from setup_common import Machine, expect  # noqa: E402
from mbr_image import MESSAGE, write_image  # noqa: E402

TARGET = "Harddisk (PCI 00:09.0)"
TUI_TARGET = "HDD: " + TARGET          # the text menu shows the device type first
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")

fw = Path(sys.argv[1])
ui = sys.argv[2].upper() if len(sys.argv) > 2 else "TUI"
bus = sys.argv[3].lower() if len(sys.argv) > 3 else "virtio"
# The disk sits at PCI 00:09.0 on every bus, so the legacy option has the same name.
DEVICES = {
    "virtio": ["-device", "virtio-blk-pci,drive=legacy,addr=0x9"],
    # SD host controller (SDHCI) with an SD card or an eMMC chip on it, as
    # on x86 tablets. CSM16 drives it in PIO mode.
    "sd": ["-device", "sdhci-pci,addr=0x9", "-device", "sd-card,drive=legacy"],
    "emmc": ["-device", "sdhci-pci,addr=0x9", "-device", "emmc,drive=legacy"],
}
if bus not in DEVICES:
    sys.exit("bus must be one of: " + ", ".join(DEVICES))
out = HERE.parent / "out" / ("csm-boot-%s-%s" % (ui.lower(), bus))
if (out / "debug.log").exists():
    (out / "debug.log").unlink()
img = write_image(out / "mbr.img")
disk = ["-drive", "file=%s,format=raw,if=none,id=legacy" % img] + DEVICES[bus]
if ui == "GUI":
    from gui_common import Touch, TABLET  # noqa: E402
    disk = TABLET + disk
m = Machine(fw, out, extra=disk).start()
try:
    lines = m.wait_log("[LegacyBds] New Boot Option", timeout=60)
    expect(any("Bbs" in ln for ln in lines), "the CSM creates legacy boot options")

    if ui == "GUI":
        t = Touch(m.q, m.debug_log)
        t0 = time.time()
        while True:
            m.q.key("f12")
            try:
                t.wait_for("Enter Setup", timeout=0.8)
                break
            except TimeoutError:
                if time.time() - t0 > 60:
                    raise
        t.wait_for(TARGET, timeout=10)
        print("  ok: the Boot Menu lists %r" % TARGET)
        time.sleep(1.5)
        m.shot("boot-menu")
        m.clear()
        t.tap(TARGET, exact=True)
        # The boot sector writes to the serial port too.
        expect(m.screen_has(MESSAGE.decode().strip(), timeout=30), "the MBR boot sector ran (legacy boot by touch)")
        m.shot("legacy-boot")
        m.stop()
        print("PASS csm_boot")
        sys.exit(0)

    t0 = time.time()
    while not m.screen_has("Please select boot device", timeout=0.6, shot_on_fail=False):
        if time.time() - t0 > 40:
            raise TimeoutError("Boot Menu did not open")
        m.q.key("f12")
    expect(m.screen_has(TUI_TARGET, timeout=5), "the Boot Menu lists %r" % TUI_TARGET)
    time.sleep(1.0)

    # Menu order = order in which the entries are first drawn.
    text = ANSI.sub("\n", m.q.buf)          # raw stream: cursor moves end each drawn piece
    names = []
    entry = re.compile(r"(?:HDD|USB|CD/DVD|Network|FDD): \S.*?(?=\s{2,}|$)|EFI Internal Shell|<Enter Setup>")
    for ln in text.splitlines():
        for e in entry.findall(ln):
            if e not in names:
                names.append(e)
    expect(TUI_TARGET in names, "found the entry in the menu %r" % names)
    m.shot("boot-menu")

    m.clear()
    m.keys(*(["down"] * names.index(TUI_TARGET)), "ret")
    expect(m.screen_has(MESSAGE.decode().strip(), timeout=30), "the MBR boot sector ran (legacy boot)")
    m.shot("legacy-boot")
finally:
    m.stop()
print("PASS csm_boot")
