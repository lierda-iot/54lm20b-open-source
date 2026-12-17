#ifndef E_BADGE_ALBUM_SERVICE_H
#define E_BADGE_ALBUM_SERVICE_H
#include "e_badge_album_codec.h"
enum eb_album_command { EB_ALBUM_INFO = 32, EB_ALBUM_BEGIN, EB_ALBUM_DATA_CMD, EB_ALBUM_END, EB_ALBUM_ABORT,
                        EB_ALBUM_LAYOUT };
struct eb_album_state
{
    struct eb_album_frame frame;
    uint32_t serial, index, count;
    int64_t present_at_ms;
    uint32_t decode_us;
    int error;
    bool ready, viewing, importing, closed, owned, committed, legacy, finished;
    char name[48];
};
void e_badge_album_service_init(void);
void e_badge_album_snapshot(struct eb_album_state *);
/* UI acquired workspace before open. Close is asynchronous and cancels decode. */
int e_badge_album_service_open(unsigned index, uint16_t background);
void e_badge_album_service_close(void);
/* Cancel viewing and poll until all active imports have completed. */
bool e_badge_album_service_shutdown(void);
void e_badge_album_frame_ack(uint32_t serial, uint32_t refresh_us);
/* UI holds this from snapshot through synchronous LVGL flush. */
void e_badge_album_frame_lock(void);
void e_badge_album_frame_unlock(void);
int e_badge_album_transfer(uint8_t, const uint8_t *, size_t, uint32_t *, uint32_t *);
#endif
