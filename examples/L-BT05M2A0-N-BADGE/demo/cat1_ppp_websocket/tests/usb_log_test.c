#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "usb_log_history.h"

static struct usb_history history;

int main(void)
{
    struct usb_reader reader = {0};
    const char boot[] = "boot: battery only\r\n";
    const char live[] = "PPP up\r\n";
    size_t size;
    const uint8_t *p;

    usb_history_append(&history, (const uint8_t *)boot, strlen(boot));
    p = usb_history_peek(&history, &reader, &size);
    assert(size == strlen(boot) && !memcmp(p, boot, size));
    usb_history_consume(&reader, 3);
    p = usb_history_peek(&history, &reader, &size);
    assert(size == strlen(boot) - 3 && !memcmp(p, boot + 3, size));
    usb_history_consume(&reader, size);
    assert(!usb_history_peek(&history, &reader, &size));

    usb_history_append(&history, (const uint8_t *)live, strlen(live));
    p = usb_history_peek(&history, &reader, &size);
    assert(size == strlen(live) && !memcmp(p, live, size));
    reader = (struct usb_reader){0};
    p = usb_history_peek(&history, &reader, &size);
    assert(size == strlen(boot) + strlen(live) && !memcmp(p, boot, strlen(boot)));
    puts("PASS: boot replay, partial FIFO, live log and reopen");

    static uint8_t input[USB_LOG_HEAD + USB_LOG_TAIL * 2 + 17];
    for (size_t i = 0; i < sizeof(input); ++i) {
        input[i] = (uint8_t)(i % 251);
    }
    memset(&history, 0, sizeof(history));
    reader = (struct usb_reader){0};
    usb_history_append(&history, input, sizeof(history.data));
    p = usb_history_peek(&history, &reader, &size);
    assert(size == USB_LOG_HEAD && !memcmp(p, input, size));
    usb_history_consume(&reader, size);
    p = usb_history_peek(&history, &reader, &size);
    assert(size == USB_LOG_TAIL && !memcmp(p, input + USB_LOG_HEAD, size));
    usb_history_append(&history, input + sizeof(history.data), sizeof(input) - sizeof(history.data));
    p = usb_history_peek(&history, &reader, &size);
    assert(size == strlen(USB_LOG_GAP) && !memcmp(p, USB_LOG_GAP, size));
    usb_history_consume(&reader, 5);
    p = usb_history_peek(&history, &reader, &size);
    assert(size == strlen(USB_LOG_GAP) - 5 && !memcmp(p, &USB_LOG_GAP[5], size));
    usb_history_consume(&reader, size);
    size_t start = sizeof(input) - USB_LOG_TAIL;
    while ((p = usb_history_peek(&history, &reader, &size)) != NULL) {
        assert(size && start + size <= sizeof(input) && !memcmp(p, input + start, size));
        usb_history_consume(&reader, size);
        start += size;
    }
    assert(start == sizeof(input));
    reader = (struct usb_reader){0};
    p = usb_history_peek(&history, &reader, &size);
    assert(size == USB_LOG_HEAD && !memcmp(p, input, size));
    puts("PASS: full buffer, slow reader, wrap, gap and pinned boot");
    return 0;
}
