#ifndef E_BADGE_ALBUM_IMAGE_H
#define E_BADGE_ALBUM_IMAGE_H
#include "e_badge_album_codec.h"
#define EB_ALBUM_IMAGE_MAGIC 0x31414245U
struct eb_album_image
{
    uint32_t magic;
    struct eb_album_frame frame;
};
int e_badge_album_image_init(void);
#endif
