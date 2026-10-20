#!/usr/bin/env python3
"""Compile the actual display driver with hardware API doubles."""
from pathlib import Path
import subprocess
import tempfile

test_dir = Path(__file__).resolve().parent
sdk = test_dir.parents[3]
root = sdk / "examples/nrf54LM20B/demo/dzbj"
out = Path(tempfile.mkdtemp(prefix="demo_dzbj_display_"))
headers = {
    "kernel.h": """#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define __aligned(n) __attribute__((aligned(n)))
#define BUILD_ASSERT(c, m) _Static_assert(c, m)
#define ARRAY_SIZE(a) (sizeof(a)/sizeof((a)[0]))
#define MIN(a,b) ((a)<(b)?(a):(b))
#define K_MUTEX_DEFINE(name) static int name
#define K_FOREVER 0
static inline int k_mutex_lock(int *m, int t) { (void)m; (void)t; return 0; }
static inline int k_mutex_unlock(int *m) { (void)m; return 0; }
static inline uint32_t k_uptime_get_32(void) { return 0; }
static inline int64_t k_uptime_get(void) { return 0; }
static inline void k_msleep(int ms) { (void)ms; }
""",
    "device.h": """#pragma once
struct device { int unused; };
extern const struct device host_device;
#define DEVICE_DT_GET(...) (&host_device)
static inline int device_is_ready(const struct device *d) { (void)d; return 1; }
""",
    "devicetree.h": """#pragma once
#define DT_ALIAS(...) 0
#define DT_NODELABEL(...) 0
""",
    "drivers/gpio.h": """#pragma once
struct gpio_dt_spec { int unused; };
#define GPIO_DT_SPEC_GET(...) {0}
#define GPIO_OUTPUT_INACTIVE 0
static inline int gpio_pin_configure_dt(const struct gpio_dt_spec *p,int f) { return 0; }
static inline int gpio_pin_set_dt(const struct gpio_dt_spec *p,int f) { return 0; }
""",
    "drivers/pwm.h": """#pragma once
#define PWM_USEC(n) ((n)*1000U)
static inline int pwm_set(const struct device *d,int c,unsigned p,unsigned v,int f) { return 0; }
""",
    "drivers/mspi.h": """#pragma once
enum mspi_io_mode { MSPI_IO_MODE_SINGLE, MSPI_IO_MODE_QUAD_1_1_4 };
enum { MSPI_TX, MSPI_PIO, MSPI_DEVICE_CONFIG_IO_MODE=4,
       MSPI_DEVICE_CONFIG_FREQUENCY=8, MSPI_DEVICE_CONFIG_ALL=15,
       MSPI_DATA_RATE_SINGLE, MSPI_CPP_MODE_0, MSPI_XFER_BIG_ENDIAN, MSPI_CE_ACTIVE_LOW };
struct mspi_dev_id { int dev_idx; };
struct mspi_dev_cfg { unsigned freq; enum mspi_io_mode io_mode;
    int data_rate, cpp, endian, ce_polarity; };
struct mspi_xfer_packet { int dir; unsigned cmd, address; void *data_buf; size_t num_bytes; };
struct mspi_xfer { bool async; int xfer_mode, tx_dummy, cmd_length, addr_length;
    bool hold_ce; int priority; struct mspi_xfer_packet *packets; int num_packet; unsigned timeout; };
int mspi_dev_config(const struct device *, const struct mspi_dev_id *, int, const struct mspi_dev_cfg *);
int mspi_transceive(const struct device *, const struct mspi_dev_id *, const struct mspi_xfer *);
""",
    "logging/log.h": """#pragma once
#define LOG_LEVEL_INF 3
#define LOG_MODULE_REGISTER(...)
#define LOG_INF(...)
#define LOG_ERR(...)
#define LOG_WRN(...)
""",
    "pm/device_runtime.h": """#pragma once
int pm_device_runtime_get(const struct device *);
int pm_device_runtime_put(const struct device *);
""",
    "../nrf_sqspi.h": """#pragma once
#include <stdint.h>
#include <stdbool.h>
typedef int nrfx_err_t;
#define NRFX_SUCCESS 0
#define NRFX_ERROR_INVALID_PARAM 7
#define NRFX_ERROR_INVALID_STATE 8
#define NRF_SQSPI_SAMPLE_SYNC_DELAY 1
typedef struct { int index; } nrf_sqspi_t;
typedef void (*nrf_sqspi_callback_t)(void);
typedef struct {
    uint32_t sck_freq_khz;
    unsigned sample_sync, sample_delay_cyc, csn_pin, mspi_lines;
} nrf_sqspi_dev_cfg_t;
struct fake_pad { uint32_t BIAS; };
extern struct fake_pad host_pad;
#define NRF_GPIOHSPADCTRL (&host_pad)
#define GPIOHSPADCTRL_BIAS_HSBIAS_Pos 0
#define GPIOHSPADCTRL_BIAS_REPLICABIAS_Pos 2
""",
}
for name, content in headers.items():
    path = out / "include/zephyr" / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content)
command = ["cc", "-std=c11", "-O1", "-ffunction-sections", "-fdata-sections",
           "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(out / "include"),
           "-I" + str(sdk / "component/kernel/lierda_api/liot_lcd"),
           "-I" + str(root / "inc"),
           "-I" + str(root / "src"),
           "-I" + str(sdk / "component/driver/lcd/inc"),
           "-I" + str(sdk / "component/driver/lcd/src"),
           "-I" + str(sdk / "component/kernel/port/zephyr"),
           str(test_dir / "host_test.c"), "-Wl,--gc-sections",
           "-o", str(out / "test")]
for frequency in (32000000, 64000000):
    subprocess.run(command + [f"-DCONFIG_OPENSDK_LCD_FREQ_HZ={frequency}"], check=True)
    subprocess.run([str(out / "test")], check=True, timeout=10)
high_speed_command = [str(test_dir / "sqspi_high_speed_test.c")
                      if arg == str(test_dir / "host_test.c") else arg
                      for arg in command]
subprocess.run(high_speed_command + ["-DCONFIG_OPENSDK_LCD_FREQ_HZ=64000000"], check=True)
subprocess.run([str(out / "test")], check=True, timeout=10)
api_command = [str(test_dir / "lcd_api_host_test.c")
               if arg == str(test_dir / "host_test.c") else arg
               for arg in command]
subprocess.run(api_command, check=True)
subprocess.run([str(out / "test")], check=True, timeout=10)
