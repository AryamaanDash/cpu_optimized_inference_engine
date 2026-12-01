"""Capture the current macOS matmul benchmark and its reproduction metadata."""

import argparse
from datetime import datetime, timezone
import hashlib
import json
import math
import os
from pathlib import Path
import platform
import re
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
IMPLEMENTATIONS = {
    "reference": "BM_MatmulReferenceAllocationIncluded",
    "ikj": "BM_MatmulIkjAllocationIncluded",
}
TILES = {"blocked_8_32_64": (8, 32, 64), "blocked_16_32_64": (16, 32, 64),
         "blocked_16_64_64": (16, 64, 64)}
BLOCKING_IMPLEMENTATIONS = {**IMPLEMENTATIONS, **{
    key: f"BM_MatmulBlocked{bm}x{bk}x{bn}AllocationIncluded"
    for key, (bm, bk, bn) in TILES.items()}}
SIMD_IMPLEMENTATIONS = {**IMPLEMENTATIONS,
                        "ikj_contiguous": "BM_MatmulIkjContiguousAllocationIncluded",
                        "neon": "BM_MatmulNeonAllocationIncluded"}
SHAPES = ((1, 1, 1), (32, 32, 32), (128, 128, 128), (256, 256, 256),
          (63, 65, 67), (1, 256, 256), (256, 256, 1))

VECTOR_SIZES = (64, 128, 255, 256, 257, 512, 1024)
WIDTHS = (1, 4, 16, 17, 64, 255, 256, 257, 512, 1024)
MEMORY_ACCESS_SHAPES = tuple(shape for size in VECTOR_SIZES
                             for shape in ((1, size, size), (size, size, 1))) + tuple(
                                 (32, 256, width) for width in WIDTHS)
BLOCKING_SHAPES = ((32, 32, 32), (128, 128, 128), (256, 256, 256), (512, 512, 512),
                   (63, 65, 67), (129, 257, 131)) + tuple(
                       (32, 256, n) for n in (64, 255, 256, 257, 512, 1024)) + (
                       (1, 1, 1), (1, 256, 256), (256, 256, 1))
SIMD_SHAPES = ((32, 32, 32), (128, 128, 128), (256, 256, 256), (512, 512, 512),
               (63, 65, 67), (129, 257, 131), (1, 256, 256), (256, 256, 1)) + tuple(
                   (32, 256, n) for n in (4, 16, 17, 255))
SUITES = {"baseline": SHAPES, "memory-access": MEMORY_ACCESS_SHAPES,
          "blocking": BLOCKING_SHAPES, "simd": SIMD_SHAPES}
SUITE_IMPLEMENTATIONS = {"blocking": BLOCKING_IMPLEMENTATIONS, "simd": SIMD_IMPLEMENTATIONS}


def validate_implementation_manifest(manifest):
    if (not isinstance(manifest, dict) or not manifest
            or any(not isinstance(k, str) or not k or not isinstance(v, str)
                   or not re.fullmatch(r"[A-Za-z0-9_]+", v) for k, v in manifest.items())
            or len(set(manifest.values())) != len(manifest)):
        raise RuntimeError("Invalid implementation manifest")
    return manifest


def ordered_implementations(manifest, order):
    if order in ("reference-first", "ikj-first"):
        keys = list(manifest)
        if order == "ikj-first":
            keys.reverse()
    else:
        keys = order.split(",")
    if len(keys) != len(set(keys)) or set(keys) != set(manifest):
        raise ValueError("Implementation order must list every selected implementation exactly once")
    return keys


def validate_results(rows, repetitions, implementations=None, shapes=None, manifest=None):
    """Reject incomplete comparisons, duplicate repetitions, and invalid timings."""
    manifest = validate_implementation_manifest(IMPLEMENTATIONS if manifest is None else manifest)
    implementations = tuple(manifest if implementations is None else implementations)
    if (not implementations or len(set(implementations)) != len(implementations)
            or any(key not in manifest for key in implementations)):
        raise RuntimeError("Invalid selected implementations")
    names = {manifest[key]: key for key in implementations}
    shapes = tuple(tuple(shape) for shape in (SHAPES if shapes is None else shapes))
    if (not shapes or any(len(shape) != 3 or any(type(x) is not int or x <= 0 for x in shape)
                          for shape in shapes) or len(set(shapes)) != len(shapes)):
        raise RuntimeError("Expected shapes must be unique positive integer triples")
    expected = {(key, *shape) for key in implementations for shape in shapes}
    samples = [row for row in rows if row.get("run_type") == "iteration"]
    if not samples or any(row.get("error_occurred") for row in rows):
        raise RuntimeError("Benchmark produced no samples or reported an error")
    seen = {}
    case_order = []
    for row in samples:
        match = re.fullmatch(r"([^/]+)/M:(\d+)/K:(\d+)/N:(\d+)", row["name"])
        if not match or match[1] not in names or row.get("threads") != 1:
            raise RuntimeError("Results do not match the single-thread implementation/shape protocol")
        key = (names[match[1]], *map(int, match.groups()[1:]))
        if key not in expected:
            raise RuntimeError(f"Unexpected benchmark case: {key}")
        if key not in seen:
            seen[key] = set()
            case_order.append(list(key))
        index = row.get("repetition_index")
        if (not isinstance(index, int) or index not in range(repetitions)
                or index in seen[key] or row.get("repetitions") != repetitions):
            raise RuntimeError(f"Invalid or duplicate repetition for {key}: {index}")
        seen[key].add(index)
        if row.get("time_unit") != "us" or row.get("iterations", 0) <= 0:
            raise RuntimeError("Invalid timing unit or iteration count")
        for field in ("cpu_time", "real_time", "GFLOPS"):
            value = row.get(field, float("nan"))
            if not math.isfinite(value) or value <= 0:
                raise RuntimeError(f"Missing or invalid {field}")
    if set(seen) != expected:
        raise RuntimeError(f"Missing benchmark cases: {sorted(expected - set(seen))}")
    if any(len(indices) != repetitions for indices in seen.values()):
        raise RuntimeError("Actual repetition counts differ from the recorded settings")
    return {"measurement_rows": len(samples), "case_order": case_order}


def now():
    return datetime.now(timezone.utc).isoformat()

def capture(command, cwd=ROOT):
    result = subprocess.run(command, cwd=cwd, text=True, capture_output=True)
    if result.returncode:
        raise RuntimeError(f"{shlex.join(command)}: {result.stderr.strip()}")
    return result.stdout.strip()

def probe(command):
    try:
        return {"value": capture(command), "error": None}
    except (OSError, RuntimeError) as error:
        return {"value": None, "error": str(error)}

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def cache_values(path):
    values = {}
    for line in path.read_text().splitlines():
        if line and not line.startswith(("//", "#")) and "=" in line:
            key, value = line.split("=", 1)
            values[key.split(":", 1)[0]] = value
    return values

def machine_state():
    return{
        "architecture": platform.machine(),
        "os": probe(["/usr/bin/sw_vers"]),
        "kernel": platform.release(),
        "chip": probe(["/usr/sbin/sysctl", "-n", "machdep.cpu.brand_string"]),
        "model": probe(["/usr/sbin/sysctl", "-n", "hw.model"]),
        "ram_bytes": probe(["/usr/sbin/sysctl", "-n", "hw.memsize"]),
        "logical_cpus": probe(["/usr/sbin/sysctl", "-n", "hw.logicalcpu"]),
        "power_settings": probe(["/usr/bin/pmset", "-g", "custom"]),
        "power_source": probe(["/usr/bin/pmset", "-g", "batt"]),
        "thermal_source": probe(["/usr/bin/pmset", "-g", "therm"]),
        "load_average": list(os.getloadavg()),
        # Executable names only: omit command arguments that could contain secrets.
        "processes": probe(["/bin/ps", "-ww", "-axo", "pcpu=,comm=", "-r"]),
    }

def positive_seconds(value):
    value = float(value)
    if not math.isfinite(value) or value <= 0:
        raise argparse.ArgumentTypeError("Must be finite or greater than 0.")
    return value

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--suite", choices=tuple(SUITES), default="baseline")
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build/benchmark-release")
    parser.add_argument("--warmup", type=positive_seconds, default=0.5)
    parser.add_argument("--min-time", type=positive_seconds, default=1.0)
    parser.add_argument("--repetitions", type=int, default=5)
    parser.add_argument("--implementation-order", default="reference-first",
                        help="reference-first, ikj-first (reverse suite order), or comma-separated full order")
    parser.add_argument("--prevent-idle-sleep", action="store_true",
                        help="Hold a temporary caffeinate -i assertion during each benchmark process")
    parser.add_argument("--notes", default="User run conditions not reported")
    args = parser.parse_args()
    if args.repetitions < 2:
        parser.error("Use at least two repetitions")
    if sys.platform != "darwin":
        parser.error("This metadata collector currently supports macOS")

    shapes = SUITES[args.suite]
    manifest = SUITE_IMPLEMENTATIONS.get(args.suite, IMPLEMENTATIONS)
    try:
        implementation_order = ordered_implementations(manifest, args.implementation_order)
    except ValueError as error:
        parser.error(str(error))
    build = args.build_dir.resolve()
    commit = capture(["git", "rev-parse", "HEAD"])
    status = capture(["git", "status", "--porcelain=v1", "--untracked-files=all"])
    stamp = datetime.now(timezone.utc).strftime("%Y%m%dT%H%M%S.%fZ")
    output = ROOT / "benchmark-results/local" / f"{stamp}-{commit[:12]}"
    output.mkdir(parents=True, exist_ok=False)
    metadata = {
        "schema_version": 2,
        "status": "in_progress",
        "started_at_utc": now(),
        "git": {"commit": commit, "dirty": bool(status), "status_porcelain": status},
        "commands": [],
        "run_conditions": {"user_notes": args.notes, "cpu_affinity": "Not pinned"},
        "protocol": {
            "dtype": "FP32", "layout": "contiguous row-major", "threads": 1,
            "timing_basis": "benchmark thread CPU time; wall time also reported",
            "timed": ["output allocation", "output zero-initialization", "matmul", "output destruction"],
            "excluded": ["input allocation", "input initialization", "counter reporting"],
            "input_seed": None,
            "input_generation": {
                "kind": "deterministic formulas; no random generator",
                "A_flat_i": "float(int(i % 17) - 8) / 8.0f",
                "B_flat_i": "float(int(i % 13) - 6) / 6.0f",
            },
            "cache_policy": "Reuse input buffers; warm-up enabled; no cache flushing",
            "gflops": "2*M*K*N / 1e9 / CPU_seconds_per_iteration",
            "warmup_seconds": args.warmup,
            "minimum_measurement_seconds": args.min_time,
            "repetitions": args.repetitions,
            "implementations": manifest,
            "tiles_BM_BK_BN": {key: list(TILES[key]) for key in manifest if key in TILES},
            "shapes_M_K_N": [list(shape) for shape in shapes],
            "suite": args.suite,
            "implementation_order": implementation_order,
            "prevent_idle_sleep": args.prevent_idle_sleep,
            "execution_order": "Separate processes in implementation_order; registration-order shapes; sequential repetitions",
            "results_format": "results-<implementation>.json are raw; results.json combines their benchmark rows and contexts",
        },
    }

    def save_metadata():
        (output / "metadata.json").write_text(json.dumps(metadata, indent=2) + "\n")

    environment = {k: v for k, v in os.environ.items() if not k.startswith("BENCHMARK_")}
    metadata["ignored_benchmark_environment_keys"] = sorted(set(os.environ) - set(environment))

    def run(command, log_name):
        metadata["commands"].append({"argv": command, "shell": shlex.join(command), "cwd": str(ROOT)})
        save_metadata()
        print(f"Running: {shlex.join(command)}", flush=True)
        with (output / log_name).open("w") as log:
            result = subprocess.run(command, cwd=ROOT, env=environment, stdout=log, stderr=subprocess.STDOUT)
        if result.returncode:
            raise RuntimeError(f"Command exited {result.returncode}; see {output / log_name}")

    try:
        # Preserve dirty tracked changes as a patch and all nonignored source
        # files as a snapshot, including untracked benchmark/runner files.
        patch = subprocess.check_output(["git", "diff", "--binary", "HEAD"], cwd=ROOT)
        (output / "working-tree.patch").write_bytes(patch)
        files = subprocess.check_output(
            ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z"], cwd=ROOT
        ).decode().split("\0")
        hashes = {}
        for name in sorted(set(files) - {""}):
            if Path(name).parts[0] == "benchmark-results":
                continue  # Prior curated runs are artifacts, not input source.
            source = ROOT / name
            if source.is_file():
                destination = output / "source" / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(source, destination)
                hashes[name] = digest(destination)
        metadata["source_sha256"] = hashes

        run(["cmake", "-S", str(ROOT), "-B", str(build), "-DCMAKE_BUILD_TYPE=Release",
             "-DINFERENCE_BUILD_BENCHMARKS=ON", "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON"], "configure.log")
        run(["cmake", "--build", str(build), "-j", "2"], "build.log")
        run(["ctest", "--test-dir", str(build), "--output-on-failure"], "tests.log")
        cache = cache_values(build / "CMakeCache.txt")
        shutil.copy2(build / "compile_commands.json", output / "compile_commands.json")
        binary = build / "matmul_bench"
        dependency = Path(cache["benchmark_SOURCE_DIR"])
        metadata["build"] = {
            "configuration": cache["CMAKE_BUILD_TYPE"],
            "compiler_path": cache["CMAKE_CXX_COMPILER"],
            "compiler_version": capture([cache["CMAKE_CXX_COMPILER"], "--version"]),
            "cmake_version": capture(["cmake", "--version"]),
            "generator": cache["CMAKE_GENERATOR"],
            "compile_commands_file": "compile_commands.json",
            "cache_settings": {k: v for k, v in cache.items()
                               if k.startswith(("CMAKE_CXX_FLAGS", "CMAKE_EXE_LINKER_FLAGS", "CMAKE_OSX"))
                               and not k.endswith("-ADVANCED")},
            "benchmark_dependency": {
                "version": capture(["git", "describe", "--tags", "--always"], cwd=dependency),
                "commit": capture(["git", "rev-parse", "HEAD"], cwd=dependency),
                "dirty": bool(capture(["git", "status", "--porcelain"], cwd=dependency)),
            },
            "executable_sha256": digest(binary),
        }
        metadata["machine_before"] = machine_state()
        combined = {"contexts": {}, "benchmarks": []}
        metadata["implementation_captures"] = []
        for implementation in implementation_order:
            result_path = output / f"results-{implementation}.json"
            record = {"implementation": implementation, "started_at_utc": now(),
                      "machine_before": machine_state()}
            metadata["implementation_captures"].append(record)
            launcher = ["/usr/bin/caffeinate", "-i"] if args.prevent_idle_sleep else []
            shape_pattern = "|".join(f"M:{m}/K:{k}/N:{n}" for m, k, n in shapes)
            benchmark_filter = f"^{manifest[implementation]}/({shape_pattern})$"
            run([*launcher, str(binary), f"--benchmark_filter={benchmark_filter}",
                 f"--benchmark_min_warmup_time={args.warmup}",
                 f"--benchmark_min_time={args.min_time}s", f"--benchmark_repetitions={args.repetitions}",
                 "--benchmark_enable_random_interleaving=false",
                 "--benchmark_report_aggregates_only=false", "--benchmark_display_aggregates_only=false",
                 "--benchmark_counters_tabular=true", "--benchmark_out_format=json",
                 f"--benchmark_out={result_path}"], f"benchmark-{implementation}.log")
            record["finished_at_utc"] = now()
            record["machine_after"] = machine_state()
            results = json.loads(result_path.read_text())
            record.update(validate_results(results["benchmarks"], args.repetitions, [implementation], shapes, manifest=manifest))
            record["results_file"] = result_path.name
            record["results_sha256"] = digest(result_path)
            combined["contexts"][implementation] = results["context"]
            combined["benchmarks"].extend(results["benchmarks"])
            save_metadata()
        metadata["machine_after"] = machine_state()
        validation = validate_results(combined["benchmarks"], args.repetitions, shapes=shapes, manifest=manifest)
        metadata["measurement_rows"] = validation["measurement_rows"]
        metadata["protocol"]["case_order"] = validation["case_order"]
        (output / "results.json").write_text(json.dumps(combined, indent=2) + "\n")
        metadata["results_sha256"] = digest(output / "results.json")
        changed = [name for name, value in hashes.items()
                   if not (ROOT / name).is_file() or digest(ROOT / name) != value]
        metadata["git"]["commit_after"] = capture(["git", "rev-parse", "HEAD"])
        if changed or metadata["git"]["commit_after"] != commit:
            raise RuntimeError(f"Source or commit changed during capture: {changed}")
        metadata["status"] = "complete"
    except Exception as error:
        metadata["status"] = "failed"
        metadata["error"] = str(error)
        raise
    finally:
        metadata["finished_at_utc"] = now()
        save_metadata()
        print(f"Saved run: {output}", flush=True)

if __name__ == "__main__":
    main()
