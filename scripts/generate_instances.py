#!/usr/bin/env python3
"""Generate deterministic RouteOpt TSP instances and a dataset manifest."""

from __future__ import annotations

import argparse
import csv
import json
import subprocess
import sys
from pathlib import Path
from typing import Any, Dict, List

sys.path.insert(0, str(Path(__file__).resolve().parent))
from routeopt_util import ROOT, find_binary, load_json, write_json


MANIFEST_FIELDS = [
    "instance_id",
    "family",
    "n",
    "seed",
    "metric_status",
    "relative_dir",
    "matrix_file",
    "instance_file",
]


def generate_one(binary: Path, family: str, n: int, seed: int, output_dir: Path,
                 extra: Dict[str, Any]) -> Dict[str, Any]:
    output_dir.mkdir(parents=True, exist_ok=True)
    cmd = [
        str(binary),
        "generate",
        "--family", family,
        "--n", str(n),
        "--seed", str(seed),
        "--output", str(output_dir),
    ]
    if "square_size" in extra:
        cmd.extend(["--square-size", str(extra["square_size"])])
    completed = subprocess.run(cmd, check=False, capture_output=True, text=True)
    if completed.returncode != 0:
        raise RuntimeError(
            f"generation failed for {family} n={n} seed={seed}: {completed.stderr or completed.stdout}"
        )
    meta_path = output_dir / "instance.json"
    with meta_path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def write_manifest(path: Path, rows: List[Dict[str, Any]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=MANIFEST_FIELDS)
        writer.writeheader()
        for row in rows:
            writer.writerow(row)


def main() -> int:
    parser = argparse.ArgumentParser(description="Generate RouteOpt datasets")
    parser.add_argument("--config", help="Experiment or generator JSON config")
    parser.add_argument("--family", action="append", dest="families")
    parser.add_argument("--n", action="append", dest="sizes", type=int)
    parser.add_argument("--seed", action="append", dest="seeds", type=int)
    parser.add_argument("--output-root", default=str(ROOT / "datasets" / "generated"))
    args = parser.parse_args()

    families = args.families
    sizes = args.sizes
    seeds = args.seeds
    extra: Dict[str, Any] = {}

    if args.config:
        config = load_json(Path(args.config))
        families = families or config.get("families")
        sizes = sizes or config.get("sizes")
        seeds = seeds or config.get("seeds")
        extra = config.get("generator", {})

    families = families or [
        "uniform_metric",
        "engineered_non_metric",
    ]
    supported = {"uniform_metric", "engineered_non_metric"}
    unknown = [family for family in families if family not in supported]
    if unknown:
        raise SystemExit(f"unsupported families: {', '.join(unknown)}")
    sizes = sizes or [5, 8, 10, 12, 15, 20, 25, 50, 100, 250, 500]
    seeds = seeds or [1, 2, 3]

    binary = find_binary()
    output_root = Path(args.output_root)
    rows: List[Dict[str, Any]] = []

    for family in families:
        for n in sizes:
            if family == "engineered_non_metric" and n < 3:
                print(f"Skipping {family} n={n}: triangle violation requires n>=3")
                continue
            for seed in seeds:
                relative = Path(family) / f"n_{n}" / f"seed_{seed}"
                target = output_root / relative
                meta = generate_one(binary, family, n, seed, target, extra)
                rows.append(
                    {
                        "instance_id": meta["instance_id"],
                        "family": family,
                        "n": n,
                        "seed": seed,
                        "metric_status": meta["metric_status"],
                        "relative_dir": str(relative).replace("\\", "/"),
                        "matrix_file": str((relative / "matrix.csv")).replace("\\", "/"),
                        "instance_file": str((relative / "instance.json")).replace("\\", "/"),
                    }
                )
                print(f"generated {meta['instance_id']} -> {target}")

    manifest_path = output_root / "manifest.csv"
    write_manifest(manifest_path, rows)
    write_json(
        output_root / "manifest.json",
        {
            "schema_version": "1.0",
            "count": len(rows),
            "instances": rows,
        },
    )
    print(f"Wrote {manifest_path} ({len(rows)} instances)")
    return 0


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    raise SystemExit(main())
