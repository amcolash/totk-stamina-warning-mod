#!/usr/bin/env python3
"""Minimal ELF64 (AArch64) -> Switch NSO0 converter (uncompressed)."""
import hashlib
import struct
import sys
from pathlib import Path


def elf_to_nso(elf_path: Path, nso_path: Path):
    data = elf_path.read_bytes()
    assert data[:4] == b"\x7fELF" and data[4] == 2 and data[5] == 1, "Not ELF64 LE"

    e_phoff, e_shoff = struct.unpack_from("<QQ", data, 0x20)
    e_phentsize, e_phnum = struct.unpack_from("<HH", data, 0x36)

    loads = []
    for i in range(e_phnum):
        off = e_phoff + i * e_phentsize
        p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align = struct.unpack_from("<IIQQQQQQ", data, off)
        if p_type == 1:  # PT_LOAD
            loads.append((p_vaddr, p_offset, p_filesz, p_memsz, p_flags))

    assert len(loads) == 3, f"Expected 3 PT_LOAD segments (text, rodata, data), got {len(loads)}"
    text_seg, ro_seg, data_seg = loads

    text_bytes = data[text_seg[1]:text_seg[1] + text_seg[2]]
    ro_bytes = data[ro_seg[1]:ro_seg[1] + ro_seg[2]]
    data_bytes = data[data_seg[1]:data_seg[1] + data_seg[2]]
    bss_size = max(0, data_seg[3] - data_seg[2])

    # Segment file offsets inside NSO (0x100 header)
    hdr_size = 0x100
    text_foff = hdr_size
    ro_foff = text_foff + len(text_bytes)
    data_foff = ro_foff + len(ro_bytes)

    # Flags: bits 3..5 = check SHA-256 hashes (uncompressed -> bits 0..2 = 0)
    flags = 0x38
    build_id = hashlib.sha256(text_bytes + ro_bytes + data_bytes).digest()

    hdr = bytearray(hdr_size)
    struct.pack_into("<4sIII", hdr, 0x00, b"NSO0", 0, 0, flags)
    struct.pack_into("<IIII", hdr, 0x10, text_foff, text_seg[0], len(text_bytes), 0)
    struct.pack_into("<IIII", hdr, 0x20, ro_foff, ro_seg[0], len(ro_bytes), 0)
    struct.pack_into("<IIII", hdr, 0x30, data_foff, data_seg[0], len(data_bytes), bss_size)
    hdr[0x40:0x60] = build_id
    struct.pack_into("<III", hdr, 0x60, len(text_bytes), len(ro_bytes), len(data_bytes))
    hdr[0xA0:0xC0] = hashlib.sha256(text_bytes).digest()
    hdr[0xC0:0xE0] = hashlib.sha256(ro_bytes).digest()
    hdr[0xE0:0x100] = hashlib.sha256(data_bytes).digest()

    nso_path.parent.mkdir(parents=True, exist_ok=True)
    nso_path.write_bytes(bytes(hdr) + text_bytes + ro_bytes + data_bytes)
    print(f"Wrote NSO {nso_path} ({nso_path.stat().st_size} bytes): "
          f"text=0x{text_seg[0]:x}+0x{len(text_bytes):x}, "
          f"ro=0x{ro_seg[0]:x}+0x{len(ro_bytes):x}, "
          f"data=0x{data_seg[0]:x}+0x{len(data_bytes):x}, bss=0x{bss_size:x}")


if __name__ == "__main__":
    elf_to_nso(Path(sys.argv[1]), Path(sys.argv[2]))
