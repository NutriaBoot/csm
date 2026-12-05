"""Legacy boot through the CSM.

A disk with a real-mode MBR (tests/mbr_image.py) is attached as virtio-blk at
PCI 00:09.0. The test opens the Boot Menu of NutriaBoot Setup, checks that the
CSM created a legacy boot option for that disk, boots it, and waits for the
text the boot sector prints to the screen and the serial port.

Usage: python3 tests/csm_boot.py <firmware directory of a --csm --test TUI build>
Needs the edk2-setup checkout beside this one (QEMU harness and test helpers).
"""
import re
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
SETUP = HERE.parent.parent / "edk2-setup"
sys.path.insert(0, str(SETUP / "tests"))
sys.path.insert(0, str(HERE))
from setup_common import Machine, expect  # noqa: E402
from mbr_image import MESSAGE, write_image  # noqa: E402

TARGET = "Harddisk (PCI 00:09.0)"
ANSI = re.compile(r"\x1b\[[0-9;]*[A-Za-z]")

fw = Path(sys.argv[1])
out = HERE.parent / "out" / "csm-boot"
if (out / "debug.log").exists():
    (out / "debug.log").unlink()
img = write_image(out / "mbr.img")
m = Machine(fw, out, extra=["-drive", "file=%s,format=raw,if=none,id=legacy" % img,
                            "-device", "virtio-blk-pci,drive=legacy,addr=0x9"]).start()
try:
    lines = m.wait_log("[LegacyBds] New Boot Option", timeout=60)
    expect(any("Bbs" in ln for ln in lines), "the CSM creates legacy boot options")

    t0 = time.time()
    while not m.screen_has("Enter:Boot", timeout=0.6, shot_on_fail=False):
        if time.time() - t0 > 40:
            raise TimeoutError("Boot Menu did not open")
        m.q.key("f12")
    expect(m.screen_has(TARGET, timeout=5), "the Boot Menu lists %r" % TARGET)
    time.sleep(1.0)

    # Menu order = order in which the entries are first drawn.
    text = ANSI.sub("\n", m.q.buf)          # raw stream: cursor moves end each drawn piece
    names = []
    entry = re.compile(r"Harddisk \(PCI [0-9A-F:.]+\)|UEFI \S.*?(?=\s{2,}|$)|EFI Internal Shell|Enter Setup")
    for ln in text.splitlines():
        for e in entry.findall(ln):
            if e not in names:
                names.append(e)
    expect(TARGET in names, "found the entry in the menu %r" % names)
    m.shot("boot-menu")

    m.clear()
    m.keys(*(["down"] * names.index(TARGET)), "ret")
    expect(m.screen_has(MESSAGE.decode().strip(), timeout=30), "the MBR boot sector ran (legacy boot)")
    m.shot("legacy-boot")
finally:
    m.stop()
print("PASS csm_boot")
