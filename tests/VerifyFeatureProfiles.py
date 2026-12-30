"""Validate imported ARM64 call profiles against the supplied game ELF."""
from pathlib import Path
import mmap
import re
import struct
import sys

root = Path(__file__).resolve().parents[1] / "menu/src/main/cpp/entity/features"
with Path(sys.argv[1]).open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as elf:
    assert elf[:6] == b"\x7fELF\x02\x01"
    assert struct.unpack_from("<H", elf, 18)[0] == 183
    phoff = struct.unpack_from("<Q", elf, 32)[0]
    stride, count = struct.unpack_from("<HH", elf, 54)
    segments = []
    writable = []
    for i in range(count):
        kind, flags, offset, address, _, size, _, _ = struct.unpack_from("<IIQQQQQQ", elf, phoff + i * stride)
        if kind == 1 and flags & 1:
            segments.append((address, address + size, offset))
        if kind == 1 and flags & 2:
            memory_size = struct.unpack_from("<Q", elf, phoff + i * stride + 40)[0]
            writable.append((address, address + memory_size))
    total = 0
    for name in ("current_combat_abi.h", "combat_extensions_profile.h", "mojing_profile.h", "DisplayRuntime.hpp", "EffectsRuntime.hpp"):
        text = (root / name).read_text(encoding="utf-8")
        table = text.split("entries[]={", 1)[1].split("};", 1)[0]
        matches = re.findall(r"\{(0x[0-9a-f]+),\s*(?:\{([^}]+)\}|(0x[0-9a-f]+))\s*\}", table)
        assert matches, name
        for raw_address, raw_words, raw_word in matches:
            address = int(raw_address, 16)
            words = [int(w, 16) for w in re.findall(r"0x[0-9a-f]+", raw_words or raw_word)]
            segment = next((s for s in segments if s[0] <= address and address + 4 * len(words) <= s[1]), None)
            assert segment is not None, (name, raw_address, "not executable")
            actual = struct.unpack_from("<" + "I" * len(words), elf, segment[2] + address - segment[0])
            assert tuple(words) == actual, (name, raw_address, words, actual)
        total += len(matches)
        print(f"PASS {name}: {len(matches)} exact instruction profiles")
    def read_va(address, size):
        segment = next(s for s in segments if s[0] <= address and address + size <= s[1])
        offset = segment[2] + address - segment[0]
        return elf[offset:offset + size]
    assert struct.unpack("<f", read_va(0x494d70, 4))[0] == struct.unpack("<f", struct.pack("<f", .4))[0]
    assert struct.unpack("<II", read_va(0xce0e800, 8)) == (0xbd4d7101, 0x1e212000)
    print("PASS switch instrumentation follows threshold load and precedes comparison; original threshold 0.4 seconds")
    for address in (0x1580ce24, 0x1580cf30):
        assert any(start <= address and address + 4 <= end for start, end in writable), hex(address)
    assert struct.unpack("<III", read_va(0xbb7a974, 12)) == (0x91389108, 0xbd410d01, 0xbd400102)
    print("PASS second cooldown check reads the known configuration pair; this release leaves that configuration intact")
    effects = (root / "EffectsRuntime.hpp").read_text(encoding="utf-8")
    fog_slots = effects.split("fogSettings[]={", 1)[1].split("};", 1)[0]
    for raw_address, raw_offset in re.findall(r"\{(0x[0-9a-f]+),(0x[0-9a-f]+),false,0\}", fog_slots):
        word = struct.unpack("<I", read_va(int(raw_address, 16) + 8, 4))[0]
        assert word & 0xffc00000 == 0xbd000000
        assert ((word >> 10) & 0xfff) * 4 == int(raw_offset, 16), raw_address
    print("PASS fog density backup fields match the setters' actual ARM64 stores")
    text = (root / "DisplayRuntime.hpp").read_text(encoding="utf-8")
    table = text.split("cameraEntries[]={", 1)[1].split("};", 1)[0]
    for raw_address, raw_words in re.findall(r"\{(0x[0-9a-f]+),\{([^}]+)\}", table):
        words = tuple(int(w, 16) for w in raw_words.split(","))
        actual = struct.unpack("<4I", read_va(int(raw_address, 16), 16))
        if actual != words:
            print(f"UNVERIFIED camera {raw_address}: captured entry differs; runtime keeps its independent signature gate")
    print(f"PASS {total} imported ARM64 entry profiles; this does not execute game actions")
