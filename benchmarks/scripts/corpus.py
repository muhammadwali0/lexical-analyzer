"""Deterministic byte streams. Each requested size is a lower bound."""
import random
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PROGRAMS = {p.stem: p.read_bytes() for p in sorted((ROOT / "datasets").glob("*.ml"))}
SEEDS = (17, 271, 4099)
SIZES = [1024 * 4**i for i in range(9)] + [128 * 1024**2]


def records(name, rng):
    if name in PROGRAMS:
        while True:
            yield PROGRAMS[name] + b"\n"
    if name == "application":
        while True:
            yield rng.choice(list(PROGRAMS.values())) + b"\n"
    if name.startswith("id-"):
        length = int(name.split("-")[1])
        while True:
            yield b"x" + bytes(rng.choices(b"abXYZ_123", k=length - 1)) + b" "
    isolated = {
        "spaces": b" " * 256 + b"x ",
        "digits": b"8" * 256 + b".25e-2 ",
        "line": b"//" + b"x" * 256 + b"\n",
        "block": b"/*" + b"*" * 256 + b"/ ",
        "quoted": b'"' + b"x" * 256 + b'" ',
        "escaped": b'"' + b"\\n" * 128 + b'" ',
        "ambiguous": b"<<= >> >= < <= > >>= << ",
        "simple": b"+ - % ^ ~ | & ! ",
        "keywords": b"if else return while ifx _while return2 ",
    }
    if name in isolated:
        while True:
            yield isolated[name]
    density = {"number": b"3.14159e-8 ", "operator": b">>= ", "comment": b"/* change */ ",
               "string": b'"change" ', "space": b" " * 12, "error": b"0b12; "}
    if name.startswith("density-"):
        _, kind, percent = name.split("-")
        while True:
            yield density[kind] if rng.randrange(100) < int(percent) else b"item_1 "
    while True:
        ident = str(rng.randrange(10000)).encode()
        if name == "mixed":
            yield b"while (count_" + ident + b" != 0) { /* update */ count_" + ident + b' -= 1; if (ready) return "done"; }\n'
        elif name == "identifiers":
            yield b"accumulated_sensor_reading_for_channel_" + ident + b" _x" + ident + b" "
        elif name == "numbers":
            yield ident + b" 1.25e-7 0xdead 0B101 42.3 "
        elif name == "operators":
            yield b"++ >>= << && -> != == *= % + - | / "
        elif name == "comments":
            yield b"/* " + ident + b"*" * 120 + b"/ // skip to end of line\n"
        elif name == "strings":
            yield b'"quoted\\ntext ' + ident + b' with \\"escapes\\"" ' + b"'\\t' "
        elif name == "malformed":
            yield b'@ 0b12 3e+ "\\q" ' + ident + b" ;\n"
        elif name == "adversarial":
            yield b"a" * 4096 + b" /*" + b"*" * 4096 + b"/ "
        elif name == "constant":
            yield b"x" * 64 + b" "
        else:
            raise ValueError(name)


def generate(name, target, seed):
    if name.startswith("align-"):
        offset = int(name.split("-")[1])
        # Constant stride keeps every identifier at the same relative offset.
        return b" " * offset + (b"x" * 95 + b";") * ((target + 95) // 96) + b" " * (32-offset)
    data = bytearray()
    for record in records(name, random.Random(seed)):
        data.extend(record)
        if len(data) >= target:
            return bytes(data)
