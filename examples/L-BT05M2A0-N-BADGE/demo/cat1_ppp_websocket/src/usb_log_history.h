#ifndef BADGE_USB_LOG_HISTORY_H
#define BADGE_USB_LOG_HISTORY_H

#include <stdint.h>
#include <string.h>

/* 固定保留开机段，其余空间存放最近的日志。调用方在同一锁下访问。 */
#define USB_LOG_HEAD (16U * 1024U)
#define USB_LOG_TAIL (48U * 1024U)
#define USB_LOG_GAP "\r\n[USB LOG: older data omitted]\r\n"

struct usb_history {
    uint64_t written;
    uint8_t data[USB_LOG_HEAD + USB_LOG_TAIL];
};

struct usb_reader {
    uint64_t pos;
    size_t gap_left;
};

static inline size_t usb_history_offset(uint64_t pos)
{
    return pos < USB_LOG_HEAD ? (size_t)pos :
           USB_LOG_HEAD + (size_t)((pos - USB_LOG_HEAD) % USB_LOG_TAIL);
}

static inline void usb_history_append(struct usb_history *h, const uint8_t *src, size_t len)
{
    while (len) {
        size_t offset = usb_history_offset(h->written);
        size_t room = sizeof(h->data) - offset;
        size_t n = len < room ? len : room;

        memcpy(h->data + offset, src, n);
        h->written += n;
        src += n;
        len -= n;
    }
}

/* 每次仅暴露一段连续数据，按 CDC FIFO 实际接受长度推进读游标。 */
static inline const uint8_t *usb_history_peek(const struct usb_history *h,
                                               struct usb_reader *r, size_t *len)
{
    if (r->pos >= USB_LOG_HEAD && h->written - r->pos > USB_LOG_TAIL) {
        r->pos = h->written - USB_LOG_TAIL;
        if (!r->gap_left) {
            r->gap_left = sizeof(USB_LOG_GAP) - 1;
        }
    }
    if (r->gap_left) {
        *len = r->gap_left;
        return (const uint8_t *)USB_LOG_GAP + sizeof(USB_LOG_GAP) - 1 - r->gap_left;
    }
    size_t offset = usb_history_offset(r->pos);
    size_t end = r->pos < USB_LOG_HEAD ? USB_LOG_HEAD : sizeof(h->data);
    uint64_t available = h->written - r->pos;

    *len = available < end - offset ? (size_t)available : end - offset;
    return *len ? h->data + offset : NULL;
}

static inline void usb_history_consume(struct usb_reader *r, size_t n)
{
    if (r->gap_left) {
        r->gap_left -= n;
    } else {
        r->pos += n;
    }
}

#endif
