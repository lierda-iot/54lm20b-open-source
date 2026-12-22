/* BL6178 / BL6XX8 SELF_CTP port of the supplied Betterlife fw_update.c.
 * Source baseline, retained protocol and intentional fixes: README.md.
 */
#include "bl6178_bootloader.h"

#include <errno.h>
#include <string.h>

#define BL6178_FW_VERSION_OFFSET 0x2aU
#define BL6178_COB_ID_OFFSET 0x34U
#define BL6178_FLASH_WRITE_SIZE 128U
#define BL6178_PAGE_SIZE 512U
#define BL6178_UPDATE_ATTEMPTS 3U

struct bl6178_fw_image
{
    const uint8_t *data;
    size_t size;
    size_t argument_offset;
};

static struct bl6178_fw_version bl6178_image_version(const uint8_t *image, size_t argument)
{
    return (struct bl6178_fw_version){image[argument + BL6178_FW_VERSION_OFFSET],
                                      image[argument + BL6178_FW_VERSION_OFFSET + 1U],
                                      image[argument + BL6178_FW_VERSION_OFFSET + 2U]};
}

int bl6178_bootloader_inspect(const uint8_t *image, size_t size, struct bl6178_fw_info *info)
{
    static const uint8_t cob_signature[] = {0xaa, 0x55, 0x09, 0x09};
    static const char argument_mark[] = "chp_cfg_mark";
    struct bl6178_fw_info parsed = {0};
    size_t end = size;

    if (image == NULL || info == NULL || size < BL6178_ARGUMENT_BASE + BL6178_ARGUMENT_SIZE)
    {
        return -EINVAL;
    }
    parsed.cob = size % BL6178_PAGE_SIZE == 0U &&
                 memcmp(image + size - sizeof(cob_signature), cob_signature,
                        sizeof(cob_signature)) == 0;
    if (parsed.cob)
    {
        while (end > BL6178_ARGUMENT_BASE + BL6178_ARGUMENT_SIZE &&
               memcmp(image + end - BL6178_ARGUMENT_SIZE, argument_mark,
                      sizeof(argument_mark) - 1U) == 0)
        {
            end -= BL6178_ARGUMENT_SIZE;
            ++parsed.argument_count;
        }
        if (parsed.argument_count == 0U || end < BL6178_PAGE_SIZE)
        {
            return -EINVAL;
        }
        end -= BL6178_PAGE_SIZE; /* COB footer page is not programmed. */
    }
    if (end < BL6178_ARGUMENT_BASE + BL6178_ARGUMENT_SIZE || end > BL6178_FLASH_SIZE ||
        (image[BL6178_VERIFY_OFFSET] == 0xff && image[BL6178_VERIFY_OFFSET + 1U] == 0xff))
    {
        return -EINVAL;
    }
    for (size_t i = 0; i < parsed.argument_count; ++i)
    {
        size_t argument = end + BL6178_PAGE_SIZE + i * BL6178_ARGUMENT_SIZE;

        if (image[argument + BL6178_ARGUMENT_SIZE - 4U] != image[BL6178_VERIFY_OFFSET] ||
            image[argument + BL6178_ARGUMENT_SIZE - 3U] != image[BL6178_VERIFY_OFFSET + 1U])
        {
            return -EINVAL; /* All parameter sets must use the same validity marker. */
        }
    }
    parsed.download_size = end;
    parsed.version = bl6178_image_version(image, BL6178_ARGUMENT_BASE);
    *info = parsed;
    return 0;
}

static uint8_t bl6178_image_byte(const struct bl6178_fw_image *image, size_t offset)
{
    if (offset >= image->size)
    {
        return 0xff;
    }
    if (offset >= BL6178_ARGUMENT_BASE &&
        offset < BL6178_ARGUMENT_BASE + BL6178_ARGUMENT_SIZE)
    {
        return image->data[image->argument_offset + offset - BL6178_ARGUMENT_BASE];
    }
    return image->data[offset];
}

static uint16_t bl6178_image_checksum(const struct bl6178_fw_image *image, bool uncommitted)
{
    uint32_t sum = 0;

    for (size_t i = 0; i < BL6178_FLASH_SIZE; ++i)
    {
        sum += uncommitted && (i == BL6178_VERIFY_OFFSET || i == BL6178_VERIFY_OFFSET + 1U)
                   ? 0xffU : bl6178_image_byte(image, i);
    }
    return (uint16_t)sum;
}

static int bl6178_enter_update(const struct bl6178_bootloader_io *io)
{
    const uint8_t command[] = {0x63, 0x75, 0x69, 0x33, 0x63, 0x75, 0x69, 0x33,
                               0x63, 0x75, 0x69, 0x33, 0x63, 0x75, 0x69, 0x33};
    int ret = io->write(io->context, command, sizeof(command));

    if (ret == 0)
    {
        io->sleep_ms(io->context, 50);
    }
    return ret;
}

static int bl6178_exit_update(const struct bl6178_bootloader_io *io)
{
    const uint8_t command[] = {0x5a, 0xa5};

    io->sleep_ms(io->context, 20);
    int ret = io->write(io->context, command, sizeof(command));
    io->sleep_ms(io->context, 20);
    int reset_ret = io->reset(io->context); /* Always reset, including after a failed write. */
    io->sleep_ms(io->context, 30);
    return ret != 0 ? ret : reset_ret;
}

static int bl6178_flash_read_marker(const struct bl6178_bootloader_io *io, uint8_t marker[2])
{
    const uint8_t command[] = {0x0d, 0xf2, 0x05, 0xfc, 0x05, 0xfd};
    int ret = io->write(io->context, command, sizeof(command));

    if (ret == 0)
    {
        ret = io->read_reg(io->context, 0x00, marker, 2);
    }
    return ret;
}

static int bl6178_flash_write(const struct bl6178_bootloader_io *io, size_t address,
                               const uint8_t *data, size_t size)
{
    uint8_t command[6U + BL6178_FLASH_WRITE_SIZE];
    size_t end = address + size - 1U;

    if (size == 0U || size > BL6178_FLASH_WRITE_SIZE || address >= BL6178_FLASH_SIZE ||
        size > BL6178_FLASH_SIZE - address)
    {
        return -EINVAL;
    }
    command[0] = 0x0f;
    command[1] = 0xf0;
    command[2] = (uint8_t)(address >> 8);
    command[3] = (uint8_t)address;
    command[4] = (uint8_t)(end >> 8);
    command[5] = (uint8_t)end;
    memcpy(command + 6, data, size);
    return io->write(io->context, command, size + 6U);
}

static int bl6178_device_checksum(const struct bl6178_bootloader_io *io, uint16_t *checksum)
{
    const uint8_t command[] = {0x8a, 0xaa};
    uint8_t response[3];
    int ret = io->write(io->context, command, sizeof(command));

    if (ret != 0)
    {
        return ret;
    }
    io->sleep_ms(io->context, 250);
    for (unsigned int i = 0; i < 6U; ++i)
    {
        ret = io->read_reg(io->context, 0x3f, response, sizeof(response));
        if (ret != 0)
        {
            return ret;
        }
        if (response[0] == 0x01)
        {
            *checksum = (uint16_t)((response[1] << 8) | response[2]);
            return 0;
        }
        if (i < 5U)
        {
            io->sleep_ms(io->context, 50);
        }
    }
    return -ETIMEDOUT;
}

static int bl6178_select_argument(const struct bl6178_bootloader_io *io,
                                  const uint8_t *data, size_t size,
                                  const struct bl6178_fw_info *info, size_t *argument)
{
    static const char hex[] = "0123456789abcdef";
    uint8_t cob_id[6];
    uint8_t ascii_id[12];
    int ret = io->read_reg(io->context, 0x33, cob_id, sizeof(cob_id));

    if (ret != 0)
    {
        return ret;
    }
    for (size_t i = 0; i < sizeof(cob_id); ++i)
    {
        ascii_id[i * 2U] = (uint8_t)hex[cob_id[i] >> 4];
        ascii_id[i * 2U + 1U] = (uint8_t)hex[cob_id[i] & 0x0f];
    }
    *argument = BL6178_ARGUMENT_BASE; /* Vendor fallback when COB ID has no match. */
    for (size_t i = 0; i < info->argument_count; ++i)
    {
        size_t offset = size - (info->argument_count - i) * BL6178_ARGUMENT_SIZE;

        if (memcmp(data + offset + BL6178_COB_ID_OFFSET, ascii_id, sizeof(ascii_id)) == 0)
        {
            *argument = offset;
            break;
        }
    }
    return 0;
}

static int bl6178_download(const struct bl6178_bootloader_io *io,
                           const struct bl6178_fw_image *image)
{
    const uint8_t erase[] = {0x09, 0xf6};
    uint8_t block[BL6178_FLASH_WRITE_SIZE];
    int ret = bl6178_enter_update(io);

    if (ret != 0)
    {
        return ret;
    }
    ret = io->write(io->context, erase, sizeof(erase));
    if (ret != 0)
    {
        return ret;
    }
    io->sleep_ms(io->context, 50);
    for (size_t address = 0; address < image->size;)
    {
        size_t count = image->size - address;

        if (count > sizeof(block))
        {
            count = sizeof(block);
        }
        /* Keep the vendor's separate write boundaries around the four marker bytes. */
        if (address < BL6178_VERIFY_OFFSET && count > BL6178_VERIFY_OFFSET - address)
        {
            count = BL6178_VERIFY_OFFSET - address;
        }
        else if (address == BL6178_VERIFY_OFFSET)
        {
            count = 4;
        }
        for (size_t i = 0; i < count; ++i)
        {
            size_t offset = address + i;

            block[i] = offset == BL6178_VERIFY_OFFSET || offset == BL6178_VERIFY_OFFSET + 1U
                           ? 0xff : bl6178_image_byte(image, offset);
        }
        ret = bl6178_flash_write(io, address, block, count);
        if (ret != 0)
        {
            return ret;
        }
        address += count;
        io->sleep_ms(io->context, 5);
    }
    io->sleep_ms(io->context, 50);
    return bl6178_exit_update(io);
}

static int bl6178_commit_marker(const struct bl6178_bootloader_io *io,
                               const struct bl6178_fw_image *image)
{
    uint8_t marker[] = {bl6178_image_byte(image, BL6178_VERIFY_OFFSET),
                         bl6178_image_byte(image, BL6178_VERIFY_OFFSET + 1U)};
    uint8_t actual[2];
    int ret = bl6178_enter_update(io);

    if (ret != 0)
    {
        return ret;
    }
    for (unsigned int i = 0; i < 3U; ++i)
    {
        ret = bl6178_flash_write(io, BL6178_VERIFY_OFFSET, marker, sizeof(marker));
        if (ret != 0)
        {
            continue;
        }
        io->sleep_ms(io->context, 10);
        ret = bl6178_flash_read_marker(io, actual);
        if (ret == 0 && memcmp(marker, actual, sizeof(marker)) == 0)
        {
            return bl6178_exit_update(io);
        }
        if (ret == 0)
        {
            ret = -EBADMSG;
        }
    }
    return ret;
}

static int bl6178_program(const struct bl6178_bootloader_io *io,
                          const struct bl6178_fw_image *image, struct bl6178_fw_report *report)
{
    uint16_t pending_checksum = bl6178_image_checksum(image, true);
    int ret = -EIO;

    for (unsigned int i = 0; i < BL6178_UPDATE_ATTEMPTS; ++i)
    {
        ++report->attempts;
        ret = bl6178_download(io, image);
        if (ret == 0)
        {
            ret = bl6178_device_checksum(io, &report->device_checksum);
        }
        if (ret == 0 && report->device_checksum != pending_checksum)
        {
            ret = -EBADMSG;
        }
        if (ret == 0)
        {
            ret = bl6178_commit_marker(io, image);
        }
        if (ret == 0)
        {
            ret = bl6178_device_checksum(io, &report->device_checksum);
        }
        if (ret == 0 && report->device_checksum != report->image_checksum)
        {
            ret = -EBADMSG;
        }
        if (ret == 0)
        {
            report->updated = true;
            return 0;
        }
        /* Start the next attempt in runtime mode even after a partial command. */
        report->cleanup_error = bl6178_exit_update(io);
        if (report->cleanup_error != 0)
        {
            return ret;
        }
    }
    return ret;
}

static int bl6178_read_version(const struct bl6178_bootloader_io *io,
                              struct bl6178_fw_version *version)
{
    uint8_t data[3];
    int ret = io->read_reg(io->context, 0xb6, data, sizeof(data));

    if (ret == 0)
    {
        *version = (struct bl6178_fw_version){data[0], data[1], data[2]};
    }
    return ret;
}

int bl6178_bootloader_update(const struct bl6178_bootloader_io *io,
                             const uint8_t *data, size_t size, bool force,
                             struct bl6178_fw_report *report)
{
    struct bl6178_fw_report local_report = {0};
    struct bl6178_fw_info info;
    struct bl6178_fw_image image = {data, 0, BL6178_ARGUMENT_BASE};
    const uint8_t chip_command[] = {0x0a, 0xf5, 0xe7};
    uint8_t chip_id = 0;
    uint8_t protect = 0;
    uint8_t marker[2] = {0};
    bool blank;
    int ret;

    if (report == NULL)
    {
        report = &local_report;
    }
    memset(report, 0, sizeof(*report));
    ret = bl6178_bootloader_inspect(data, size, &info);
    if (ret != 0 || io == NULL || io->write == NULL || io->read_reg == NULL ||
        io->reset == NULL || io->sleep_ms == NULL)
    {
        return -EINVAL;
    }
    image.size = info.download_size;
    ret = io->reset(io->context);
    if (ret != 0)
    {
        return ret;
    }
    /* Unlike the reference's unsigned error variable, retain probe failures. */
    ret = io->read_reg(io->context, 0xee, &protect, 1);
    if (ret != 0 || protect == 0x55)
    {
        return ret != 0 ? ret : -EACCES;
    }
    ret = bl6178_read_version(io, &report->runtime_version);
    if (ret != 0)
    {
        return ret;
    }
    blank = report->runtime_version.firmware == 0 || report->runtime_version.firmware == 0xff ||
            report->runtime_version.firmware == 0xb6;

    ret = bl6178_enter_update(io);
    if (ret == 0)
    {
        ret = io->write(io->context, chip_command, sizeof(chip_command));
    }
    if (ret == 0)
    {
        ret = io->read_reg(io->context, 0x00, &chip_id, 1);
    }
    if (ret == 0 && chip_id != 0x23)
    {
        ret = -ENODEV;
    }
    if (ret == 0)
    {
        ret = bl6178_flash_read_marker(io, marker);
    }
    report->cleanup_error = bl6178_exit_update(io);
    if (ret != 0 || report->cleanup_error != 0)
    {
        return ret != 0 ? ret : report->cleanup_error;
    }
    blank = blank || memcmp(marker, data + BL6178_VERIFY_OFFSET, sizeof(marker)) != 0;

    for (unsigned int pass = 0; pass < 2U; ++pass)
    {
        if (info.cob && !blank)
        {
            ret = bl6178_select_argument(io, data, size, &info, &image.argument_offset);
            if (ret != 0)
            {
                return ret;
            }
        }
        report->argument_offset = image.argument_offset;
        report->image_version = bl6178_image_version(data, image.argument_offset);
        report->image_checksum = bl6178_image_checksum(&image, false);
        bool needed = force || blank;

        if (!needed)
        {
            ret = bl6178_device_checksum(io, &report->device_checksum);
            if (ret != 0)
            {
                return ret;
            }
            needed = report->runtime_version.firmware != report->image_version.firmware ||
                     report->runtime_version.argument != report->image_version.argument ||
                     report->device_checksum != report->image_checksum;
        }
        if (needed)
        {
            ret = bl6178_program(io, &image, report);
            if (ret != 0)
            {
                /* A final reset/exit is attempted on every programming failure. */
                int cleanup = bl6178_exit_update(io);

                if (cleanup != 0)
                {
                    report->cleanup_error = cleanup;
                }
                return ret;
            }
            ret = bl6178_read_version(io, &report->runtime_version);
            if (ret != 0)
            {
                return ret;
            }
            if (report->runtime_version.firmware != report->image_version.firmware ||
                report->runtime_version.argument != report->image_version.argument)
            {
                return -EBADMSG;
            }
        }
        if (!info.cob || !blank)
        {
            break;
        }
        blank = false; /* Blank COB: boot default image, then select by the live COB ID. */
        force = false;
    }
    return 0;
}
