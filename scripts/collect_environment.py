#!/usr/bin/env python3
"""Collect non-sensitive execution-environment metadata for RouteOpt experiments."""

from __future__ import annotations

import argparse
import json
import os
import platform
import shutil
import subprocess
import sys
from datetime import datetime, timezone
from pathlib import Path
from typing import Any, Dict, Optional

sys.path.insert(0, str(Path(__file__).resolve().parent))
from routeopt_util import ROOT, find_binary, write_json


def read_text(path: Path) -> Optional[str]:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None


def parse_os_release() -> Dict[str, Optional[str]]:
    info = {"name": None, "version": None, "pretty_name": None}
    text = read_text(Path("/etc/os-release"))
    if not text:
        return info
    parsed: Dict[str, str] = {}
    for line in text.splitlines():
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        parsed[key] = value.strip().strip('"')
    info["name"] = parsed.get("NAME")
    info["version"] = parsed.get("VERSION_ID") or parsed.get("VERSION")
    info["pretty_name"] = parsed.get("PRETTY_NAME")
    return info


def parse_cpuinfo() -> Dict[str, Any]:
    result: Dict[str, Any] = {
        "vendor": None,
        "model": None,
        "physical_cores": None,
        "logical_processors": None,
        "mhz_reported": None,
    }
    text = read_text(Path("/proc/cpuinfo"))
    if not text:
        result["logical_processors"] = os.cpu_count()
        return result

    processors = 0
    physical_ids = set()
    core_pairs = set()
    current_physical = None
    current_core = None
    for line in text.splitlines():
        if not line.strip():
            if current_physical is not None and current_core is not None:
                core_pairs.add((current_physical, current_core))
            current_physical = None
            current_core = None
            continue
        if ":" not in line:
            continue
        key, value = [part.strip() for part in line.split(":", 1)]
        if key == "processor":
            processors += 1
        elif key == "vendor_id" and result["vendor"] is None:
            result["vendor"] = value
        elif key == "model name" and result["model"] is None:
            result["model"] = value
        elif key == "cpu MHz" and result["mhz_reported"] is None:
            try:
                result["mhz_reported"] = float(value)
            except ValueError:
                result["mhz_reported"] = None
        elif key == "physical id":
            current_physical = value
            physical_ids.add(value)
        elif key == "core id":
            current_core = value
        elif key == "cpu cores" and result["physical_cores"] is None:
            try:
                result["physical_cores"] = int(value)
            except ValueError:
                pass

    if current_physical is not None and current_core is not None:
        core_pairs.add((current_physical, current_core))

    result["logical_processors"] = processors or os.cpu_count()
    if result["physical_cores"] is None and core_pairs:
        result["physical_cores"] = len(core_pairs)
    elif result["physical_cores"] is not None and physical_ids:
        result["physical_cores"] = result["physical_cores"] * max(1, len(physical_ids))
    return result


def read_sysfs_cpu() -> Dict[str, Any]:
    base = Path("/sys/devices/system/cpu/cpu0/cpufreq")
    info: Dict[str, Any] = {
        "current_khz": None,
        "min_khz": None,
        "max_khz": None,
        "governor": None,
    }
    mapping = {
        "current_khz": "scaling_cur_freq",
        "min_khz": "cpuinfo_min_freq",
        "max_khz": "cpuinfo_max_freq",
        "governor": "scaling_governor",
    }
    for key, filename in mapping.items():
        text = read_text(base / filename)
        if text is None:
            continue
        value = text.strip()
        if key == "governor":
            info[key] = value
        else:
            try:
                info[key] = int(value)
            except ValueError:
                info[key] = None
    return info


def read_temperature_c() -> Optional[float]:
    thermal = Path("/sys/class/thermal")
    if not thermal.is_dir():
        return None
    readings = []
    try:
        zones = sorted(thermal.glob("thermal_zone*"))
    except OSError:
        return None
    for zone in zones:
        raw = read_text(zone / "temp")
        if raw is None:
            continue
        try:
            value = float(raw.strip())
        except ValueError:
            continue
        # Linux thermal sysfs is usually millidegrees Celsius.
        if value > 1000:
            value /= 1000.0
        readings.append(value)
    if not readings:
        return None
    return readings[0]


def parse_meminfo() -> Dict[str, Optional[int]]:
    keys = {
        "MemTotal": "ram_total_bytes",
        "MemAvailable": "ram_available_bytes",
        "SwapTotal": "swap_total_bytes",
        "SwapFree": "swap_free_bytes",
    }
    values = {name: None for name in keys.values()}
    values["ram_used_bytes"] = None
    values["swap_used_bytes"] = None
    text = read_text(Path("/proc/meminfo"))
    if not text:
        return values
    parsed: Dict[str, int] = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) < 2:
            continue
        label = parts[0].rstrip(":")
        try:
            kib = int(parts[1])
        except ValueError:
            continue
        parsed[label] = kib * 1024
    values["ram_total_bytes"] = parsed.get("MemTotal")
    values["ram_available_bytes"] = parsed.get("MemAvailable")
    if values["ram_total_bytes"] is not None and values["ram_available_bytes"] is not None:
        values["ram_used_bytes"] = values["ram_total_bytes"] - values["ram_available_bytes"]
    values["swap_total_bytes"] = parsed.get("SwapTotal")
    swap_free = parsed.get("SwapFree")
    if values["swap_total_bytes"] is not None and swap_free is not None:
        values["swap_used_bytes"] = values["swap_total_bytes"] - swap_free
    return values


def tool_version(command: list[str]) -> Optional[str]:
    exe = command[0]
    if shutil.which(exe) is None and not Path(exe).exists():
        return None
    try:
        completed = subprocess.run(command, check=False, capture_output=True, text=True)
    except OSError:
        return None
    output = (completed.stdout or completed.stderr or "").strip()
    if not output:
        return None
    return output.splitlines()[0]


def build_info() -> Dict[str, Any]:
    info = {
        "build_type": None,
        "compiler": None,
        "compiler_id": None,
        "compiler_version": None,
        "cxx_standard": None,
        "cxx_flags": None,
        "binary": None,
    }
    try:
        binary = find_binary()
    except FileNotFoundError:
        return info
    info["binary"] = str(binary)
    try:
        completed = subprocess.run(
            [str(binary), "info"], check=False, capture_output=True, text=True
        )
        payload = json.loads(completed.stdout)
    except (OSError, json.JSONDecodeError, TypeError):
        return info
    info["build_type"] = payload.get("build_type")
    info["compiler"] = payload.get("compiler")
    info["compiler_id"] = payload.get("compiler_id")
    info["compiler_version"] = payload.get("compiler_version")
    info["cxx_standard"] = payload.get("cxx_standard")
    info["cxx_flags"] = payload.get("cxx_flags")
    return info


def collect() -> Dict[str, Any]:
    os_release = parse_os_release()
    cpu = parse_cpuinfo()
    freq = read_sysfs_cpu()
    memory = parse_meminfo()
    build = build_info()
    uname = platform.uname()

    payload = {
        "schema_version": "1.0",
        "collected_at_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "os": {
            "os_name": uname.system or None,
            "distribution": os_release["name"],
            "distribution_version": os_release["version"],
            "pretty_name": os_release["pretty_name"],
            "kernel_version": uname.release or None,
            "architecture": uname.machine or platform.machine() or None,
        },
        "cpu": {
            "vendor": cpu["vendor"],
            "model": cpu["model"],
            "physical_cores": cpu["physical_cores"],
            "logical_processors": cpu["logical_processors"],
            "frequency": {
                "cpuinfo_mhz": cpu["mhz_reported"],
                "scaling_cur_khz": freq["current_khz"],
                "min_khz": freq["min_khz"],
                "max_khz": freq["max_khz"],
            },
            "governor": freq["governor"],
            "temperature_c": read_temperature_c(),
        },
        "memory": memory,
        "development": {
            "gxx_version": tool_version(["g++", "--version"]),
            "clang_version": tool_version(["clang++", "--version"]),
            "cmake_version": tool_version(["cmake", "--version"]),
            "python_version": sys.version.split()[0],
            "build_type": build["build_type"],
            "compiler": build["compiler"],
            "compiler_id": build["compiler_id"],
            "compiler_version": build["compiler_version"],
            "cxx_standard": build["cxx_standard"],
            "compiler_flags": build["cxx_flags"],
            "routeopt_binary": build["binary"],
        },
        "notes": [
            "Missing optional sensors or tools are recorded as null.",
            "Usernames, home-directory names, and environment secrets are omitted.",
        ],
    }
    return payload


def print_readable(payload: Dict[str, Any]) -> None:
    os_info = payload["os"]
    cpu = payload["cpu"]
    mem = payload["memory"]
    dev = payload["development"]
    print("RouteOpt environment collection")
    print(f"  timestamp (UTC): {payload['collected_at_utc']}")
    print(f"  OS: {os_info.get('pretty_name') or os_info.get('os_name')} "
          f"kernel {os_info.get('kernel_version')} ({os_info.get('architecture')})")
    print(f"  CPU: {cpu.get('vendor')} | {cpu.get('model')}")
    print(f"  cores: physical={cpu.get('physical_cores')} logical={cpu.get('logical_processors')}")
    print(f"  governor: {cpu.get('governor')}  temperature_c: {cpu.get('temperature_c')}")
    print(f"  RAM total bytes: {mem.get('ram_total_bytes')}  available: {mem.get('ram_available_bytes')}")
    print(f"  swap total bytes: {mem.get('swap_total_bytes')}  used: {mem.get('swap_used_bytes')}")
    print(f"  g++: {dev.get('gxx_version')}")
    print(f"  cmake: {dev.get('cmake_version')}")
    print(f"  python: {dev.get('python_version')}")
    print(f"  build: {dev.get('build_type')}  flags: {dev.get('compiler_flags')}")


def main() -> int:
    parser = argparse.ArgumentParser(description="Collect RouteOpt environment metadata")
    parser.add_argument(
        "--output",
        default=str(ROOT / "results" / "raw" / "environment.json"),
        help="JSON output path",
    )
    args = parser.parse_args()
    payload = collect()
    output = Path(args.output)
    write_json(output, payload)
    print_readable(payload)
    print(f"Wrote {output}")
    return 0


if __name__ == "__main__":
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    raise SystemExit(main())
