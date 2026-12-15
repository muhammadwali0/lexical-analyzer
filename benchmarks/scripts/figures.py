"""Produce vector plots from analyse.py outputs, with a README preview."""
import csv
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np

from corpus import SIZES
from study import ISOLATED

root = Path(sys.argv[1])
dest = root / "figures"
dest.mkdir(exist_ok=True)
plt.rcParams.update({"font.size": 9, "pdf.fonttype": 42, "axes.spines.top": False,
                     "axes.spines.right": False, "axes.axisbelow": True,
                     "legend.frameon": False, "axes.labelcolor": "#25384a"})
colours = ["#36454f", "#0072B2", "#D55E00", "#009E73", "#8B4880", "#946600"]
markers = "os^DvP"


def index(filename, extra):
    with (root / filename).open() as source:
        return {(r["dataset"], int(r["target"]), r["build"], r["backend"],
                 r["mode"], *(r[k] for k in extra)): r for r in csv.DictReader(source)}


stats = index("summary.csv", [])
effects = index("effects.csv", ["contrast"])


def save(fig, name):
    fig.savefig(dest / f"{name}.pdf", metadata={"CreationDate": None})
    if name == "throughput":
        fig.savefig(dest / f"{name}.png", dpi=300)
    plt.close(fig)


def series(ax, rows, position, label, colour, ratio=False):
    fields = ("speedup", "low", "high") if ratio else ("MB_s", "low_MB_s", "high_MB_s")
    mid, low, high = np.array([[float(r[k]) for k in fields] for r in rows]).T
    ax.errorbar(mid, position, xerr=[mid-low, high-mid], fmt=markers[colour],
                color=colours[colour], label=label, capsize=2, markersize=4, lw=1)


workloads = ["application", "mixed", "identifiers", "numbers", "operators",
             "strings", "comments", "adversarial", "malformed"]
backends = ["scalar", "dfa", "sse2", "avx2", "flex", "re2c"]
labels = ["Scalar", "DFA", "SSE2", "AVX2", "Flex", "re2c"]
fig, ax = plt.subplots(figsize=(7, 5.6), layout="constrained")
for i, backend in enumerate(backends):
    series(ax, [stats[name, 65536, "gcc", backend, "spans"] for name in workloads],
           np.arange(len(workloads)) + (i-2.5)*.135, labels[i], i)
ax.set_yticks(range(len(workloads)), workloads)
ax.invert_yaxis()
ax.set_xscale("log")
ax.set_xlabel("Median throughput (MB/s, log scale) · 95% round-bootstrap intervals")
ax.grid(axis="x", alpha=.25)
ax.legend(ncols=6, loc="lower center", bbox_to_anchor=(.43, 1), columnspacing=.8)
save(fig, "throughput")

for name, x, xlabel in [
    ("length", [1, 4, 8, 15, 16, 17, 31, 32, 33, 64, 128, 256], "Identifier length (bytes)"),
    ("application", SIZES[:7], "Target input (KiB)"),
    ("block", SIZES, "Target input (KiB)")]:
    fig, ax = plt.subplots(figsize=(3.35, 2.55), layout="constrained")
    ids = [0, 1, 2, 3] if name == "length" else [0, 1, 3]
    for i in ids:
        rows = [stats[f"id-{n}" if name == "length" else name,
                      65536 if name == "length" else n, "gcc", backends[i], "spans"] for n in x]
        mid, low, high = np.array([[float(r[k]) for k in ("MB_s", "low_MB_s", "high_MB_s")] for r in rows]).T
        ax.errorbar(np.arange(len(x)), mid, yerr=[mid-low, high-mid], color=colours[i],
                    label=labels[i], marker=markers[i], ms=3, lw=1, capsize=1.5)
    ax.set_xticks(range(len(x)), x if name == "length" else [str(n//1024) for n in x],
                  rotation=50, fontsize=7)
    ax.set_xlabel(xlabel + " · categorical")
    ax.set_ylabel("MB/s")
    ax.set_ylim(bottom=0)
    ax.legend(ncols=2, fontsize=7, columnspacing=.8)
    ax.grid(axis="y", alpha=.25)
    save(fig, name)

fig, axes = plt.subplots(1, 2, figsize=(7, 2.8), layout="constrained")
for ax, metric, title in zip(axes, ["cycles_B", "miss_pct"], ["Cycles per byte", "Branch misses (%)"]):
    for i in [0, 1, 3, 4, 5]:
        vals = [stats[w, 65536, "gcc", backends[i], "spans"][metric] for w in workloads]
        ax.scatter([float(v) if v else np.nan for v in vals], range(len(vals)),
                   color=colours[i], marker=markers[i], label=labels[i], s=15)
    ax.set_yticks(range(len(workloads)), workloads)
    ax.invert_yaxis()
    ax.set_xlabel(title)
    ax.set_xscale("log")
    ax.grid(axis="x", alpha=.25)
axes[1].tick_params(labelleft=False)
axes[0].legend(loc="lower left", bbox_to_anchor=(-.35, 1), ncols=5, columnspacing=1)
save(fig, "hardware")

fig, axes = plt.subplots(1, 2, figsize=(7, 2.8), layout="constrained")
modes = ["borrow", "spans", "copy", "exact", "heuristic", "owning", "arena"]
for ax, metric, label in zip(axes, ["calls", "peak_KiB"], ["Allocation calls", "Peak RSS (KiB)"]):
    for i, name in enumerate(["application", "identifiers", "operators"]):
        ax.scatter([float(stats[name, 65536, "gcc", "scalar", mode][metric]) for mode in modes],
                   np.arange(len(modes))+(i-1)*.16, marker=markers[i], color=colours[i], label=name, s=18)
    ax.set_yticks(range(len(modes)), modes)
    ax.invert_yaxis()
    if metric == "calls":
        ax.set_xscale("log")
    else:
        ax.set_xlim(left=0)
    ax.grid(axis="x", alpha=.25)
    ax.set_xlabel(label)
axes[1].tick_params(labelleft=False)
axes[0].legend(ncols=3, loc="lower left", bbox_to_anchor=(-.2, 1))
save(fig, "storage")

for plot, names in [("ablation", list(ISOLATED)), ("compiler", ["clang", "gcc23", "gccO2", "native"])]:
    fig, ax = plt.subplots(figsize=(3.35, 2.8), layout="constrained")
    if plot == "ablation":
        for i, workload in enumerate(["isolated", "application"]):
            rows = [effects[ISOLATED[k] if i == 0 else workload, 65536, "no"+k, "avx2", "spans", "build"] for k in names]
            series(ax, rows, np.arange(len(names))+(i-.5)*.22, workload, i, True)
        ax.set_xlabel("Byte-loop speed / full AVX2 speed")
    else:
        for i, backend in enumerate(["scalar", "dfa", "avx2"]):
            rows = [effects["application", 65536, k, backend, "spans", "build"] for k in names]
            series(ax, rows, np.arange(len(names))+(i-1)*.22, backend, i, True)
        ax.set_xlabel("Speed relative to GCC O3 C++2c")
    ax.set_yticks(range(len(names)), names)
    ax.invert_yaxis()
    ax.axvline(1, color="#777777", ls="--", lw=.8)
    ax.set_xlim(left=0)
    ax.legend(loc="lower center", bbox_to_anchor=(.46, 1), ncols=3, fontsize=7, columnspacing=.6)
    save(fig, plot)

fig, ax = plt.subplots(figsize=(3.35, 2.8), layout="constrained")
for i, backend in enumerate(["dfa", "sse2", "avx2"]):
    rows = [effects[name, 65536, "gcc", backend, "spans", "backend"] for name in workloads]
    series(ax, rows, np.arange(len(rows))+(i-1)*.22, backend, i, True)
ax.set_yticks(range(len(workloads)), workloads, fontsize=7)
ax.invert_yaxis()
ax.axvline(1, color="#777777", ls="--", lw=.8)
ax.set_xscale("log")
ax.set_xlabel("Speed relative to scalar (log scale)")
ax.legend(loc="lower center", bbox_to_anchor=(.42, 1), ncols=3, fontsize=7, columnspacing=.5)
save(fig, "speedup")

# All blocks contribute equally to each round through per-case normalisation.
with (root / "trials.csv").open() as stream:
    trials = list(csv.DictReader(stream))
fig, axes = plt.subplots(2, 1, figsize=(7, 3.45), layout="constrained", sharex=True)
for i in range(5):
    data = [r for r in trials if int(r["round"]) == i]
    relative = []
    for r in data:
        key = (r["dataset"], int(r["target"]), r["build"], r["backend"], r["mode"])
        relative.append(float(r["size"])/float(r["seconds"])/1e6/float(stats[key]["MB_s"]))
    axes[0].boxplot([relative], positions=[i+1], widths=.55, whis=(5, 95),
                    flierprops={"markersize": 1.3, "alpha": .3},
                    medianprops={"color": colours[2], "linewidth": 1.5})
    temp = [float(r["temp_mC"])/1000 for r in data if r["temp_mC"]]
    if temp:
        axes[1].boxplot([temp], positions=[i+1], widths=.55, whis=(5, 95),
                        flierprops={"markersize": 1.3, "alpha": .3},
                        medianprops={"color": colours[1], "linewidth": 1.5})
axes[0].set_yscale("log")
axes[0].set_ylabel("Relative rate\n(log scale)")
axes[1].set_ylabel("Package (°C)")
axes[1].set_xlabel("Randomised round")
for ax in axes:
    ax.grid(axis="y", alpha=.25)
save(fig, "variability")
