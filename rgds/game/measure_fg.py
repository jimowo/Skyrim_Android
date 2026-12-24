"""Compare native and generated frames from one RGDS launch log."""
import argparse
import re
from pathlib import Path


def measure(text, start, windows):
    pattern = (r"^DSI-2 [\d.]+ fps over ([\d.]+)s, max interval [\d.]+ ms, "
               r"flips=(\d+) checks=\d+\s+FG native=(\d+) total=(\d+) "
               r"output=[\d.]+ fps generated=(\d+)")
    rows = re.findall(pattern, text, re.M)
    starts = [i for i, row in enumerate(rows) if int(row[1]) == start]
    if len(starts) != 1 or windows < 1 or starts[0] + windows >= len(rows):
        raise ValueError("Expected a unique start flip and enough complete FG windows")
    i = starts[0]
    flips, generated = start, int(rows[i][4])
    elapsed = 0.0
    native = total = 0
    rates = []
    for seconds, last, real, count, synthetic in rows[i + 1:i + 1 + windows]:
        last, real, count, synthetic = map(int, (last, real, count, synthetic))
        if last - flips != count or synthetic - generated != count - real or count < real:
            raise ValueError("Discontinuous or inconsistent display counters")
        flips, generated = last, synthetic
        elapsed += float(seconds)
        native += real
        total += count
        rates.append(count / float(seconds))
    return (f"{elapsed:.2f}s native={native} ({native / elapsed:.2f} fps) "
            f"generated={total-native} total={total} ({total / elapsed:.2f} fps) "
            f"output range={min(rates):.2f}-{max(rates):.2f} fps")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("start_flip", type=int)
    parser.add_argument("--windows", type=int, default=17)
    args = parser.parse_args()
    print(measure(args.log.read_text(errors="replace"), args.start_flip, args.windows))
