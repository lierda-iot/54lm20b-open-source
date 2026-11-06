/* SPDX-License-Identifier: Apache-2.0 */
#include <errno.h>
#include <inttypes.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/drivers/mspi.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/pm/device_runtime.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/util.h>
#include "codec_flash_test.h"

LOG_MODULE_REGISTER(codec_flash_test, LOG_LEVEL_INF);

#define TEST_AREA PARTITION_ID(codec_flash_test)
#define TEST_BYTES 4096U
#define CHUNK_BYTES 256U
#define EXPECTED_CAPACITY (8U * 1024U * 1024U)
#define PATTERN_MISMATCH 1

static uint8_t written[CHUNK_BYTES] __aligned(4);
static uint8_t received[CHUNK_BYTES] __aligned(4);

/* Failed flash initialization releases the MSPI channel in the SDK driver.
 * Probe only after failure, with its own identity and PM/channel ownership.
 * Never bypass the Flash driver's ID check to perform erase/write.
 */
static void probe_failed_flash(void)
{
    const struct device *bus = DEVICE_DT_GET(DT_NODELABEL(sqspi));
    static const struct mspi_dev_id probe_id = { .dev_idx = 0 };
    const struct mspi_dev_cfg cfg = {
        .freq = 1000000,
        .io_mode = MSPI_IO_MODE_SINGLE,
        .data_rate = MSPI_DATA_RATE_SINGLE,
        .cpp = MSPI_CPP_MODE_0,
        .endian = MSPI_XFER_BIG_ENDIAN,
        .ce_polarity = MSPI_CE_ACTIVE_LOW,
    };
    uint8_t id[3] __aligned(4);
    struct mspi_xfer_packet packet = {
        .dir = MSPI_RX, .cmd = 0x9f, .data_buf = id, .num_bytes = sizeof(id),
    };
    struct mspi_xfer transfer = {
        .async = false, .xfer_mode = MSPI_PIO,
        .cmd_length = 1, .addr_length = 0,
        .priority = MSPI_XFER_PRIORITY_HIGH,
        .packets = &packet, .num_packet = 1, .timeout = 100,
    };

    LOG_INF("[PROBE] Read-only SPI mode 0, 1 MHz; no erase/write");
    LOG_INF("[PROBE] Capture CS=P2.05 SCK=P2.01 MOSI/DQ0=P2.02 MISO/DQ1=P2.04");
    if (!device_is_ready(bus)) {
        LOG_ERR("[PROBE] sQSPI controller is not ready");
        return;
    }
    /* Give supply startup time and leave a trigger window for the analyzer. */
    k_msleep(1000);
    int ret = pm_device_runtime_get(bus);
    if (ret < 0) {
        LOG_ERR("[PROBE] Controller resume failed: %d", ret);
        return;
    }
    ret = mspi_dev_config(bus, &probe_id, MSPI_DEVICE_CONFIG_ALL, &cfg);
    if (ret) {
        LOG_ERR("[PROBE] Bus configuration failed: %d", ret);
        goto suspend;
    }
    for (unsigned int attempt = 1; attempt <= 3; ++attempt) {
        memset(id, 0xa5, sizeof(id));
        ret = mspi_transceive(bus, &probe_id, &transfer);
        if (ret) {
            LOG_ERR("[PROBE] RDID attempt %u failed: %d", attempt, ret);
            goto release;
        }
        LOG_INF("[PROBE] RDID attempt %u: %02x %02x %02x", attempt, id[0], id[1], id[2]);
        k_msleep(1000);
    }
    /* A separate 0xAB command can release standard SPI NOR deep power-down.
     * Read ID once more; no reset, write enable or programming commands.
     */
    packet.dir = MSPI_TX;
    packet.cmd = 0xab;
    packet.data_buf = NULL;
    packet.num_bytes = 0;
    ret = mspi_transceive(bus, &probe_id, &transfer);
    if (!ret) {
        k_msleep(1);
        packet.dir = MSPI_RX;
        packet.cmd = 0x9f;
        packet.data_buf = id;
        packet.num_bytes = sizeof(id);
        memset(id, 0xa5, sizeof(id));
        ret = mspi_transceive(bus, &probe_id, &transfer);
        if (!ret) LOG_INF("[PROBE] RDID after 0xAB wake: %02x %02x %02x", id[0], id[1], id[2]);
    }
    if (ret) LOG_ERR("[PROBE] Wake/read failed: %d", ret);
release:
    ret = mspi_get_channel_status(bus, 0);
    if (ret) LOG_ERR("[PROBE] Channel release failed: %d", ret);
suspend:
    ret = pm_device_runtime_put(bus);
    if (ret < 0) LOG_ERR("[PROBE] Controller suspend failed: %d", ret);
    LOG_INF("[PROBE] Finished; Flash test remains stopped. Reset after checking wiring/power/ID");
}

/* Versioned, deterministic pattern; varies between pages and includes both
 * zero and one bits. It can be checked again after a reset/power cycle.
 */
static void make_pattern(size_t offset)
{
    static const uint8_t signature[] = "OpenSDK Flash test v1";

    for (size_t i = 0; i < sizeof(written); ++i) {
        size_t address = offset + i;
        written[i] = address < sizeof(signature) ? signature[address] :
                     (uint8_t)((address * 37U) ^ (address >> 8) ^ 0xa5U);
    }
}

/* A mismatch is distinct from an actual read error. */
static int verify_pattern(const struct flash_area *area, bool report, uint32_t *crc)
{
    *crc = 0;
    for (size_t offset = 0; offset < TEST_BYTES; offset += CHUNK_BYTES) {
        int ret = flash_area_read(area, offset, received, sizeof(received));
        if (ret) {
            LOG_ERR("Read failed: offset=0x%08x err=%d",
                    (unsigned int)(area->fa_off + offset), ret);
            return ret;
        }
        make_pattern(offset);
        for (size_t i = 0; i < sizeof(received); ++i) {
            if (received[i] != written[i]) {
                if (report) {
                    LOG_ERR("Mismatch: offset=0x%08x expected=0x%02x actual=0x%02x",
                            (unsigned int)(area->fa_off + offset + i),
                            written[i], received[i]);
                }
                return PATTERN_MISMATCH;
            }
        }
        *crc = crc32_ieee_update(*crc, received, sizeof(received));
    }
    return 0;
}

static int verify_erased(const struct flash_area *area)
{
    for (size_t offset = 0; offset < TEST_BYTES; offset += CHUNK_BYTES) {
        int ret = flash_area_read(area, offset, received, sizeof(received));
        if (ret) return ret;
        for (size_t i = 0; i < sizeof(received); ++i) {
            if (received[i] != 0xff) {
                LOG_ERR("Erase mismatch: offset=0x%08x expected=0xff actual=0x%02x",
                        (unsigned int)(area->fa_off + offset + i), received[i]);
                return -EILSEQ;
            }
        }
    }
    return 0;
}

int codec_flash_test_run(void)
{
    const struct flash_area *area;
    uint8_t id[3];
    uint64_t capacity;
    uint32_t crc;
    LOG_INF("[FLASH] sQSPI test, expected MX25R6435F, 64 Mbit / 8 MiB");
    int ret = flash_area_open(TEST_AREA, &area);

    if (ret) {
        LOG_ERR("Cannot open test partition: %d; check earlier MSPI/JEDEC errors", ret);
        if (ret == -ENODEV) probe_failed_flash();
        return ret;
    }
    const struct device *dev = flash_area_get_device(area);
    LOG_INF("Pins: SCK=P2.01 CS=P2.05 DQ0=P2.02 DQ1=P2.04 DQ2=P2.03 DQ3=P2.00");
    if (!device_is_ready(dev)) {
        LOG_ERR("Flash not ready: %s; check earlier MSPI/JEDEC initialization errors", dev->name);
        probe_failed_flash();
        ret = -ENODEV;
        goto done;
    }
    ret = flash_read_jedec_id(dev, id);
    if (ret) goto done;
    LOG_INF("JEDEC ID: %02x %02x %02x", id[0], id[1], id[2]);
    ret = flash_get_size(dev, &capacity);
    if (ret) goto done;
    LOG_INF("Driver capacity: %" PRIu64 " bytes", capacity);
    /* Driver geometry is configured by DT; this is not a full-chip test. */
    if (capacity != EXPECTED_CAPACITY || area->fa_size != TEST_BYTES ||
        area->fa_off < 0 || (uint64_t)area->fa_off + area->fa_size > capacity) {
        LOG_ERR("Unexpected capacity or test partition bounds");
        ret = -EINVAL;
        goto done;
    }
    struct flash_pages_info page;
    ret = flash_get_page_info_by_offs(dev, area->fa_off, &page);
    if (ret) goto done;
    if (page.start_offset != area->fa_off || page.size != TEST_BYTES) {
        LOG_ERR("Test partition must be exactly one 4 KiB erase-layout page");
        ret = -EINVAL;
        goto done;
    }
    LOG_INF("Test range: 0x%08x..0x%08x (%u bytes); only this range is erased",
            (unsigned int)area->fa_off,
            (unsigned int)(area->fa_off + area->fa_size - 1), TEST_BYTES);
    ret = verify_pattern(area, false, &crc);
    if (!ret) {
        LOG_INF("[FLASH] Previous pattern retained: PASS, CRC32=0x%08x", crc);
    } else if (ret == PATTERN_MISMATCH) {
        LOG_INF("No matching previous pattern (first run or different data)");
    } else {
        goto done;
    }

    int64_t started = k_uptime_get();
    LOG_INF("[FLASH] Erase starts");
    ret = flash_area_erase(area, 0, TEST_BYTES);
    if (ret) goto done;
    ret = verify_erased(area);
    if (ret) goto done;
    LOG_INF("[FLASH] Erase + all-0xff verification: PASS (%" PRId64 " ms)",
            k_uptime_get() - started);

    started = k_uptime_get();
    LOG_INF("[FLASH] Write starts: %u bytes in %u-byte chunks", TEST_BYTES, CHUNK_BYTES);
    for (size_t offset = 0; offset < TEST_BYTES; offset += CHUNK_BYTES) {
        make_pattern(offset);
        ret = flash_area_write(area, offset, written, sizeof(written));
        if (ret) {
            LOG_ERR("Write failed: offset=0x%08x err=%d",
                    (unsigned int)(area->fa_off + offset), ret);
            goto done;
        }
    }
    LOG_INF("[FLASH] Write finished (%" PRId64 " ms)", k_uptime_get() - started);
    started = k_uptime_get();
    ret = verify_pattern(area, true, &crc);
    if (ret == PATTERN_MISMATCH) ret = -EILSEQ;
    if (ret) goto done;
    LOG_INF("[FLASH] Readback byte comparison: PASS, CRC32=0x%08x (%" PRId64 " ms)",
            crc, k_uptime_get() - started);
    LOG_HEXDUMP_INF(received, 32, "Last chunk, first 32 bytes");
    LOG_INF("[FLASH] TEST PASS; reset/power cycle to check retained data before erase");
done:
    if (ret) LOG_ERR("[FLASH] TEST FAILED: %d; test stopped", ret);
    flash_area_close(area);
    return ret;
}
