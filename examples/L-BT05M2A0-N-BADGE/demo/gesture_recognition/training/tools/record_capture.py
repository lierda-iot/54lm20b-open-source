"""记录 BADGE 手势采集串口数据并检查采样连续性。"""

import argparse
import csv
import json
from pathlib import Path
import re
import statistics
import sys
import time


UNSIGNED = rb"(0|[1-9][0-9]*)"
SIGNED = rb"(0|-?[1-9][0-9]*)"
DATA = re.compile(rb"DATA," + UNSIGNED + rb"," + UNSIGNED + (rb"," + SIGNED) * 3 + rb"\r\n")
ERROR_CODES = {b"ERR,INIT\r\n": "INIT", b"ERR,READ\r\n": "READ", b"ERR,MODEL\r\n": "MODEL"}
LABELS = ("idle", "unknown", "swipe_left", "swipe_right", "double_shake")
SEQUENCE_MASK = (1 << 32) - 1
MAX_TIME_MS = (1 << 64) - 1
MAX_LINE_BYTES = 64
MAX_SAMPLE_GAP_MS = 15
MIN_SAMPLE_GAP_MS = 5
MIN_MG, MAX_MG = -4000, 3998


def parse_sample(line):
    if len(line) > MAX_LINE_BYTES:
        return None
    match = DATA.fullmatch(line)
    if match is None:
        return None
    seq, t_ms, *axes = map(int, match.groups())
    if seq > SEQUENCE_MASK or t_ms > MAX_TIME_MS:
        return None
    if any(axis < MIN_MG or axis > MAX_MG for axis in axes):
        return None
    return seq, t_ms, *axes


def record(args, raw_path):
    import serial

    cdc = serial.Serial(port=None, baudrate=115200, timeout=0.05)
    cdc.port = args.port
    cdc.dtr = True
    cdc.rts = False
    cdc.open()
    started = None
    deadline = time.monotonic() + 8
    pending = b""
    try:
        with raw_path.open("wb") as raw:
            while time.monotonic() < deadline:
                chunk = cdc.read(min(cdc.in_waiting or 1, 4096))
                now = time.monotonic()
                if not chunk or (started is not None and now >= deadline):
                    continue
                raw.write(chunk)
                if started is None:
                    lines = (pending + chunk).split(b"\n")
                    pending = lines.pop()[-MAX_LINE_BYTES:]
                    if any(parse_sample(line + b"\n") is not None for line in lines):
                        started = now
                        deadline = started + args.seconds
                        print(f"{args.port} 已开始采集", flush=True)
    finally:
        cdc.close()
    return started is not None


def analyze(raw_path, csv_path):
    previous_seq = previous_time = None
    segment = 0
    samples = corrupt = out_of_order = gaps = skipped = 0
    broken = False
    consecutive_ms = []
    limits = [[MAX_MG, MIN_MG] for _ in range(3)]
    rail_hits = [0, 0, 0]
    errors = {code: 0 for code in ERROR_CODES.values()}

    with raw_path.open("rb") as raw, csv_path.open("w", newline="", encoding="utf-8") as capture:
        writer = csv.writer(capture)
        writer.writerow(("segment", "seq", "t_ms", "acc_x_mg", "acc_y_mg", "acc_z_mg"))
        for line in raw:
            if line in (b"\r\n", b""):
                continue
            if line in ERROR_CODES:
                errors[ERROR_CODES[line]] += 1
                broken = True
                continue
            sample = parse_sample(line)
            if sample is None:
                corrupt += 1
                broken = True
                continue
            seq, t_ms, *axes = sample
            if previous_seq is not None:
                delta = (seq - previous_seq) & SEQUENCE_MASK
                interval = t_ms - previous_time
                if delta == 0 or delta > (SEQUENCE_MASK >> 1) or interval <= 0:
                    out_of_order += 1
                    broken = True
                    continue
                skipped += delta - 1
                if delta == 1:
                    consecutive_ms.append(interval)
                if delta != 1 or not MIN_SAMPLE_GAP_MS <= interval <= MAX_SAMPLE_GAP_MS:
                    broken = True
                if broken:
                    segment += 1
                    gaps += 1

            writer.writerow((segment, seq, t_ms, *axes))
            previous_seq, previous_time = seq, t_ms
            broken = False
            samples += 1
            for index, value in enumerate(axes):
                limits[index][0] = min(limits[index][0], value)
                limits[index][1] = max(limits[index][1], value)
                rail_hits[index] += value in (MIN_MG, MAX_MG)

    return {
        "valid_samples": samples,
        "segments": segment + 1 if samples else 0,
        "segment_breaks": gaps,
        "missing_sequences": skipped,
        "malformed_rows": corrupt,
        "out_of_order_or_duplicate_rows": out_of_order,
        "sensor_errors": errors,
        "adjacent_sample_interval_ms": {
            "min": min(consecutive_ms, default=None),
            "median": statistics.median(consecutive_ms) if consecutive_ms else None,
            "max": max(consecutive_ms, default=None),
        },
        "xyz_min_max_mg": limits if samples else None,
        "xyz_rail_hits": rail_hits,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--port", help="BADGE USB 虚拟串口")
    source.add_argument("--input", type=Path, help="重放已保存的原始串口文件")
    parser.add_argument("--out", required=True, type=Path, help="新建输出目录")
    parser.add_argument("--seconds", type=float, default=60, help="收到首帧后采集时长")
    parser.add_argument("--label", choices=LABELS, help="本次会话的采集意图，供后续标注使用")
    args = parser.parse_args()
    if not 1 <= args.seconds <= 3600:
        parser.error("--seconds 必须在 1～3600 秒之间")
    if args.input is not None and not args.input.is_file():
        parser.error("--input 必须为现有串口文件")
    args.out.mkdir(parents=True, exist_ok=False)
    raw_path = args.input if args.input is not None else args.out / "serial.txt"
    failure = None

    if args.port is not None:
        raw_path.touch(exist_ok=False)
        try:
            if not record(args, raw_path):
                failure = "8 秒内没有收到首条合法 DATA 帧"
        except (ImportError, OSError) as exc:
            failure = str(exc)

    report = analyze(raw_path, args.out / "samples.csv")
    report["raw_file"] = str(raw_path.resolve())
    report["session_label"] = args.label
    report["port"] = args.port
    report["requested_seconds"] = args.seconds if args.port else None
    report["capture_error"] = failure
    result = json.dumps(report, ensure_ascii=False, indent=2)
    (args.out / "summary.json").write_text(result + "\n", encoding="utf-8")
    print(result)
    return int(failure is not None or report["valid_samples"] == 0)


if __name__ == "__main__":
    sys.exit(main())
