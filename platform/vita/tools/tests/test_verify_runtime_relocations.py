#!/usr/bin/env python3
"""Verify the Vita loader accepts only resolved static PC-relative ALU relocations."""
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from verify_runtime import verify


class Binary:
    def __init__(self, data):
        self.data = data

    def read_bytes(self):
        return self.data


class Text:
    def read_text(self):
        return ""


def build_runtime(relocation_info):
    section_names = ["", ".hash", ".dynsym", ".dynstr", ".dynamic",
                     ".rel.dyn", ".rel.plt", ".init_array", ".shstrtab"]
    shstrtab = b"\0" + b"\0".join(name.encode() for name in section_names[1:]) + b"\0"
    name_offsets = {}
    offset = 1
    for name in section_names[1:]:
        name_offsets[name] = offset
        offset += len(name) + 1

    dynstr = b"\0main\0"
    sections_data = {
        ".hash": b"\0" * 8,
        ".dynsym": struct.pack("<IIIBBH", 0, 0, 0, 0, 0, 0) +
                   struct.pack("<IIIBBH", 1, 0x1000, 4, 0x12, 0, 1),
        ".dynstr": dynstr,
        ".dynamic": struct.pack("<II", 0, 0),
        ".rel.dyn": struct.pack("<II", 0x1000, relocation_info),
        ".rel.plt": b"",
        ".init_array": struct.pack("<I", 0),
        ".shstrtab": shstrtab,
    }

    phoff = 52
    data_offset = phoff + 2 * 32
    section_headers = [b"\0" * 40]
    contents = bytearray()
    section_indexes = {name: index for index, name in enumerate(section_names)}
    section_types = {
        ".hash": 5, ".dynsym": 11, ".dynstr": 3, ".dynamic": 6,
        ".rel.dyn": 9, ".rel.plt": 9, ".init_array": 14, ".shstrtab": 3,
    }
    for name in section_names[1:]:
        data = sections_data[name]
        aligned_offset = (data_offset + len(contents) + 3) & ~3
        contents.extend(b"\0" * (aligned_offset - data_offset - len(contents)))
        contents.extend(data)
        link = section_indexes[".dynsym"] if name.startswith(".rel.") else 0
        if name == ".dynsym":
            link = section_indexes[".dynstr"]
        section_headers.append(struct.pack(
            "<IIIIIIIIII", name_offsets[name], section_types[name], 0, 0,
            aligned_offset, len(data), link, 1 if name == ".rel.dyn" else 0,
            4, 16 if name == ".dynsym" else 8 if name.startswith(".rel.") else 0
        ))

    shoff = data_offset + len(contents)
    phdrs = (
        struct.pack("<IIIIIIII", 1, 0, 0, 0, 0, 0x1000, 5, 0x1000) +
        struct.pack("<IIIIIIII", 1, 0, 0x1000, 0x1000, 0, 0x1000, 6, 0x1000)
    )
    ident = b"\x7fELF\x01\x01\x01" + b"\0" * 9
    header = struct.pack("<16sHHIIIIIHHHHHH", ident, 3, 40, 1, 0, phoff,
                         shoff, 0x400, 52, 32, 2, 40, len(section_headers), 8)
    return header + phdrs + contents + b"".join(section_headers)


def rejects(data, expected):
    try:
        verify(Binary(data), Text())
    except ValueError as error:
        assert expected in str(error), str(error)
        return
    raise AssertionError(f"Expected validation failure: {expected}")


def main():
    # Symbol index 1 is the defined `main` symbol.
    accepted = verify(Binary(build_runtime((1 << 8) | 61)), Text())
    assert accepted["relocation_types"] == [61]

    # An unresolved PC-relative symbol cannot be safely rebased by this loader.
    rejects(build_runtime(61), "R_ARM_ALU_PC_G2 relocation requires a defined symbol")
    rejects(build_runtime((1 << 8) | 20), "Unsupported relocation type 20")
    print("PASS: defined R_ARM_ALU_PC_G2 accepted; unresolved and unsupported relocations rejected")


if __name__ == "__main__":
    main()
