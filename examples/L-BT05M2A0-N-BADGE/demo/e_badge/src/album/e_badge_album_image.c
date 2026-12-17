#include "e_badge_album_image.h"
#include "lvgl.h"
#include <errno.h>
static lv_img_decoder_t *eb_album_image_decoder;
static const struct eb_album_image *eb_album_image_source(const void *source)
{
    if (!source || lv_img_src_get_type(source) != LV_IMG_SRC_VARIABLE) { return NULL; }
    const lv_img_dsc_t *image = source;
    if (image->header.cf != LV_IMG_CF_RAW || !image->data || image->data_size != sizeof(struct eb_album_image))
    { return NULL; }
    const struct eb_album_image *view = (const void *)image->data;
    if (view->magic != EB_ALBUM_IMAGE_MAGIC || !view->frame.pixels || !image->header.w || !image->header.h ||
        image->header.w > EB_ALBUM_SIDE || image->header.h > EB_ALBUM_SIDE ||
        image->header.w != view->frame.width || image->header.h != view->frame.height) { return NULL; }
    return view;
}
static lv_res_t eb_album_image_info(lv_img_decoder_t *decoder, const void *source, lv_img_header_t *header)
{
    (void)decoder;
    if (!eb_album_image_source(source)) { return LV_RES_INV; }
    *header = ((const lv_img_dsc_t *)source)->header;
    header->cf = LV_IMG_CF_TRUE_COLOR;
    return LV_RES_OK;
}
static lv_res_t eb_album_image_open(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *dsc)
{
    (void)decoder;
    const struct eb_album_image *view = eb_album_image_source(dsc->src);
    if (!view) { return LV_RES_INV; }
    dsc->img_data = NULL;
    dsc->user_data = (void *)view;
    return LV_RES_OK;
}
static lv_res_t eb_album_image_line(lv_img_decoder_t *decoder, lv_img_decoder_dsc_t *dsc,
                                   lv_coord_t x, lv_coord_t y, lv_coord_t length, uint8_t *out)
{
    (void)decoder;
    const struct eb_album_image *view = dsc->user_data;
    if (!view || x < 0 || y < 0 || length <= 0) { return LV_RES_INV; }
    return eb_album_frame_read_line(&view->frame, x, y, length, (uint16_t *)out) ? LV_RES_INV : LV_RES_OK;
}
int e_badge_album_image_init(void)
{
    if (eb_album_image_decoder) { return 0; }
    lv_img_decoder_t *decoder = lv_img_decoder_create();
    if (!decoder) { return -ENOMEM; }
    lv_img_decoder_set_info_cb(decoder, eb_album_image_info);
    lv_img_decoder_set_open_cb(decoder, eb_album_image_open);
    lv_img_decoder_set_read_line_cb(decoder, eb_album_image_line);
    eb_album_image_decoder = decoder;
    return 0;
}
