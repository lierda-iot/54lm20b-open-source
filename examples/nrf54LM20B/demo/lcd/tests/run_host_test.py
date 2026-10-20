#!/usr/bin/env python3
"""Validate benchmark statistics and animation pacing without hardware."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
sdk = root.parents[3]
with tempfile.TemporaryDirectory(prefix="demo_lcd_test_") as temporary:
    out = Path(temporary)
    headers = {
        "kernel.h": """#pragma once
#include <stddef.h>
#include <stdint.h>
#define __aligned(n) __attribute__((aligned(n)))
uint64_t k_cycle_get_64(void);
static inline uint64_t k_cyc_to_us_floor64(uint64_t c) { return c; }
static inline void k_msleep(int ms) { (void)ms; }
void k_sleep(uint64_t delay_us);
#define K_USEC(us) (us)
int printk(const char *, ...);
""",
        "sys/util.h": """#pragma once
#define BUILD_ASSERT(c, m) _Static_assert(c, m)
#define IS_ENABLED(c) (c)
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
""",
    }
    for name, content in headers.items():
        path = out / "include/zephyr" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content)
    command = [
        "cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
        "-DCONFIG_TIMER_HAS_64BIT_CYCLE_COUNTER=1",
        "-DCONFIG_LCD_BENCH_FRAMES=4", "-DCONFIG_LCD_BENCH_WARMUP_FRAMES=2",
        "-DCONFIG_LCD_BENCH_REPEAT=0",
        "-I" + str(out / "include"), "-I" + str(root),
        "-I" + str(sdk / "component/driver/lcd/gc9B72"),
    ]
    cases = [("host_test", 120, 1, 0), ("animation_host_test", 120, 1, 0),
             ("animation_host_test", 30, 1, 0), ("animation_host_test", 30, 0, 0),
             ("video_host_test", 60, 0, 1)]
    cases = [(*case, 0) for case in cases] + [("video_host_test", 60, 0, 1, 1)]
    for name, fps, partial, video, tx_only in cases:
        binary = out / f"{name}_{fps}_{partial}_{tx_only}"
        subprocess.run(command + [f"-DCONFIG_LCD_ANIMATION_FPS={fps}",
                                  f"-DCONFIG_LCD_ANIMATION_PARTIAL={partial}",
                                  f"-DCONFIG_LCD_VIDEO_BENCH={video}",
                                  f"-DCONFIG_LCD_VIDEO_TX_ONLY={tx_only}",
                                  f"-DCONFIG_LCD_DEMO_ANIMATION={video}",
                                  str(root / "tests" / f"{name}.c"),
                                  "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True, timeout=10)
