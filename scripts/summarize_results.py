#!/usr/bin/env python3
"""Aggregate raw RouteOpt benchmark rows into summary tables."""

from __future__ import annotations

import argparse
import csv
import math
import statistics
import sys
from collections import defaultdict
from pathlib import Path
from typing import Any, Dict, Iterable, List, Optional, Sequence, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
from routeopt_util import ROOT, read_csv, write_csv, write_json


SUMMARY_FIELDS = [
    "run_id",
    "algorithm",
    "instance_family",
    "metric_status",
    "n",
    "successful_runs",
    "timeout_count",
    "memory_limit_count",
    "invalid_input_count",
    "error_count",
    "median_runtime_ms",
    "min_runtime_ms",
    "max_runtime_ms",
    "mean_runtime_ms",
    "stddev_runtime_ms",
    "median_memory_bytes",
    "median_tour_cost",
    "median_approximation_ratio",
    "median_optimality_gap_percent",
]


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


def median(values: Sequence[float]) -> Optional[float]:
    if not values:
        return None
    return float(statistics.median(values))


def mean(values: Sequence[float]) -> Optional[float]:
    if not values:
        return None
    return float(statistics.fmean(values))


def stdev(values: Sequence[float]) -> Optional[float]:
    if len(values) < 2:
        return 0.0 if values else None
    return float(statistics.stdev(values))


def summarize_rows(rows: List[Dict[str, str]], run_id: str) -> List[Dict[str, Any]]:
    groups: Dict[Tuple[str, str, str, str], List[Dict[str, str]]] = defaultdict(list)
    for row in rows:
        key = (
            row.get("algorithm", ""),
            row.get("instance_family", ""),
            row.get("metric_status", ""),
            row.get("n", ""),
        )
        groups[key].append(row)

    summary = []
    for (algorithm, family, metric_status, n), items in sorted(groups.items(), key=lambda kv: (kv[0][1], int(kv[0][3] or 0), kv[0][0])):
        success = [row for row in items if row.get("status") == "success"]
        runtimes = [v for v in (parse_float(row.get("runtime_ms")) for row in success) if v is not None]
        memories = [v for v in (parse_float(row.get("memory_bytes")) for row in success) if v is not None]
        costs = [v for v in (parse_float(row.get("tour_cost")) for row in success) if v is not None]
        ratios = [v for v in (parse_float(row.get("approximation_ratio")) for row in success) if v is not None]
        gaps = [v for v in (parse_float(row.get("optimality_gap_percent")) for row in success) if v is not None]
        summary.append(
            {
                "run_id": run_id,
                "algorithm": algorithm,
                "instance_family": family,
                "metric_status": metric_status,
                "n": n,
                "successful_runs": len(success),
                "timeout_count": sum(1 for row in items if row.get("status") == "timeout"),
                "memory_limit_count": sum(1 for row in items if row.get("status") == "memory_limit"),
                "invalid_input_count": sum(1 for row in items if row.get("status") == "invalid_input"),
                "error_count": sum(1 for row in items if row.get("status") == "error"),
                "median_runtime_ms": median(runtimes),
                "min_runtime_ms": min(runtimes) if runtimes else None,
                "max_runtime_ms": max(runtimes) if runtimes else None,
                "mean_runtime_ms": mean(runtimes),
                "stddev_runtime_ms": stdev(runtimes),
                "median_memory_bytes": median(memories),
                "median_tour_cost": median(costs),
                "median_approximation_ratio": median(ratios),
                "median_optimality_gap_percent": median(gaps),
            }
        )
    return summary


def write_markdown_table(path: Path, rows: List[Dict[str, Any]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    headers = [
        "algorithm",
        "family",
        "n",
        "success",
        "timeouts",
        "errors",
        "median_runtime_ms",
        "median_memory_bytes",
        "median_tour_cost",
        "median_approx_ratio",
        "median_gap_percent",
    ]
    lines = [
        "# Benchmark summary",
        "",
        "Statistics are computed from successful measured runs only. Unsuccessful executions are counted separately.",
        "",
        "| " + " | ".join(headers) + " |",
        "| " + " | ".join(["---"] * len(headers)) + " |",
    ]
    if not rows:
        lines.append("|  |  |  |  |  |  |  |  |  |  |  |")
        lines.append("")
        lines.append("No summary rows were produced.")
    for row in rows:
        def fmt(value: Any) -> str:
            if value is None or value == "":
                return ""
            if isinstance(value, float):
                return f"{value:.6g}"
            return str(value)

        lines.append(
            "| "
            + " | ".join(
                [
                    fmt(row.get("algorithm")),
                    fmt(row.get("instance_family")),
                    fmt(row.get("n")),
                    fmt(row.get("successful_runs")),
                    fmt(row.get("timeout_count")),
                    fmt(row.get("error_count")),
                    fmt(row.get("median_runtime_ms")),
                    fmt(row.get("median_memory_bytes")),
                    fmt(row.get("median_tour_cost")),
                    fmt(row.get("median_approximation_ratio")),
                    fmt(row.get("median_optimality_gap_percent")),
                ]
            )
            + " |"
        )
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def latest_run_id() -> Optional[str]:
    raw = ROOT / "results" / "raw"
    if not raw.is_dir():
        return None
    runs = sorted(p.name for p in raw.iterdir() if p.is_dir() and p.name.startswith("run_"))
    return runs[-1] if runs else None


def main() -> int:
    parser = argparse.ArgumentParser(description="Summarize RouteOpt benchmark results")
    parser.add_argument("--run-id", default=None)
    parser.add_argument("--input", default=None, help="Path to benchmark_runs.csv")
    args = parser.parse_args()

    run_id = args.run_id or latest_run_id()
    if args.input:
        csv_path = Path(args.input)
        run_id = run_id or csv_path.parent.name
    elif run_id:
        csv_path = ROOT / "results" / "raw" / run_id / "benchmark_runs.csv"
    else:
        print("No benchmark run found. Nothing to summarize.")
        return 0

    if not csv_path.is_file():
        print(f"Raw benchmark file not found: {csv_path}")
        return 1

    rows = read_csv(csv_path)
    processed_dir = ROOT / "results" / "processed" / (run_id or "unknown")
    if not rows:
        print(f"{csv_path} contains headers only. Writing empty summary templates.")
        write_csv(processed_dir / "benchmark_summary.csv", SUMMARY_FIELDS, [])
        write_markdown_table(processed_dir / "benchmark_summary.md", [])
        write_json(processed_dir / "summary_manifest.json", {"schema_version": "1.0", "run_id": run_id, "rows": 0})
        return 0

    summary = summarize_rows(rows, run_id or "")
    write_csv(processed_dir / "benchmark_summary.csv", SUMMARY_FIELDS, summary)
    write_markdown_table(processed_dir / "benchmark_summary.md", summary)
    write_json(
        processed_dir / "summary_manifest.json",
        {
            "schema_version": "1.0",
            "run_id": run_id,
            "source_csv": str(csv_path),
            "group_count": len(summary),
            "notes": "Statistics use successful measured runs only.",
        },
    )
    print(f"Wrote {processed_dir / 'benchmark_summary.csv'} ({len(summary)} groups)")
    return 0


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    raise SystemExit(main())
