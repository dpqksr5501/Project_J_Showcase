"""Recompute the published summaries. Standard library only. No game assets."""
import csv
from math import ceil, isfinite
from pathlib import Path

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


if __name__ == "__main__":
    engagement()
    mass()
