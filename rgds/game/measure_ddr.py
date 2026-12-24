"""Read RG DS system DDR counters and lb main-thread PMU events on BananaOS."""
import argparse
import ctypes
import math
import os
from pathlib import Path
import struct
import subprocess
import time


def counter(device, event, pid, cpu):
    # Linux arm64 perf_event_open, PERF_FORMAT_TOTAL_TIME_ENABLED | RUNNING.
    kind = int((device / "type").read_text())
    attr = struct.pack("=IIQQQQQ", kind, 128, event, 0, 0, 3, 0).ljust(128, b"\0")
    fd = ctypes.CDLL(None, use_errno=True).syscall(241, attr, pid, cpu, -1, 0)
    if fd < 0:
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err), str(device))
    return fd


def snapshot(fds):
    return time.monotonic(), [struct.unpack("=QQQ", os.read(fd, 24)) for fd in fds]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--samples", type=int, default=17)
    parser.add_argument("--interval", type=float, default=5, help="Seconds per sample")
    parser.add_argument("--ddr-only", action="store_true", help="Skip lb and CPU counters")
    args = parser.parse_args()
    if not math.isfinite(args.interval) or args.interval <= 0:
        parser.error("Interval must be finite and positive")
    if os.uname().machine != "aarch64" or args.samples < 1:
        parser.error("Requires aarch64 and a positive sample count")
    pid = None if args.ddr_only else int(subprocess.check_output(["pidof", "lb"]))
    root = Path("/sys/bus/event_source/devices")
    ddr = root / "rockchip_ddr"
    cpu = int((ddr / "cpumask").read_text().split(",")[0].split("-")[0])
    fds = []
    try:
        for name in ("read-bytes", "write-bytes", "cycles"):
            event = int((ddr / "events" / name).read_text().split("=")[1], 0)
            fds.append(counter(ddr, event, -1, cpu))
        columns = "uptime_s read_MBps write_MBps ddr_Mcycles_s"
        if pid is not None:
            for event in (0x11, 0x08, 0x17):
                fds.append(counter(root / "armv8_cortex_a55", event, pid, -1))
            columns += " main_Mcycles_s main_Minst_s main_L2refill_M_s"
        print(columns, "available_kB cma_free_kB")
        start, prev = snapshot(fds)
        for _ in range(args.samples):
            time.sleep(args.interval)
            if pid is not None and not Path(f"/proc/{pid}").exists():
                break
            end, cur = snapshot(fds)
            rates = []
            for (v, e, r), (v0, e0, r0) in zip(cur, prev):
                if r <= r0 or r-r0 < (e-e0)*0.99:
                    raise RuntimeError("PMU inactive or multiplexed")
                rates.append((v-v0)/(end-start)/1e6)
            mem = {s.split(":")[0]: s.split()[1] for s in Path("/proc/meminfo").read_text().splitlines()}
            print(round(end, 2), *(round(r, 3) for r in rates),
                  mem["MemAvailable"], mem.get("CmaFree", "-"), flush=True)
            start, prev = end, cur
    finally:
        for fd in fds:
            os.close(fd)


if __name__ == "__main__":
    main()
