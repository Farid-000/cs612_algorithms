#!/usr/bin/env python3
"""Run reproducible RouteOpt benchmark campaigns."""

from __future__ import annotations

import argparse
import json
import math
import os
import random
import subprocess
import sys
import tempfile
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
from collect_environment import collect as collect_environment
from generate_instances import generate_one, write_manifest
from routeopt_util import (
    ROOT,
    find_binary,
    git_commit_hash,
    load_json,
    load_matrix,
    validate_tour,
    which_gnu_time,
    write_csv,
    write_json,
)


RAW_FIELDS = [
    "run_id",
    "timestamp_utc",
    "algorithm",
    "instance_id",
    "instance_family",
    "metric_status",
    "n",
    "seed",
    "repetition",
    "run_order",
    "runtime_ms",
    "memory_bytes",
    "memory_measurement_method",
    "measurement_scope",
    "tour_cost",
    "optimal_cost",
    "reference_method",
    "lower_bound",
    "lower_bound_method",
    "approximation_ratio",
    "optimality_gap_percent",
    "status",
    "validation_ok",
    "compiler",
    "build_type",
    "environment_file",
    "error_message",
]


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def utc_run_id() -> str:
    return datetime.now(timezone.utc).strftime("run_%Y%m%dT%H%M%SZ")


def parse_solve_json(stdout: str) -> Dict[str, Any]:
    text = stdout.strip()
    if not text:
        raise ValueError("empty solver output")
    return json.loads(text)


def measure_process(cmd: List[str], timeout_s: float) -> Dict[str, Any]:
    gnu_time = which_gnu_time()
    memory_bytes = None
    memory_method = "unavailable"
    timed_out = False
    returncode = None
    stdout = ""
    stderr = ""

    with tempfile.TemporaryDirectory(prefix="routeopt_measure_") as tmp:
        time_path = Path(tmp) / "time.txt"
        wrapped = cmd
        if gnu_time:
            wrapped = [gnu_time, "-f", "%M", "-o", str(time_path), *cmd]
            memory_method = "gnu_time_peak_rss_kb"
        try:
            completed = subprocess.run(
                wrapped,
                check=False,
                capture_output=True,
                text=True,
                timeout=timeout_s if timeout_s and timeout_s > 0 else None,
            )
            returncode = completed.returncode
            stdout = completed.stdout
            stderr = completed.stderr
        except subprocess.TimeoutExpired as exc:
            timed_out = True
            stdout = exc.stdout.decode("utf-8", errors="replace") if isinstance(exc.stdout, bytes) else (exc.stdout or "")
            stderr = exc.stderr.decode("utf-8", errors="replace") if isinstance(exc.stderr, bytes) else (exc.stderr or "")
        if gnu_time and time_path.is_file():
            raw = time_path.read_text(encoding="utf-8", errors="replace").strip().splitlines()
            if raw:
                try:
                    memory_bytes = int(raw[-1].strip()) * 1024
                except ValueError:
                    memory_bytes = None

    return {
        "timed_out": timed_out,
        "returncode": returncode,
        "stdout": stdout,
        "stderr": stderr,
        "memory_bytes": memory_bytes,
        "memory_measurement_method": memory_method,
        "measurement_scope": "process_peak_rss_includes_matrix_io_and_runtime_overhead",
    }


def solve_once(binary: Path, algorithm: str, matrix_path: Path, timeout_ms: int,
               memory_budget: int, tolerance: float, python_timeout_s: float) -> Dict[str, Any]:
    cmd = [
        str(binary),
        "solve",
        "--algorithm", algorithm,
        "--input", str(matrix_path),
        "--timeout-ms", str(timeout_ms),
        "--memory-budget-bytes", str(memory_budget),
        "--tolerance", str(tolerance),
    ]
    measured = measure_process(cmd, python_timeout_s)
    payload: Dict[str, Any] = {
        "status": "error",
        "runtime_ms": None,
        "tour": None,
        "tour_cost": None,
        "validation_ok": False,
        "error_message": None,
        "memory_bytes": measured["memory_bytes"],
        "memory_measurement_method": measured["memory_measurement_method"],
        "measurement_scope": measured["measurement_scope"],
    }
    if measured["timed_out"]:
        payload["status"] = "timeout"
        payload["error_message"] = "process exceeded the configured timeout"
        return payload

    try:
        result = parse_solve_json(measured["stdout"])
    except (ValueError, json.JSONDecodeError) as exc:
        payload["status"] = "error"
        payload["error_message"] = f"failed to parse solver JSON: {exc}; stderr={measured['stderr'][:400]}"
        return payload

    payload["status"] = result.get("status") or "error"
    payload["runtime_ms"] = result.get("algorithm_runtime_ms")
    payload["tour"] = result.get("tour")
    payload["tour_cost"] = result.get("tour_cost")
    payload["error_message"] = None if payload["status"] == "success" else (result.get("message") or measured["stderr"])
    payload["solver_validation_ok"] = bool(result.get("validation_ok"))
    return payload


def compute_reference(binary: Path, matrix_path: Path, n: int, limits: Dict[str, Any],
                      memory_budget: int, tolerance: float) -> Dict[str, Any]:
    """Compute an exact reference separately from measured benchmark executions."""
    reference = {"optimal_cost": None, "reference_method": None, "tour": None}
    candidates: List[Tuple[str, int]] = []
    bf_limit = int(limits.get("brute_force", {}).get("max_n", 10))
    hk_limit = int(limits.get("held_karp", {}).get("max_n", 18))
    if n <= bf_limit:
        candidates.append(("brute_force", int(limits.get("brute_force", {}).get("timeout_ms", 30000))))
    elif n <= hk_limit:
        candidates.append(("held_karp", int(limits.get("held_karp", {}).get("timeout_ms", 30000))))

    for algorithm, timeout_ms in candidates:
        python_timeout = max(5.0, timeout_ms / 1000.0 + 2.0)
        result = solve_once(binary, algorithm, matrix_path, timeout_ms, memory_budget, tolerance, python_timeout)
        if result["status"] == "success" and result["tour_cost"] is not None:
            reference["optimal_cost"] = float(result["tour_cost"])
            reference["reference_method"] = algorithm
            reference["tour"] = result["tour"]
            return reference
    return reference


def ratio_and_gap(cost: Optional[float], optimal: Optional[float], tolerance: float) -> Tuple[Optional[float], Optional[float]]:
    if cost is None or optimal is None:
        return None, None
    if not math.isfinite(cost) or not math.isfinite(optimal):
        return None, None
    if abs(optimal) <= tolerance:
        if abs(cost) <= tolerance:
            return 1.0, 0.0
        return None, None
    return cost / optimal, 100.0 * (cost - optimal) / optimal


def ensure_instances(binary: Path, config: Dict[str, Any], dataset_root: Path) -> List[Dict[str, Any]]:
    families = config["families"]
    sizes = config["sizes"]
    seeds = config["seeds"]
    extra = config.get("generator", {})
    rows = []
    for family in families:
        for n in sizes:
            if family == "engineered_non_metric" and int(n) < 3:
                continue
            for seed in seeds:
                relative = Path(family) / f"n_{n}" / f"seed_{seed}"
                target = dataset_root / relative
                matrix_path = target / "matrix.csv"
                meta_path = target / "instance.json"
                if not matrix_path.is_file() or not meta_path.is_file():
                    meta = generate_one(binary, family, int(n), int(seed), target, extra)
                else:
                    meta = load_json(meta_path)
                rows.append(
                    {
                        "instance_id": meta["instance_id"],
                        "family": family,
                        "n": int(n),
                        "seed": int(seed),
                        "metric_status": meta["metric_status"],
                        "relative_dir": str(relative).replace("\\", "/"),
                        "matrix_file": str(relative / "matrix.csv").replace("\\", "/"),
                        "instance_file": str(relative / "instance.json").replace("\\", "/"),
                        "abs_matrix": str(matrix_path),
                    }
                )
    write_manifest(dataset_root / "manifest.csv", [
        {k: row[k] for k in [
            "instance_id", "family", "n", "seed", "metric_status",
            "relative_dir", "matrix_file", "instance_file"
        ]}
        for row in rows
    ])
    return rows


def append_jsonl(path: Path, record: Dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("a", encoding="utf-8") as handle:
        handle.write(json.dumps(record, ensure_ascii=True) + "\n")


def json_ready(row: Dict[str, Any]) -> Dict[str, Any]:
    out = {}
    for key, value in row.items():
        if value == "":
            out[key] = None
        else:
            out[key] = value
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description="Run RouteOpt experiments")
    parser.add_argument("--config", default=str(ROOT / "configs" / "smoke_experiments.json"))
    parser.add_argument("--run-id", default=None)
    args = parser.parse_args()

    config_path = Path(args.config)
    config = load_json(config_path)
    binary = find_binary()
    run_id = args.run_id or config.get("run_id") or utc_run_id()
    raw_dir = ROOT / "results" / "raw" / run_id
    raw_dir.mkdir(parents=True, exist_ok=True)

    started = utc_now()
    env_payload = collect_environment()
    env_path = raw_dir / "environment.json"
    write_json(env_path, env_payload)
    write_json(ROOT / "results" / "raw" / "environment.json", env_payload)

    info = subprocess.run([str(binary), "info"], check=False, capture_output=True, text=True)
    try:
        build_info = json.loads(info.stdout)
    except json.JSONDecodeError:
        build_info = {}

    dataset_root = ROOT / config.get("dataset_root", "datasets/generated")
    instances = ensure_instances(binary, config, dataset_root)

    algorithms = config.get("algorithms", [
        "brute_force", "held_karp", "mst_double_tree", "nearest_neighbor"
    ])
    limits = config.get("algorithm_limits", {})
    repetitions = int(config.get("repetitions", 5))
    warmup = int(config.get("warmup", 1))
    order_seed = int(config.get("order_seed", 12345))
    tolerance = float(config.get("tolerance", 1e-9))
    memory_budget = int(config.get("held_karp_memory_budget_bytes", 1 << 30))
    default_timeout_ms = int(config.get("default_timeout_ms", 10000))

    config_used = dict(config)
    config_used.update(
        {
            "schema_version": "1.0",
            "run_id": run_id,
            "config_path": str(config_path),
            "repetitions": repetitions,
            "warmup": warmup,
            "order_seed": order_seed,
            "tolerance": tolerance,
            "measurement": {
                "runtime": "std::chrono::steady_clock around algorithm execution only",
                "memory": "fresh process peak RSS via GNU /usr/bin/time %M when available",
                "memory_scope": "process_peak_rss_includes_matrix_io_and_runtime_overhead",
                "missing_values": "empty CSV cells; never replaced by zero",
            },
            "compiler": build_info.get("compiler"),
            "compiler_version": build_info.get("compiler_version"),
            "build_type": build_info.get("build_type"),
            "cxx_flags": build_info.get("cxx_flags"),
        }
    )
    write_json(raw_dir / "config_used.json", config_used)

    csv_path = raw_dir / "benchmark_runs.csv"
    jsonl_path = raw_dir / "benchmark_runs.jsonl"
    if jsonl_path.exists():
        jsonl_path.unlink()

    rows: List[Dict[str, Any]] = []
    rng_master = random.Random(order_seed)

    for instance in instances:
        n = int(instance["n"])
        matrix_path = Path(instance["abs_matrix"])
        matrix = load_matrix(matrix_path)
        reference = compute_reference(binary, matrix_path, n, limits, memory_budget, tolerance)

        # Warm-up executions are not recorded as measured repetitions.
        for algorithm in algorithms:
            max_n = int(limits.get(algorithm, {}).get("max_n", 10**9))
            if n > max_n:
                continue
            timeout_ms = int(limits.get(algorithm, {}).get("timeout_ms", default_timeout_ms))
            python_timeout = max(5.0, timeout_ms / 1000.0 + 2.0)
            for _ in range(max(0, warmup)):
                solve_once(binary, algorithm, matrix_path, timeout_ms, memory_budget, tolerance, python_timeout)

        for repetition in range(1, repetitions + 1):
            order = list(algorithms)
            rng = random.Random(rng_master.randint(0, 2**31 - 1) + repetition + n)
            rng.shuffle(order)
            for run_order, algorithm in enumerate(order):
                timestamp = utc_now()
                max_n = int(limits.get(algorithm, {}).get("max_n", 10**9))
                timeout_ms = int(limits.get(algorithm, {}).get("timeout_ms", default_timeout_ms))
                python_timeout = max(5.0, timeout_ms / 1000.0 + 2.0)

                row: Dict[str, Any] = {
                    "run_id": run_id,
                    "timestamp_utc": timestamp,
                    "algorithm": algorithm,
                    "instance_id": instance["instance_id"],
                    "instance_family": instance["family"],
                    "metric_status": instance["metric_status"],
                    "n": n,
                    "seed": instance["seed"],
                    "repetition": repetition,
                    "run_order": run_order,
                    "runtime_ms": None,
                    "memory_bytes": None,
                    "memory_measurement_method": None,
                    "measurement_scope": None,
                    "tour_cost": None,
                    "optimal_cost": reference["optimal_cost"],
                    "reference_method": reference["reference_method"],
                    "lower_bound": None,
                    "lower_bound_method": None,
                    "approximation_ratio": None,
                    "optimality_gap_percent": None,
                    "status": "error",
                    "validation_ok": False,
                    "compiler": build_info.get("compiler_id") or build_info.get("compiler"),
                    "build_type": build_info.get("build_type"),
                    "environment_file": str(env_path.relative_to(ROOT)).replace("\\", "/"),
                    "error_message": None,
                }

                if n > max_n:
                    row["status"] = "error"
                    row["error_message"] = (
                        f"not executed: n={n} exceeds configured max_n={max_n} for {algorithm}"
                    )
                    rows.append(row)
                    append_jsonl(jsonl_path, json_ready(row))
                    continue

                result = solve_once(
                    binary, algorithm, matrix_path, timeout_ms, memory_budget, tolerance, python_timeout
                )
                row["status"] = result["status"]
                row["runtime_ms"] = result["runtime_ms"]
                row["memory_bytes"] = result["memory_bytes"]
                row["memory_measurement_method"] = result["memory_measurement_method"]
                row["measurement_scope"] = result["measurement_scope"]
                row["error_message"] = result["error_message"]

                if result["status"] == "success" and result["tour"] is not None:
                    check = validate_tour(matrix, result["tour"], result["tour_cost"], tolerance)
                    row["validation_ok"] = bool(check["ok"])
                    if check.get("recomputed_cost") is not None:
                        row["tour_cost"] = check["recomputed_cost"]
                    if not check["ok"]:
                        row["status"] = "error"
                        row["error_message"] = check["message"]
                    else:
                        ratio, gap = ratio_and_gap(row["tour_cost"], reference["optimal_cost"], tolerance)
                        row["approximation_ratio"] = ratio
                        row["optimality_gap_percent"] = gap

                        if algorithm in ("brute_force", "held_karp") and reference["optimal_cost"] is not None:
                            if abs(row["tour_cost"] - reference["optimal_cost"]) > tolerance * max(1.0, abs(reference["optimal_cost"])):
                                row["validation_ok"] = False
                                row["status"] = "error"
                                row["error_message"] = "exact solver disagreed with the stored reference optimum"

                        metric_ok = instance["metric_status"] == "metric_by_construction"
                        if (
                            algorithm == "mst_double_tree"
                            and metric_ok
                            and reference["optimal_cost"] is not None
                            and row["tour_cost"] is not None
                            and row["tour_cost"] > 2.0 * reference["optimal_cost"] + 1e-8
                        ):
                            row["validation_ok"] = False
                            row["status"] = "error"
                            row["error_message"] = (
                                "MST double-tree exceeded 2*OPT on a validated metric instance"
                            )
                else:
                    row["validation_ok"] = False
                    if result["status"] == "success":
                        row["status"] = "error"
                        row["error_message"] = "solver reported success without a tour"

                rows.append(row)
                append_jsonl(jsonl_path, json_ready(row))
                print(
                    f"{instance['instance_id']} rep={repetition} {algorithm} "
                    f"status={row['status']} runtime_ms={row['runtime_ms']}"
                )

    write_csv(csv_path, RAW_FIELDS, rows)

    ended = utc_now()
    manifest = {
        "schema_version": "1.0",
        "run_id": run_id,
        "started_at_utc": started,
        "ended_at_utc": ended,
        "environment_file": str(env_path.relative_to(ROOT)).replace("\\", "/"),
        "config_file": str((raw_dir / "config_used.json").relative_to(ROOT)).replace("\\", "/"),
        "dataset_manifest": str((dataset_root / "manifest.csv").relative_to(ROOT)).replace("\\", "/"),
        "git_commit": git_commit_hash(),
        "build": build_info,
        "raw_csv": str(csv_path.relative_to(ROOT)).replace("\\", "/"),
        "raw_jsonl": str(jsonl_path.relative_to(ROOT)).replace("\\", "/"),
        "measured_rows": len(rows),
    }
    write_json(raw_dir / "run_manifest.json", manifest)
    print(f"Wrote {csv_path}")
    print(f"Run ID: {run_id}")
    return 0


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    raise SystemExit(main())
