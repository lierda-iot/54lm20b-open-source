#include "e_badge_image.h"
#include "lvgl.h"
#include <errno.h>
#include <string.h>

#if LV_COLOR_DEPTH != 16 || LV_COLOR_16_SWAP != 0
#error "Badge RLE icons require native RGB565 and LV_COLOR_16_SWAP=0"
#endif

#define E_BADGE_RLE_HEADER 12U
#define E_BADGE_ICON_MAX_SIDE 144U
static lv_img_decoder_t *e_badge_image_decoder;

static uint16_t e_badge_image_le16(const uint8_t *p)
{
    return (uint16_t)p[0] | (uint16_t)p[1] << 8;
}
static uint32_t e_badge_image_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static uint32_t e_badge_image_row(const lv_img_dsc_t *image, unsigned int y)
{
    return e_badge_image_le32(image->data + E_BADGE_RLE_HEADER + y * 4U);
}
/* Reject non-RLE sources without interfering with LVGL's built-in decoder.
 * Width/height are bounded before calculating table offsets. */
static const lv_img_dsc_t *e_badge_image_source(const void *source)
{
    if (!source || lv_img_src_get_type(source) != LV_IMG_SRC_VARIABLE)
        return NULL;
    const lv_img_dsc_t *image = source;
    if (image->header.cf != LV_IMG_CF_RAW_ALPHA || !image->data || image->data_size < E_BADGE_RLE_HEADER ||
        memcmp(image->data, "EBR1", 4))
        return NULL;
    unsigned int width = e_badge_image_le16(image->data + 4);
    unsigned int height = e_badge_image_le16(image->data + 6);
    if (!width || !height || width > E_BADGE_ICON_MAX_SIDE || height > E_BADGE_ICON_MAX_SIDE ||
        width != image->header.w || height != image->header.h ||
        e_badge_image_le32(image->data + 8) != image->data_size)
        return NULL;
    uint32_t first = E_BADGE_RLE_HEADER + (height + 1U) * 4U;
    if (first > image->data_size || e_badge_image_row(image, 0) != first ||
        e_badge_image_row(image, height) != image->data_size)
        return NULL;
    return image;
}
static lv_res_t e_badge_image_info(lv_img_decoder_t *decoder, const void *source, lv_img_header_t *header)
{
    (void)decoder;
    const lv_img_dsc_t *image = e_badge_image_source(source);
    if (!image)
        return LV_RES_INV;
    *header = image->header;
    header->cf = LV_IMG_CF_TRUE_COLOR_ALPHA;
    return LV_RES_OK;
}
static lv_res_t e_badge_image_open(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *dsc)
{
    (void)decoder;
    const lv_img_dsc_t *image = e_badge_image_source(dsc->src);
    if (!image)
        return LV_RES_INV;
    /* Validate every row before exposing any pixels. Data stays immutable
     * in program Flash for the lifetime of this decoding session. */
    uint32_t start = e_badge_image_row(image, 0);
    for (unsigned int y = 0; y < image->header.h; ++y)
    {
        uint32_t end = e_badge_image_row(image, y + 1);
        if (end <= start || end > image->data_size || (end - start) % 4U)
            return LV_RES_INV;
        unsigned int pixels = 0;
        for (uint32_t pos = start; pos < end; pos += 4U)
        {
            unsigned int count = image->data[pos];
            if (!count || count > image->header.w - pixels)
                return LV_RES_INV;
            pixels += count;
        }
        if (pixels != image->header.w)
            return LV_RES_INV;
        start = end;
    }
    dsc->img_data = NULL;
    dsc->user_data = (void *)image;
    return LV_RES_OK;
}
static lv_res_t e_badge_image_read_line(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *dsc, lv_coord_t x,
                                        lv_coord_t y, lv_coord_t len, uint8_t *out)
{
    (void)decoder;
    const lv_img_dsc_t *image = dsc->user_data;
    if (!image || !out || x < 0 || y < 0 || len <= 0 || y >= image->header.h || x >= image->header.w ||
        len > image->header.w - x)
        return LV_RES_INV;
    uint32_t start = e_badge_image_row(image, y);
    uint32_t end = e_badge_image_row(image, y + 1);
    unsigned int column = 0;
    unsigned int limit = (unsigned int)x + len;
    for (uint32_t pos = start; pos < end; pos += 4U)
    {
        unsigned int next = column + image->data[pos];
        unsigned int first = LV_MAX(column, (unsigned int)x);
        unsigned int last = LV_MIN(next, limit);
        for (unsigned int pixel = first; pixel < last; ++pixel)
        {
            memcpy(out, image->data + pos + 1U, 3U);
            out += 3;
        }
        column = next;
        if (column >= limit)
            return LV_RES_OK;
    }
    return LV_RES_INV;
}
int e_badge_image_init(void)
{
    if (e_badge_image_decoder)
        return 0;
    lv_img_decoder_t *decoder = lv_img_decoder_create();
    if (!decoder)
        return -ENOMEM;
    lv_img_decoder_set_info_cb(decoder, e_badge_image_info);
    lv_img_decoder_set_open_cb(decoder, e_badge_image_open);
    lv_img_decoder_set_read_line_cb(decoder, e_badge_image_read_line);
    e_badge_image_decoder = decoder;
    return 0;
}
