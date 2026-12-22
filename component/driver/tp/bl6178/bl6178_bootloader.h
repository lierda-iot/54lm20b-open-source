#ifndef BL6178_BOOTLOADER_H
#define BL6178_BOOTLOADER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BL6178_FLASH_SIZE 0x8000U
#define BL6178_ARGUMENT_BASE 0x200U
#define BL6178_ARGUMENT_SIZE 0x400U
#define BL6178_VERIFY_OFFSET 0x5fcU

struct bl6178_fw_version
{
    uint8_t firmware;
    uint8_t argument;
    uint8_t project;
};

struct bl6178_fw_info
{
    size_t download_size;
    size_t argument_count; /* Extra COB parameter blocks; zero for a normal image. */
    bool cob;
    struct bl6178_fw_version version; /* Default parameters, before COB selection. */
};

/* All callbacks are synchronous: 0 on success, negative errno on failure.
 * write() sends the complete command including its first byte, to 7-bit 0x2c.
 * read_reg() selects a register then reads; bootloader responses use reg 0x00,
 * matching the supplied Cat.1 transport (not an unaddressed I2C read).
 * reset() must release reset and wait until runtime I2C is ready.
 * The caller owns the context, serializes access and pauses touch reads/IRQs.
 */
struct bl6178_bootloader_io
{
    void *context;
    int (*write)(void *context, const uint8_t *data, size_t size);
    int (*read_reg)(void *context, uint8_t reg, uint8_t *data, size_t size);
    int (*reset)(void *context);
    void (*sleep_ms)(void *context, uint32_t milliseconds);
};

struct bl6178_fw_report
{
    bool updated; /* At least one complete download + checksum + marker succeeded. */
    uint8_t attempts; /* Total erase/download attempts, including a possible COB pass. */
    size_t argument_offset;
    uint16_t image_checksum;
    uint16_t device_checksum;
    struct bl6178_fw_version image_version;
    struct bl6178_fw_version runtime_version; /* Last successful version read. */
    int cleanup_error; /* Exit/reset failure; does not hide an earlier error. */
};

/* Pure validation; no I/O. Supports BL6XX8 SELF_CTP normal/COB images only. */
int bl6178_bootloader_inspect(const uint8_t *image, size_t size, struct bl6178_fw_info *info);

/* Blocking, no heap; image remains readable and unchanged until return.
 * force=false compares versions, validity marker and full-flash checksum.
 * force=true rewrites even an identical image; neither mode overrides EE=55.
 * Returns 0 for success/already current; inspect report.updated to distinguish.
 * Negative errno: EINVAL (image/I/O contract), EACCES (protected), ENODEV
 * (wrong chip), EBADMSG (verification), ETIMEDOUT (checksum), or I/O error.
 * Runtime probe/transport failures are reported, never treated as zero checksum.
 */
int bl6178_bootloader_update(const struct bl6178_bootloader_io *io,
                             const uint8_t *image, size_t size, bool force,
                             struct bl6178_fw_report *report);

/* Zephyr adapter, built only with -DOPENSDK_BL6178_BOOTLOADER=ON.
 * Uses the existing driver's I2C22 and touch_reset_gpios/touch_int_gpios.
 * Call from a sleepable application thread, before or after bl6178_init().
 * Serializes init/update/frame reads and restores the IRQ after the operation.
 * Does not initialize touch input or power the board's touch supply.
 */
int bl6178_update_firmware(const uint8_t *image, size_t size, bool force,
                          struct bl6178_fw_report *report);

/* Read runtime P/F/A from B6 after bl6178_init(); same build/thread rules as
 * the adapter above. No reset or update command. May return -EBUSY while a
 * frame/update holds the bus, or -EACCES before touch initialization.
 */
int bl6178_get_firmware_version(struct bl6178_fw_version *version);

#endif
