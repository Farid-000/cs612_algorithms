"""Shared helpers for RouteOpt experiment scripts."""

from __future__ import annotations

import csv
import json
import math
import os
import shutil
import subprocess
import sys
from pathlib import Path
from typing import Any, Dict, Iterable, List, Optional, Sequence


ROOT = Path(__file__).resolve().parents[1]


def project_root() -> Path:
    return ROOT


def find_binary() -> Path:
    env = os.environ.get("ROUTEOPT_BIN")
    candidates = []
    if env:
        candidates.append(Path(env))
    candidates.extend(
        [
            ROOT / "build" / "routeopt",
            ROOT / "build-debug" / "routeopt",
            ROOT / "routeopt",
        ]
    )
    for path in candidates:
        if path.is_file() and os.access(path, os.X_OK):
            return path
    raise FileNotFoundError(
        "routeopt binary not found. Build with: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j"
    )


def python_executable() -> str:
    venv = ROOT / ".venv" / "bin" / "python"
    if venv.is_file():
        return str(venv)
    return sys.executable


def load_json(path: Path) -> Any:
    with path.open("r", encoding="utf-8") as handle:
        return json.load(handle)


def write_json(path: Path, payload: Any) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8") as handle:
        json.dump(payload, handle, indent=2, sort_keys=False)
        handle.write("\n")


def empty_to_none(value: str) -> Optional[str]:
    if value is None:
        return None
    text = str(value).strip()
    return text if text else None


def csv_cell(value: Any) -> str:
    if value is None:
        return ""
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, float):
        if math.isnan(value) or math.isinf(value):
            return ""
        return repr(value) if abs(value) < 1e-4 or abs(value) >= 1e12 else format(value, ".12g")
    return str(value)


def write_csv(path: Path, fieldnames: Sequence[str], rows: Iterable[Dict[str, Any]]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w", encoding="utf-8", newline="") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(fieldnames), extrasaction="ignore")
        writer.writeheader()
        for row in rows:
            writer.writerow({key: csv_cell(row.get(key)) for key in fieldnames})


def read_csv(path: Path) -> List[Dict[str, str]]:
    if not path.is_file():
        return []
    with path.open("r", encoding="utf-8", newline="") as handle:
        reader = csv.DictReader(handle)
        return list(reader)


def load_matrix(path: Path) -> List[List[float]]:
    rows: List[List[float]] = []
    with path.open("r", encoding="utf-8") as handle:
        for line in handle:
            stripped = line.strip()
            if not stripped:
                continue
            rows.append([float(cell.strip()) for cell in stripped.split(",")])
    n = len(rows)
    if n == 0 or any(len(row) != n for row in rows):
        raise ValueError(f"invalid square matrix: {path}")
    return rows


def tour_cost(matrix: List[List[float]], tour: Sequence[int]) -> float:
    total = 0.0
    for i in range(len(tour) - 1):
        total += matrix[tour[i]][tour[i + 1]]
    return total


def validate_tour(matrix: List[List[float]], tour: Sequence[int], reported_cost: Optional[float],
                  tolerance: float = 1e-9) -> Dict[str, Any]:
    n = len(matrix)
    if len(tour) != n + 1:
        return {"ok": False, "message": f"tour length {len(tour)} != n+1 ({n + 1})"}
    if tour[0] != 0 or tour[-1] != 0:
        return {"ok": False, "message": "tour must start and end at depot 0"}
    seen = [False] * n
    for city in tour[:-1]:
        if city < 0 or city >= n:
            return {"ok": False, "message": f"invalid city index {city}"}
        if seen[city]:
            return {"ok": False, "message": f"city {city} visited more than once"}
        seen[city] = True
    if not all(seen):
        return {"ok": False, "message": "tour does not visit every city"}
    recomputed = tour_cost(matrix, tour)
    if reported_cost is None or not math.isfinite(reported_cost):
        return {"ok": False, "message": "missing reported cost", "recomputed_cost": recomputed}
    scale = max(1.0, abs(recomputed), abs(reported_cost))
    if abs(recomputed - reported_cost) > tolerance * scale:
        return {
            "ok": False,
            "message": f"cost mismatch: reported {reported_cost}, recomputed {recomputed}",
            "recomputed_cost": recomputed,
        }
    return {"ok": True, "message": "ok", "recomputed_cost": recomputed}


def git_commit_hash() -> Optional[str]:
    try:
        completed = subprocess.run(
            ["git", "rev-parse", "HEAD"],
            cwd=str(ROOT),
            check=False,
            capture_output=True,
            text=True,
        )
    except OSError:
        return None
    if completed.returncode != 0:
        return None
    value = completed.stdout.strip()
    return value or None


def which_gnu_time() -> Optional[str]:
    candidate = Path("/usr/bin/time")
    if candidate.is_file() and os.access(candidate, os.X_OK):
        return str(candidate)
    found = shutil.which("time")
    return found
