"""Validate and summarize allocation-inclusive one-thread Accelerate captures."""

import argparse
from collections import defaultdict
import json
import math
from pathlib import Path
import re
from statistics import median


CASE_COUNTS = {"Matmul": 7, "Conv2d": 5}
NAME = re.compile(r"BM_(Matmul|Conv2d)(Engine|Accelerate)/case:(\d+)/process_time/real_time")
VARIANTS = ("Engine", "Accelerate")


def summarize(path, repetitions):
    rows = json.loads(path.read_text())["benchmarks"]
    if any(row.get("error_occurred") for row in rows):
        raise ValueError(f"Google Benchmark reported an error in {path}")

    groups = defaultdict(dict)
    for row in rows:
        if row.get("run_type") != "iteration":
            continue
        match = NAME.fullmatch(row["run_name"])
        if not match:
            raise ValueError(f"Unexpected benchmark name in {path}: {row['run_name']}")
        operation, variant, case = match.groups()
        key = (operation, int(case), variant)
        index = row["repetition_index"]
        if (row["time_unit"] != "us" or row["threads"] != 1 or row["BlasThreadLimit"] != 1
                or row["repetitions"] != repetitions or index not in range(repetitions)
                or index in groups[key]):
            raise ValueError(f"Invalid thread budget, units, or repetition in {path}: {key}")
        cpu, wall = row["cpu_time"], row["real_time"]
        if not (math.isfinite(cpu) and math.isfinite(wall) and cpu > 0 and wall > 0):
            raise ValueError(f"Invalid timing in {path}: {key}")
        groups[key][index] = (wall, cpu)

    expected = {(operation, case, variant) for operation, count in CASE_COUNTS.items()
                for case in range(count) for variant in VARIANTS}
    if set(groups) != expected or any(len(group) != repetitions for group in groups.values()):
        raise ValueError(f"Incomplete capture: {path}")
    return {key: tuple(median(times) for times in zip(*group.values())) for key, group in groups.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", nargs="+", type=Path)
    parser.add_argument("--repetitions", type=int, default=7)
    args = parser.parse_args()
    if args.repetitions < 1:
        parser.error("--repetitions must be positive")
    runs = [summarize(path, args.repetitions) for path in args.captures]

    print("| Operation | Case | Engine wall µs | Accelerate wall µs | Engine / Accelerate | Engine CPU µs | Accelerate CPU µs |")
    print("|---|---:|---:|---:|---:|---:|---:|")
    for operation, count in CASE_COUNTS.items():
        for case in range(count):
            engine = [run[operation, case, "Engine"] for run in runs]
            accelerate = [run[operation, case, "Accelerate"] for run in runs]
            engine_wall = " / ".join(f"{wall:.3f}" for wall, _ in engine)
            accelerate_wall = " / ".join(f"{wall:.3f}" for wall, _ in accelerate)
            ratio = " / ".join(f"{a[0] / b[0]:.2f}×" for a, b in zip(engine, accelerate))
            engine_cpu = " / ".join(f"{cpu:.3f}" for _, cpu in engine)
            accelerate_cpu = " / ".join(f"{cpu:.3f}" for _, cpu in accelerate)
            print(f"| {operation} | {case} | {engine_wall} | {accelerate_wall} | {ratio} | "
                  f"{engine_cpu} | {accelerate_cpu} |")


if __name__ == "__main__":
    main()
