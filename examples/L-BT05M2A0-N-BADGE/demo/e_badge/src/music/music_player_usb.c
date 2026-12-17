#include "music_player_service.h"
#include "music_player_store.h"
#include "e_badge_album_service.h"
#include "e_badge_power.h"
#include "liot_cdc_acm.h"
#include <errno.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/byteorder.h>

static atomic_t usb_stopping;
/* USB CDC packet: MMP3, version:u8, command:u8, length:LE16, seq:LE32,
 * payload, CRC32(version..payload). One response is queued atomically so logs
 * can appear between packets, never inside a response. One RX consumer only. */
static void usb_worker(void *a, void *b, void *c)
{
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    uint8_t packet[12+516+4], cached[28];
    size_t used = 0;
    int64_t last_byte = 0, disconnected_since = 0;
    bool have_cached = false;
    uint32_t last_seq = 0, last_crc = 0, dropped = 0;
    uint8_t last_op = 0, transaction = 0;
    while (!atomic_get(&usb_stopping)) {
        liot_cdc_acm_stats_t stats;
        if (!liot_cdc_acm_get_stats(&stats) && stats.rx_dropped_bytes != dropped) {
            dropped = stats.rx_dropped_bytes;
            used = 0;
        }
        if (used && k_uptime_get()-last_byte > 2000) used = 0;
        size_t got = 0;
        int ret = liot_cdc_acm_read(packet+used, 1, &got);
        if (ret == -ENOTCONN) {
            /* A transient busy readiness check is not a disconnected session. */
            if (!disconnected_since) disconnected_since = k_uptime_get();
            if (k_uptime_get()-disconnected_since > 100) used = 0;
        } else disconnected_since = 0;
        if (ret || !got) { k_msleep(2); continue; }
        ++used;
        last_byte = k_uptime_get();
        if (used <= 4) {
            while (used && memcmp(packet, "MMP3", MIN(used,4))) {
                memmove(packet,packet+1,--used);
            }
            continue;
        }
        if (used < 12) continue;
        uint16_t n = sys_get_le16(packet+6);
        if (packet[4] != 1 || n > 516) { used = 0; continue; }
        if (used < 12U+n+4U) continue;
        uint32_t crc = music_player_crc32(0,packet+4,8U+n);
        if (crc != sys_get_le32(packet+12+n)) { used=0; continue; }
        uint8_t op = packet[5];
        uint32_t seq = sys_get_le32(packet+8);
        if (!(have_cached && op==last_op && seq==last_seq && crc==last_crc)) {
            uint32_t arg=0, extra=0;
            /* Only the owner of an active import keeps running at shutdown. */
            bool continuing = (transaction == MUSIC_BEGIN && op >= MUSIC_DATA && op <= MUSIC_ABORT) ||
                              (transaction == EB_ALBUM_BEGIN && op >= EB_ALBUM_DATA_CMD && op <= EB_ALBUM_ABORT);
            bool blocked = e_badge_power_shutdown_requested() && !continuing;
            int result = blocked ? -EBUSY : op >= MUSIC_INFO && op <= MUSIC_STOP ?
                music_player_service_import(op,packet+12,n,&arg,&extra) :
                op >= EB_ALBUM_INFO && op <= EB_ALBUM_LAYOUT ?
                e_badge_album_transfer(op,packet+12,n,&arg,&extra) : -ENOTSUP;
            if (!result && (op == MUSIC_BEGIN || op == EB_ALBUM_BEGIN)) {
                transaction = op;
            } else if (!result && continuing && op != MUSIC_DATA && op != EB_ALBUM_DATA_CMD) {
                transaction = 0;
            }
            memcpy(cached,"MMP3",4); cached[4]=1; cached[5]=op|0x80;
            sys_put_le16(12,cached+6); sys_put_le32(seq,cached+8);
            sys_put_le32((uint32_t)result,cached+12);
            sys_put_le32(arg,cached+16); sys_put_le32(extra,cached+20);
            sys_put_le32(music_player_crc32(0,cached+4,20),cached+24);
            have_cached=true; last_op=op; last_seq=seq; last_crc=crc;
        }
        int64_t deadline=k_uptime_get()+1000;
        while (liot_cdc_acm_write(cached,sizeof(cached)) && k_uptime_get()<deadline) k_msleep(5);
        used=0;
    }
}
K_THREAD_STACK_DEFINE(usb_stack,4096);
static struct k_thread usb_thread;
void music_player_usb_start(void)
{
    (void)liot_cdc_acm_init();
    k_thread_create(&usb_thread,usb_stack,K_THREAD_STACK_SIZEOF(usb_stack),usb_worker,
                    NULL,NULL,NULL,6,0,K_NO_WAIT);
}

void music_player_usb_shutdown(void)
{
    /* After all Flash commits, let the final reply finish its 1 s enqueue
     * window. A disconnected host must not hold up power-off indefinitely. */
    atomic_set(&usb_stopping, 1);
    (void)k_thread_join(&usb_thread, K_MSEC(1100));
    if (liot_cdc_acm_ready()) {
        (void)liot_cdc_acm_flush(250);
    }
}
