"""Summarise a complete study directory without discarding observations."""
import csv
import sys
import hashlib
from corpus import generate
from collections import defaultdict
from pathlib import Path

import numpy as np

from study import blocks, FIELDS


def read_trials(directory):
    observations = defaultdict(dict)
    with (directory / "trials.csv").open() as file:
        reader = csv.DictReader(file)
        for rep, name, target, seed, variants in blocks():
            data=generate(name,target,seed)
            digest=hashlib.sha256(data).hexdigest()
            length=len(data)
            del data
            for build, backend, mode in variants:
                row = next(reader)
                if row["sha256"] != digest or int(row["size"]) != length:
                    raise ValueError(("incorrect input",name,seed))
                key = (name, target, build, backend, mode)
                actual = (row["dataset"], int(row["target"]), row["build"], row["backend"], row["mode"])
                if actual != key or int(row["round"]) != rep or int(row["seed"]) != seed:
                    raise ValueError((actual, key, rep, seed))
                for field in FIELDS + ["size", "freq_kHz", "temp_mC", "load1", "timestamp"]:
                    row[field] = float(row[field]) if row[field] else np.nan
                row["MB_s"] = row["size"] / row["seconds"] / 1e6
                row["tokens_s"] = row["tokens"] / row["seconds"]
                row["branches_B"] = row["branches"] / row["size"]
                row["misses_B"] = row["misses"] / row["size"]
                row["miss_pct"] = 100 * row["misses"] / row["branches"] if row["branches"] else np.nan
                row["first_ratio"] = row["first_seconds"] / row["seconds"]
                observations[key][rep, seed] = row
        if next(reader, None):
            raise ValueError("Extra trials")
    return observations


def controls(key):
    name, target, build, backend, mode = key
    if mode == "copy_only":
        return
    if build.startswith("no") or build in ("compact", "clang", "gcc23", "gccO2", "native"):
        yield "build", (name, target, "gcc", backend, mode)
    elif build == "baseline":
        yield "revision", (name, target, "gcc", backend, mode)
    elif mode == "arena":
        yield "allocator", (name, target, build, backend, "owning")
    elif mode not in ("count", "spans", "borrow"):
        yield "storage", (name, target, build, backend, "spans")
    elif backend != "scalar":
        yield "backend", (name, target, build, "scalar", mode)
        if backend == "avx2":
            yield "width", (name, target, build, "sse2", mode)
            yield "versus_dfa", (name, target, build, "dfa", mode)
        if backend == "auto":
            yield "dispatch", (name, target, build, "avx2", mode)
    elif mode in ("borrow", "count"):
        yield "storage", (name, target, build, backend, "spans")


def analyse(directory):
    records = read_trials(directory)
    rng = np.random.default_rng(20261215)
    draws = rng.integers(0, 5, (10000, 5))
    keys = ["dataset", "target", "build", "backend", "mode"]
    metrics = FIELDS + ["MB_s", "tokens_s", "branches_B", "misses_B", "miss_pct",
                        "first_ratio", "temp_mC", "freq_kHz", "load1"]
    with (directory / "summary.csv").open("w") as summary, (directory / "effects.csv").open("w") as effects:
        stats = csv.writer(summary, lineterminator="\n")
        ratios = csv.writer(effects, lineterminator="\n")
        stats.writerow(keys + metrics + ["n", "mean_MB_s", "sd_MB_s", "iqr_MB_s", "mad_MB_s",
                                        "cv", "late_early", "low_MB_s", "high_MB_s"])
        ratios.writerow(keys + ["contrast", "control_build", "control_backend", "control_mode",
                                "n", "speedup", "low", "high", "late_early"])
        for key, rows in sorted(records.items()):
            order = sorted(rows)
            values = {field: np.array([rows[i][field] for i in order]) for field in metrics}
            def estimate(x):
                rounds = x.reshape(5, 3)
                bootstrap = np.median(rounds[draws], axis=(1, 2))
                return [np.median(rounds[-2:]) / np.median(rounds[:2]),
                        *np.quantile(bootstrap, [.025, .975])]
            x = values["MB_s"]
            medians = [np.median(v) if np.isfinite(v).all() else "" for v in values.values()]
            stats.writerow([*key, *medians, len(x), x.mean(), x.std(ddof=1),
                            np.ptp(np.quantile(x, [.25, .75])), np.median(abs(x - np.median(x))),
                            x.std(ddof=1) / x.mean(), *estimate(x)])
            for label, control in controls(key):
                if control not in records:
                    continue
                paired = records[control]
                if any(rows[i]["sha256"] != paired[i]["sha256"] for i in order):
                    raise ValueError("Unpaired input")
                ratio = np.array([paired[i]["seconds"] / rows[i]["seconds"] for i in order])
                drift, low, high = estimate(ratio)
                ratios.writerow([*key, label, *control[2:], len(x), np.median(ratio), low, high, drift])


if __name__ == "__main__":
    analyse(Path(sys.argv[1]))
