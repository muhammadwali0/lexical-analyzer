"""Summarize raw trials and plot the common 64 KiB scale."""
import csv
from collections import defaultdict
from pathlib import Path
from statistics import median, quantiles

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

out = Path("benchmarks/results")
groups = defaultdict(list)
with (out / "raw.csv").open() as stream:
    for row in csv.DictReader(stream):
        groups[row["dataset"], int(row["bytes"]), row["backend"], row["mode"]].append(row)

results = {}
with (out / "summary.csv").open("w") as stream:
    writer = csv.writer(stream, lineterminator="\n")
    metrics = list(row)[5:]
    writer.writerow(["dataset", "bytes", "backend", "mode", *metrics, "MB_s_IQR"])
    for key, trials in sorted(groups.items()):
        if sorted(int(t["trial"]) for t in trials) != list(range(7)):
            raise ValueError(key)
        stats = {}
        for metric in metrics:
            values = [float(t[metric]) for t in trials if t[metric]]
            stats[metric] = median(values) if len(values) == len(trials) else ""
        low, _, high = quantiles([float(t["MB_s"]) for t in trials], method="inclusive")
        writer.writerow([*key, *stats.values(), round(high-low, 5)])
        if 65536 <= key[1] < 100000:
            results[key[0], key[2], key[3]] = stats["MB_s"], low, high

labels = "mixed identifiers numbers operators comments strings malformed adversarial".split()
for mode in ["count", "spans"]:
    fig, ax = plt.subplots(figsize=(10, 5.5), layout="constrained")
    for i, backend in enumerate("scalar dfa simd flex re2c".split()):
        for j, label in enumerate(labels):
            mid, low, high = results[label, backend, mode]
            ax.errorbar(mid, j+(i-2)*0.15, xerr=[[mid-low], [high-mid]],
                        fmt="o", color=f"C{i}", capsize=2, markersize=5,
                        label=backend if j == 0 else None)
    ax.set_yticks(range(len(labels)), labels)
    ax.invert_yaxis()
    ax.set_xscale("log")
    ax.set_xlabel("Median MB/s (log scale) · whiskers show the middle 50% of seven trials")
    ax.set_title(f"MiniLang • {mode} mode • 64 KiB target", loc="left", weight="bold")
    ax.grid(axis="x", alpha=.2)
    ax.legend(ncols=5, loc="lower center", bbox_to_anchor=(.5, 1.08), frameon=False)
    fig.savefig(out / f"{mode}.png", dpi=160)
