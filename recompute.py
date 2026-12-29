"""Recompute the published summaries. Standard library only. No game assets."""
import csv
from math import ceil, isfinite
from pathlib import Path
from statistics import mean

DATA = Path(__file__).resolve().parent / "data"


def read(name):
    with (DATA / name).open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def check(ok, message):
    if not ok:
        raise ValueError(message)


def engagement():
    runs = read("engagement.csv")
    check([r["run"] for r in runs] == ["1", "2", "3", "4"], "run order")
    check([r["enabled"] for r in runs] == ["0", "1", "1", "0"], "expected ABBA order")
    for r in runs:
        check(int(r["direct"]) == 0, "direct-contact runs require separate analysis")
        check((int(r["raised"]) > 0) == (r["enabled"] == "1"), "no effective treatment")
        for key in ("peer_cm", "peer_input_to_montage_ms", "near_decode_ms_p95"):
            value = float(r[key])
            check(isfinite(value) and value > 0, key)
        for group in ("near", "far"):
            check(0 <= int(r[group + "_over200"]) <= int(r[group + "_pairs"])
                  and int(r[group + "_pairs"]) > 0, "invalid interval counts")

    # Compare the same two conditions in reverse order on the second pass.
    for off, on in [(runs[0], runs[1]), (runs[3], runs[2])]:
        key = "peer_input_to_montage_ms"
        delta = float(off[key]) - float(on[key])
        print(f"Peer, off {off['run']} vs on {on['run']}: {delta:.2f} ms earlier")
    for group in ("near", "far"):
        for flag in ("0", "1"):
            selected = [r for r in runs if r["enabled"] == flag]
            n = sum(int(r[group + "_over200"]) for r in selected)
            total = sum(int(r[group + "_pairs"]) for r in selected)
            print(f"{group}, enabled={flag}, >200 ms: {n}/{total} ({100*n/total:.1f}%)")


def mass():
    rows = read("mass-2048.csv")
    check([int(r["rank"]) for r in rows] == list(range(1, 121)), "expected ranks 1..120")
    values = []
    for key in ("serial_ms", "parallel_ms"):
        sample = [float(r[key]) for r in rows]
        check(all(isfinite(x) and x > 0 for x in sample), key)
        check(sample == sorted(sample), "columns must be independently sorted")
        rank = ceil(len(sample) * 0.95)
        values.append(sample[rank - 1])
        print(f"{key}, p95 (rank {rank}): {values[-1]:.6f} ms")
    print(f"CPU section p95 reduction: {100*(1 - values[1]/values[0]):.1f}%")


def mixed_runs(rows):
    # Samples are ordered within a run. Pool frames, not rounded run means.
    counts = {"Before": [40, 42, 40, 36], "After": [40, 40, 42, 42],
              "Scoped": [42, 44, 36, 39], "Final": [40, 41]}
    samples = {(name, i): [] for name, runs in counts.items()
               for i in range(1, len(runs) + 1)}
    for row in rows:
        key = (row["variant"], int(row["run"]))
        check(key in samples, "unrecognized mixed run")
        run = samples[key]
        check(int(row["sample"]) == len(run) + 1, "missing or repeated sample")
        ms = float(row["frame_ms"])
        check(isfinite(ms) and ms > 0, "invalid frame time")
        run.append(ms)

    grouped = {}
    for name, sizes in counts.items():
        grouped[name] = []
        for i, n in enumerate(sizes, 1):
            run = samples[name, i]
            check(len(run) == n, f"unexpected sample count in {name} {i}")
            grouped[name].append(run)
    return grouped


def summarize_mixed(rows):
    summary = {}
    for name, runs in mixed_runs(rows).items():
        times = [ms for run in runs for ms in run]
        n = len(times)
        p95 = sorted(times)[ceil(.95 * n) - 1]
        slow = sum(ms > 1000 / 30 for ms in times)
        summary[name] = (len(runs), mean(times), p95, slow, n)
    return summary


def omission_means(rows):
    """Pool the remaining frames after omitting one entire run per condition."""
    grouped = mixed_runs(rows)
    results = {}
    for name in ("Before", "After"):
        runs = grouped[name]
        results[name] = [
            mean(ms for i, run in enumerate(runs) if i != omit for ms in run)
            for omit in range(len(runs))
        ]
    return results["Before"], results["After"]


def mixed_frames():
    rows = read("mixed-frames.csv")
    results = summarize_mixed(rows)
    for name, (runs, avg, p95, slow, n) in results.items():
        print(f"Mixed {name} ({runs} runs): mean {avg:.2f} ms, "
              f"P95 {p95:.2f} ms, >1/30 s {slow}/{n} ({slow / n:.2%})")

    # Run numbers identify recordings, not matched pairs. Compare every
    # omission on one side with every omission on the other.
    before, after = omission_means(rows)
    differences = [a - b for b in before for a in after]
    print("Omit one run from each condition (not independent trials):")
    for name, values in [("Before", before), ("After", after)]:
        print(f"  {name} means excluding runs 1..4 (ms): "
              + ", ".join(f"{v:.2f}" for v in values))
    print(f"  After minus Before: {min(differences):+.2f} to {max(differences):+.2f} ms, "
          f"After slower in {sum(d > 0 for d in differences)}/{len(differences)} combinations")


if __name__ == "__main__":
    engagement()
    mass()
    mixed_frames()
