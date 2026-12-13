"""Run from the repository root with a comparison build directory."""
import csv
import io
import json
import platform
import random
import shlex
import subprocess
import sys
from pathlib import Path

build = Path(sys.argv[1])
out = Path("benchmarks/results")
out.mkdir(exist_ok=True)
commands = json.loads((build / "compile_commands.json").read_text())
command = next(c["command"] for c in commands if c["file"].endswith("measure.cpp"))
compiler, *args = shlex.split(command)
cpu = next(line.split(":", 1)[1].strip() for line in
           Path("/proc/cpuinfo").read_text().splitlines() if line.startswith("model name"))
metadata = dict(cpu=cpu, os=platform.platform(),
                compiler=subprocess.check_output([compiler, "--version"], text=True).splitlines()[0],
                flags=[arg for arg in args if arg.startswith("-") and arg != "-c" and not arg.startswith("-I")],
                seed=42, warmups=2, repeats=7)
cases = []
for dataset in "mixed identifiers numbers operators comments strings malformed adversarial".split():
    sizes = [1024, 65536, 1048576] if dataset == "mixed" else [65536]
    for size in sizes:
        for backend in "scalar dfa simd flex re2c".split():
            modes = ["count", "spans"]
            if backend == "scalar":
                modes.extend(["reserved", "owning"])
            cases.extend((dataset, str(size), backend, mode) for mode in modes)
random.Random(42).shuffle(cases)
header = ("dataset,bytes,backend,mode,trial,tokens,errors,seconds,MB_s,tokens_s,"
          "new_calls,new_bytes,peak_KiB,cycles_B,instructions_B,branches,branch_misses,cache_misses")
rows = []
for case in cases:
    raw = subprocess.check_output([build / "lexer_bench", *case, str(metadata["repeats"])], text=True)
    trials = list(csv.reader(io.StringIO(raw)))
    if len(trials) != metadata["repeats"] or any(len(row) != len(header.split(",")) for row in trials):
        raise ValueError(case)
    rows.extend(trials)
with (out / "raw.csv").open("w", newline="") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(header.split(","))
    writer.writerows(rows)
(out / "environment.json").write_text(json.dumps(metadata, indent=2) + "\n")
