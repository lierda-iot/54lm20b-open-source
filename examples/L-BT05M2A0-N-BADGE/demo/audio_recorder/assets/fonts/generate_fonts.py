#!/usr/bin/env python3
"""Regenerate the small LVGL 8 glyph subsets from the documented Noto fonts."""
import argparse
from pathlib import Path
import subprocess


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--font-dir", required=True, type=Path)
    parser.add_argument("--converter", default="lv_font_conv")
    args = parser.parse_args()
    output = Path(__file__).resolve().parent
    subsets = [
        ("title", "Bold", 26, "录音机历史"),
        ("body", "Regular", 14,
         "待机录音中剩余可时长已用完触摸不可用初始化准备停止保存读取播放失败操作存储满历史返回共段暂无点击再次闪未就绪分区识别布局确定删除取消后无法恢复？ 0123456789:-"),
        ("time", "Bold", 44, "0123456789:"),
        ("button", "Bold", 20, "StartopRetry"),
    ]
    for name, weight, size, symbols in subsets:
        font = args.font_dir.resolve() / f"NotoSansCJKsc-{weight}.otf"
        target = output / f"audio_recorder_font_{name}.c"
        subprocess.run([
            args.converter, "--size", str(size), "--bpp", "4", "--format", "lvgl",
            "--font", str(font), "--symbols", symbols, "--no-compress", "--no-kerning",
            "--lv-include", "lvgl.h", "--lv-font-name", f"audio_recorder_font_{name}",
            "-o", str(target),
        ], check=True)
        # Keep source metadata independent of the developer's temporary paths.
        text = target.read_text().replace(str(font), font.name).replace(str(target), target.name)
        target.write_text("/* Noto Sans CJK SC subset. License and source: OFL.txt, SOURCE.md. */\n" + text)


if __name__ == "__main__":
    main()
