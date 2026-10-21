#!/usr/bin/env python3
"""Build actual project LVGL/UI on the host; no board or Zephyr SDK needed."""
from pathlib import Path
import subprocess
import tempfile

test_dir = Path(__file__).resolve().parent
sdk = test_dir.parents[2]
root = sdk / "examples/nrf54LM20B/demo/dzbj"
port = root / "src/lvgl_port"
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
           "-DCONFIG_APP_LVGL_TRIAL=1", "-DCONFIG_APP_IMAGE_MENU_INTERVAL_MS=3000",
           "-DCONFIG_APP_IMAGE_MENU_TRANSITION_MS=500", "-I" + str(out / "include"),
           "-I" + str(port), "-I" + str(root / "src/ui"),
           "-I" + str(sdk / "component/kernel/lierda_api/liot_lcd"),
           "-I" + str(root / "inc"),
           "-I" + str(root / "src"),
           "-I" + str(sdk / "component/driver/tp/bl6178"),
           "-I" + str(sdk / "component/kernel/lierda_api/liot_time"),
           "-I" + str(lvgl), "-I" + str(lvgl.parent),
           str(test_dir / "host_test.c"),
           str(sdk / "component/kernel/lierda_api/liot_time/watch_clock.c"),
           str(root / "assets/generated/images/_watch_360x360.c"),
           str(root / "src/ui/image_menu.c")]
command += [str(root / "assets/generated/images_opt" / f"_{name}_360x360.c")
            for name in ("baji", "attitude", "salary", "positioning", "mp3")]
command += [str(p) for p in sorted((lvgl / "src").rglob("*.c"))]
command += ["-lm", "-o", str(out / "test")]
for autoplay in (0, 1):
    subprocess.run(command + [f"-DCONFIG_APP_IMAGE_MENU_AUTOPLAY={autoplay}"], check=True)
    subprocess.run([str(out / "test"), str(out)], check=True, timeout=30)
print("Render snapshots:", out)
