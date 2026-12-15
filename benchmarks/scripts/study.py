"""Run the blocked study from the repository root after build_study.py."""
import argparse
import csv
import hashlib
import json
import os
from pathlib import Path
import platform
import random
import shlex
import subprocess
import time

from build_study import BASELINE, BUILD, VARIANTS
from corpus import generate, SEEDS, SIZES

MAIN = "mixed identifiers numbers operators comments strings malformed adversarial application inventory decoder".split()
ISOLATED = dict(Word="id-128", Digit="digits", Space="spaces", Line="line",
                Block="block", String="quoted")
NATIVE = ("scalar", "dfa", "sse2", "avx2", "auto")
FIELDS = ("seconds cpu_seconds tokens errors calls allocated peak_KiB cycles_B instructions_B "
          "branches misses cache_misses l1d_misses load_seconds capacity_bytes release_seconds "
          "first_seconds address_mod32").split()


def cases():
    """Each yielded case runs on each seed in each shuffled round."""
    caseset = set()

    def add(dataset, backends=NATIVE, modes=("spans",), variants=("gcc",), size=65536):
        for build in variants:
            for backend in backends:
                for mode in modes:
                    caseset.add((dataset, size, build, backend, mode))

    for dataset in MAIN:
        add(dataset, (*NATIVE, "flex", "re2c"), ("count", "spans"))
        add(dataset, ("scalar", "dfa"), ("count", "spans"), ("baseline",))
        add(dataset, ("dfa",), variants=("compact",))
    for dataset in [*ISOLATED.values(), "escaped", "simple", "ambiguous", "constant",
                    "keywords", *("id-" + str(i) for i in (1, 4, 8, 15, 16, 17, 31, 32, 33, 64, 256))]:
        add(dataset)
    for kind in ("number", "operator", "space", "string", "comment", "error"):
        for level in (5, 50, 95):
            add(f"density-{kind}-{level}", ("scalar", "dfa", "avx2"))
    for offset in range(32):
        add(f"align-{offset}", ("scalar", "sse2", "avx2"), ("borrow",))
    for run, dataset in ISOLATED.items():
        for workload in (dataset, "application"):
            add(workload, ("avx2",), variants=("no" + run,))
    for dataset in ("identifiers", "application", "operators", "comments", "keywords", "malformed"):
        add(dataset, ("scalar",), "spans count linear exact heuristic copy copy_only borrow owning arena".split())
    for dataset in ("application", "id-128", "operators", "digits"):
        add(dataset, ("scalar", "dfa", "avx2"), variants=("clang", "gcc23", "gccO2", "native"))
    for size in SIZES:
        add("block", ("scalar", "dfa", "avx2"), size=size)
        if size <= 4 * 1024**2:
            add("application", ("scalar", "dfa", "avx2"), size=size)
    return sorted(caseset)


def blocks():
    rng = random.Random(20261215)
    groups = {}
    for workload, size, *variant in cases():
        groups.setdefault((workload, size), []).append(variant)
    for repetition in range(5):
        order = [(name, size, seed) for name, size in groups for seed in SEEDS]
        rng.shuffle(order)
        for name, size, seed in order:
            variants = groups[name, size].copy()
            rng.shuffle(variants)
            yield repetition, name, size, seed, variants


def read(path):
    try:
        return path.read_text().strip()
    except OSError:
        return ""


def output(*command):
    return subprocess.check_output(command, text=True).strip()


def environment(cpu):
    cpu_dir = Path(f"/sys/devices/system/cpu/cpu{cpu}/cpufreq")
    info = dict(commit=output("git", "rev-parse", "HEAD"), baseline=BASELINE,
                os=platform.platform(), python=platform.python_version(), cpu=cpu,
                model=next(line.split(":", 1)[1].strip() for line in
                           read(Path("/proc/cpuinfo")).splitlines() if line.startswith("model name")),
                governor=read(cpu_dir / "scaling_governor"), driver=read(cpu_dir / "scaling_driver"),
                no_turbo=read(Path("/sys/devices/system/cpu/intel_pstate/no_turbo")),
                seeds=SEEDS, shuffle_seed=20261215, rounds=5, warmups=2, builds={})
    for tool in ("g++", "clang++", "flex", "re2c", "cmake"):
        info[tool] = output(tool, "--version").splitlines()[0]
    for name in VARIANTS:
        dest = BUILD / name
        commands = json.loads((dest / "compile_commands.json").read_text())
        flags = {Path(c["file"]).name: shlex.split(c["command"])[1:] for c in commands
                 if c["file"].endswith(("scalar/lexer.cpp", "trial.cpp"))}
        if name == "baseline":
            flags["trial.cpp"] = json.loads((dest / "driver.json").read_text())[1:]
        info["builds"][name] = {
            key: [arg.replace(str(Path.cwd()), ".") for arg in args[:args.index("-o")]]
            for key, args in flags.items()}
    return info


def run(cpu, directory):
    os.sched_setaffinity(0, {cpu})
    frequency = Path(f"/sys/devices/system/cpu/cpu{cpu}/cpufreq/scaling_cur_freq")
    sensor = next((p.parent / "temp1_input" for p in Path("/sys/class/hwmon").glob("*/name")
                   if read(p) == "coretemp"), Path("/nonexistent"))
    directory.mkdir(parents=True, exist_ok=False)
    (directory / "environment.json").write_text(json.dumps(environment(cpu), indent=2) + "\n")
    source = BUILD / "input.ml"
    with (directory / "trials.csv").open("x") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow("round dataset target seed build backend mode size sha256 timestamp freq_kHz temp_mC load1".split() + FIELDS)
        for i, (rep, name, target, seed, variants) in enumerate(blocks()):
            data = generate(name, target, seed)
            source.write_bytes(data)
            digest = hashlib.sha256(data).hexdigest()
            length = len(data)
            del data
            counts = None
            for build, backend, mode in variants:
                stamp = [time.time(), read(frequency), read(sensor), os.getloadavg()[0]]
                row = output(BUILD / build / "lexer_trial", source, backend, mode).split(",")
                if len(row) != len(FIELDS) or float(row[0]) <= 0:
                    raise ValueError(row)
                if counts is not None and counts != row[2:4]:
                    raise ValueError((name, counts, row))
                counts = row[2:4]
                if "error" not in name and name != "malformed" and int(row[3]):
                    raise ValueError((name, row))
                writer.writerow([rep, name, target, seed, build, backend, mode, length, digest, *stamp, *row])
            stream.flush()
            if i % 50 == 0:
                print(i, rep, name, flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--cpu", type=int, default=2)
    parser.add_argument("--out", type=Path, default=BUILD / "observations")
    args = parser.parse_args()
    run(args.cpu, args.out)
