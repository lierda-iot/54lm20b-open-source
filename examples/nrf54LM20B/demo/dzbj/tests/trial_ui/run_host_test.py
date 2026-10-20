#!/usr/bin/env python3
"""Build actual project LVGL/UI on the host; no board or Zephyr SDK needed."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
sdk = root.parents[3]
port = root / "driver/src/lvgl"
lvgl = sdk / "component/thirdparty/lvgl"
out = Path(tempfile.mkdtemp(prefix="demo_dzbj_trial_ui_"))
stub = out / "include" / "zephyr"
(stub / "logging").mkdir(parents=True)
(stub / "kernel.h").write_text("""#pragma once
#include <stdint.h>
extern uint64_t host_ticks;
static inline uint32_t k_uptime_get_32(void) { return (uint32_t)host_ticks; }
static inline int64_t k_uptime_get(void) { return (int64_t)host_ticks; }
""")
(stub / "logging" / "log.h").write_text("""#pragma once
#define LOG_LEVEL_INF 3
#define LOG_MODULE_REGISTER(...)
#define LOG_INF(...)
#define LOG_ERR(...)
""")
command = ["cc", "-std=c99", "-O0", "-DLV_CONF_INCLUDE_SIMPLE",
           "-DCONFIG_APP_LVGL_TRIAL=1", "-I" + str(out / "include"),
           "-I" + str(port), "-I" + str(root / "app/src/ui"),
           "-I" + str(sdk / "component/driver/lcd/gc9B72"),
           "-I" + str(sdk / "component/driver/tp/bl6178"),
           "-I" + str(sdk / "component/kernel/opensdk_api/inc"),
           "-I" + str(lvgl), "-I" + str(lvgl.parent),
           str(root / "tests/trial_ui/host_test.c"),
           str(sdk / "component/kernel/opensdk_api/src/watch_clock.c"),
           str(port / "generated/images/_watch_360x360.c")]
command += [str(p) for p in sorted((lvgl / "src").rglob("*.c"))]
command += ["-lm", "-o", str(out / "test")]
subprocess.run(command, check=True)
subprocess.run([str(out / "test"), str(out)], check=True, timeout=30)
print("Render snapshots:", out)
