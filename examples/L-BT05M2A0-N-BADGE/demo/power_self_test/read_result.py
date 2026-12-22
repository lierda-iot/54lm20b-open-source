"""读取 BADGE 自检结果。退出码 0 通过，1 设备自检失败，2 未能判定。"""
import argparse
import os
from pathlib import Path
import re
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ELF = HERE.parents[3] / "gccout/badge_power_self_test/zephyr/zephyr.elf"
NM = Path(r"C:\ncs\toolchains\dcbdc366a1\opt\zephyr-sdk\gnu\arm-zephyr-eabi\bin\arm-zephyr-eabi-nm.exe")
CAPTURE = HERE.parent / "cat1_ppp_websocket/tests/capture_rtt.py"
BEGIN = "POWER_SELF_TEST BEGIN"
RESULT = re.compile(
    r"POWER_SELF_TEST RESULT=(PASS|FAIL) RC=(0|-[1-9][0-9]*) "
    r"STAGE=(OK|GPIO|BUS|READ|CHECK|SPREAD) VALID=([0-5]) RETRIES=([0-2])"
)


def read_result(raw):
    # 只信任本固件完整的一轮输出，避免把旧缓冲的 PASS 当成本轮结果。
    lines = raw.decode("utf-8", errors="replace").splitlines(keepends=True)
    markers = [line for line in lines if "POWER_SELF_TEST" in line]
    if len(markers) != 2 or markers[0].rstrip("\r\n") != BEGIN or not markers[1].endswith("\n"):
        raise ValueError("缺少完整自检记录或包含多轮输出")
    line = markers[1].rstrip("\r\n")
    match = RESULT.fullmatch(line)
    if not match:
        raise ValueError("自检结果格式不符")
    status, rc, stage, valid, retries = match.groups()
    start = lines.index(markers[0])
    end = lines.index(markers[1])
    samples = [s for s in lines[start + 1:end] if s.startswith("POWER_SAMPLE ")]
    for number, sample in enumerate(samples, 1):
        if not sample.startswith(f"POWER_SAMPLE N={number} ") or " RC=" not in sample:
            raise ValueError("采样记录缺失或序号不连续")
    if stage in ("GPIO", "BUS") and samples:
        raise ValueError("初始化失败时不应已有采样记录")
    if status == "PASS":
        if (rc, stage, valid) != ("0", "OK", "5"):
            raise ValueError("通过标志与返回码、阶段或样本数不符")
        if len(samples) < 5 + int(retries) or any(" RC=0 " not in s for s in samples[-5:]):
            raise ValueError("缺少连续五组有效采样")
        if sum(" RC=0 " not in s for s in samples) != int(retries):
            raise ValueError("复测次数与采样记录不符")
        return 0, line
    if rc == "0" or stage == "OK" or valid == "5":
        raise ValueError("失败标志与返回码、阶段或样本数不符")
    if stage in ("GPIO", "BUS") and (valid != "0" or retries != "0"):
        raise ValueError("初始化失败时不应已有样本或复测")
    return 1, line


def capture(args):
    if args.output.exists():
        raise ValueError("日志路径已存在，请指定新文件")
    symbols = subprocess.check_output([str(args.nm), str(args.elf)], text=True)
    address = re.search(r"^([0-9A-Fa-f]+)\s+\w\s+_SEGGER_RTT$", symbols, re.MULTILINE)
    if not address:
        raise ValueError("指定 ELF 缺少 _SEGGER_RTT")
    command = [sys.executable, str(CAPTURE), "--serial", str(args.serial),
               "--address", "0x" + address[1], "--seconds", "10", "--output", str(args.output)]
    if args.reset:
        command.append("--reset")
    if args.dll:
        command.extend(["--dll", str(args.dll)])
    subprocess.run(command, check=True, stdout=subprocess.DEVNULL,
                   env=dict(os.environ, PYTHONIOENCODING="utf-8"))
    return args.output


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--log", type=Path, help="离线读取已有 RTT 原始文本")
    mode.add_argument("--serial", type=int, help="J-Link 序列号")
    parser.add_argument("--output", type=Path, help="新采集的日志文件")
    parser.add_argument("--reset", action="store_true", help="清除旧 RTT 缓冲并复位已烧入自检固件的板")
    parser.add_argument("--elf", type=Path, default=ELF, help="与板上固件匹配的 ELF")
    parser.add_argument("--nm", type=Path, default=NM, help="工具链 nm 路径")
    parser.add_argument("--dll", type=Path, help="JLink_x64.dll 路径")
    args = parser.parse_args()
    if args.log is not None and (args.reset or args.output is not None):
        parser.error("离线模式不能复位或采集")
    if args.serial is not None and (args.serial <= 0 or args.output is None):
        parser.error("采集需要有效的探针序列号和 --output 新文件路径")
    try:
        path = args.log if args.log is not None else capture(args)
        code, line = read_result(path.read_bytes())
        print(line)
        return code
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        print(f"无法判定自检结果。{exc}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
