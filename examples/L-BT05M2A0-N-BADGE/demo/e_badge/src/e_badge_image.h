#ifndef E_BADGE_IMAGE_H
#define E_BADGE_IMAGE_H
/**
 * @brief Register the lossless row-RLE decoder used by the badge icons.
 * @return 0 on success (including repeated calls), -ENOMEM on allocation failure.
 * @pre LVGL has been initialized and remains alive for the UI lifetime.
 * @note Call only on the LVGL thread. Decoding uses the LVGL line buffer;
 * no full-image allocation or external compression library is required.
 */
int e_badge_image_init(void);
#endif
