#!/usr/bin/env python3
"""Generate RouteOpt plots from actual benchmark CSV files."""

from __future__ import annotations

import argparse
import math
import sys
from collections import defaultdict
from pathlib import Path
from typing import Dict, List, Optional, Sequence, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
from routeopt_util import ROOT, read_csv


def parse_float(value: Optional[str]) -> Optional[float]:
    if value is None:
        return None
    text = str(value).strip()
    if not text:
        return None
    try:
        number = float(text)
    except ValueError:
        return None
    if not math.isfinite(number):
        return None
    return number


def successful(rows: List[Dict[str, str]]) -> List[Dict[str, str]]:
    return [row for row in rows if row.get("status") == "success"]


def grouped_xy(rows: List[Dict[str, str]], y_field: str) -> Dict[Tuple[str, str], Dict[int, List[float]]]:
    grouped: Dict[Tuple[str, str], Dict[int, List[float]]] = defaultdict(lambda: defaultdict(list))
    for row in rows:
        y = parse_float(row.get(y_field))
        n = parse_float(row.get("n"))
        if y is None or n is None:
            continue
        grouped[(row.get("algorithm", ""), row.get("instance_family", ""))][int(n)].append(y)
    return grouped


def maybe_log_scale(values: Sequence[float]) -> bool:
    positive = [v for v in values if v > 0]
    if len(positive) < 2:
        return False
    return max(positive) / min(positive) >= 50.0


def plot_metric(plt, grouped, title: str, ylabel: str, output: Path, log_y: bool = False) -> bool:
    if not grouped:
        return False
    fig, ax = plt.subplots(figsize=(9, 5.5))
    plotted = False
    all_y: List[float] = []
    for (algorithm, family), series in sorted(grouped.items()):
        xs = sorted(series)
        ys = []
        yerr = []
        for n in xs:
            values = series[n]
            mean = sum(values) / len(values)
            ys.append(mean)
            if len(values) > 1:
                var = sum((v - mean) ** 2 for v in values) / (len(values) - 1)
                yerr.append(var ** 0.5)
            else:
                yerr.append(0.0)
            all_y.extend(values)
        ax.errorbar(xs, ys, yerr=yerr, marker="o", capsize=3, label=f"{algorithm} / {family}")
        plotted = True
    if not plotted:
        plt.close(fig)
        return False
    ax.set_title(title)
    ax.set_xlabel("Number of locations n")
    ax.set_ylabel(ylabel)
    ax.grid(True, which="both", linestyle="--", alpha=0.4)
    ax.legend(fontsize=8)
    if log_y and maybe_log_scale(all_y):
        ax.set_yscale("log")
    fig.tight_layout()
    output.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output, dpi=140)
    plt.close(fig)
    return True


def latest_run_id() -> Optional[str]:
    raw = ROOT / "results" / "raw"
    if not raw.is_dir():
        return None
    runs = sorted(p.name for p in raw.iterdir() if p.is_dir() and p.name.startswith("run_"))
    return runs[-1] if runs else None


def main() -> int:
    parser = argparse.ArgumentParser(description="Plot RouteOpt benchmark results")
    parser.add_argument("--run-id", default=None)
    parser.add_argument("--input", default=None)
    args = parser.parse_args()

    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("matplotlib is required. Install with: python3 -m venv .venv && .venv/bin/pip install -r requirements.txt")
        return 1

    run_id = args.run_id or latest_run_id()
    csv_path = Path(args.input) if args.input else (
        ROOT / "results" / "raw" / run_id / "benchmark_runs.csv" if run_id else None
    )
    if csv_path is None or not csv_path.is_file():
        print("No benchmark CSV found. No plots were generated.")
        return 0

    rows = read_csv(csv_path)
    out_dir = ROOT / "results" / "plots" / (run_id or csv_path.parent.name)
    ok_rows = successful(rows)
    if not rows:
        print(f"{csv_path} contains headers only. No benchmark results to plot.")
        out_dir.mkdir(parents=True, exist_ok=True)
        (out_dir / "README.txt").write_text(
            "No plots were generated because the benchmark CSV contains no measured rows.\n",
            encoding="utf-8",
        )
        return 0
    if not ok_rows:
        print("Benchmark CSV contains no successful measured runs. Failed runs are not plotted as zero.")
        out_dir.mkdir(parents=True, exist_ok=True)
        (out_dir / "README.txt").write_text(
            "No plots were generated because there were no successful measured runs.\n",
            encoding="utf-8",
        )
        return 0

    plots = [
        ("runtime_vs_n.png", grouped_xy(ok_rows, "runtime_ms"), "Runtime vs instance size", "Runtime (ms)", True),
        ("memory_vs_n.png", grouped_xy(ok_rows, "memory_bytes"), "Peak process RSS vs instance size", "Memory (bytes)", True),
        ("tour_cost.png", grouped_xy(ok_rows, "tour_cost"), "Tour cost comparison", "Tour cost", False),
        ("approximation_ratio.png", grouped_xy(ok_rows, "approximation_ratio"), "Approximation ratio vs n", "Tour cost / OPT", False),
        ("optimality_gap.png", grouped_xy(ok_rows, "optimality_gap_percent"), "Optimality gap vs n", "Gap (%)", False),
        ("scalability.png", grouped_xy(ok_rows, "runtime_ms"), "Algorithm scalability comparison", "Runtime (ms)", True),
    ]

    written = 0
    for filename, grouped, title, ylabel, log_y in plots:
        if plot_metric(plt, grouped, title, ylabel, out_dir / filename, log_y=log_y):
            written += 1
            print(f"Wrote {out_dir / filename}")
        else:
            print(f"Skipped {filename}: no available values")

    # Separate metric and non-metric tour-cost plots when both exist.
    metric_rows = [row for row in ok_rows if row.get("metric_status") == "metric_by_construction"]
    nonmetric_rows = [row for row in ok_rows if row.get("metric_status") != "metric_by_construction"]
    if metric_rows:
        plot_metric(plt, grouped_xy(metric_rows, "tour_cost"),
                    "Tour cost on metric instances", "Tour cost",
                    out_dir / "tour_cost_metric.png")
        written += 1
    if nonmetric_rows:
        plot_metric(plt, grouped_xy(nonmetric_rows, "tour_cost"),
                    "Tour cost on non-metric instances", "Tour cost",
                    out_dir / "tour_cost_non_metric.png")
        written += 1

    if written == 0:
        print("No plots were generated from the available values.")
    else:
        print(f"Generated plots in {out_dir}")
    return 0


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    raise SystemExit(main())
