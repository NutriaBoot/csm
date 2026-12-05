"""Raw disk image with a minimal real-mode MBR boot sector for the CSM test.

The boot code prints MESSAGE through INT 10h (screen) and directly to the
first serial port (0x3F8), then halts. A legacy BIOS boot reaches it; a
UEFI boot never runs it.
"""
from pathlib import Path

MESSAGE = b"NUTRIABOOT LEGACY MBR OK\r\n"
BASE = 0x7C00


def boot_sector() -> bytes:
    code = bytearray()
    fix = {}

    def emit(*b):
        code.extend(b)

    emit(0x31, 0xC0)                # xor ax,ax
    emit(0x8E, 0xD8)                # mov ds,ax
    emit(0xBE, 0, 0); fix["msg"] = len(code) - 2   # mov si,msg
    nxt = len(code)
    emit(0x8A, 0x1C)                # mov bl,[si]
    emit(0x46)                      # inc si
    emit(0x84, 0xDB)                # test bl,bl
    emit(0x74, 0); fix["done"] = len(code) - 1     # jz done
    wait = len(code)
    emit(0xBA, 0xFD, 0x03)          # mov dx,0x3fd (line status)
    emit(0xEC)                      # in al,dx
    emit(0xA8, 0x20)                # test al,0x20 (THR empty)
    emit(0x74, (wait - (len(code) + 2)) & 0xFF)    # jz wait
    emit(0xBA, 0xF8, 0x03)          # mov dx,0x3f8
    emit(0x88, 0xD8)                # mov al,bl
    emit(0xEE)                      # out dx,al
    emit(0xB4, 0x0E)                # mov ah,0x0e
    emit(0xB7, 0x00)                # mov bh,0
    emit(0xCD, 0x10)                # int 0x10
    emit(0xEB, (nxt - (len(code) + 2)) & 0xFF)     # jmp next
    done = len(code)
    emit(0xF4)                      # hlt
    emit(0xEB, 0xFD)                # jmp $-1
    msg = len(code)
    code.extend(MESSAGE + b"\0")
    code[fix["done"]] = done - (fix["done"] + 1)
    addr = BASE + msg
    code[fix["msg"]:fix["msg"] + 2] = addr.to_bytes(2, "little")
    sector = bytes(code).ljust(446, b"\0")
    # One active partition entry so firmware treats the disk as bootable.
    part = bytes([0x80, 0, 2, 0, 0x01, 0, 0x3F, 0]) + (1).to_bytes(4, "little") + (2047).to_bytes(4, "little")
    sector += part.ljust(64, b"\0") + b"\x55\xAA"
    assert len(sector) == 512
    return sector


def write_image(path: Path, size_mib: int = 1) -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    with open(path, "wb") as f:
        f.write(boot_sector())
        f.truncate(size_mib * 1024 * 1024)
    return path


if __name__ == "__main__":
    import sys
    print(write_image(Path(sys.argv[1] if len(sys.argv) > 1 else "mbr.img")))
