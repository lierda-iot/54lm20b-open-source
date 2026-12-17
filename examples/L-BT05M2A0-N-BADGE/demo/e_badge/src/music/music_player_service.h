#ifndef MUSIC_PLAYER_SERVICE_H
#define MUSIC_PLAYER_SERVICE_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
enum music_player_phase { MUSIC_LOADING, MUSIC_EMPTY, MUSIC_READY, MUSIC_PLAYING,
                          MUSIC_IMPORTING, MUSIC_PAUSED, MUSIC_ERROR };
struct music_player_state {
    enum music_player_phase phase;
    uint32_t elapsed_ms, duration_ms, progress;
    int error;
    bool ready, owned, repeat;
};
enum music_player_command { MUSIC_INFO=1, MUSIC_BEGIN, MUSIC_DATA, MUSIC_END,
                            MUSIC_ABORT, MUSIC_PLAY, MUSIC_STOP, MUSIC_TOGGLE, MUSIC_RESTART, MUSIC_PAUSE, MUSIC_LOOP };
struct music_player_platform {
    void *context;
    int (*acquire)(void *);
    void (*release)(void *);
    int (*can_import)(void *, uint32_t flags);
};
void music_player_service_init_with_platform(const struct music_player_platform *);
void music_player_service_init(void);
/* Stop audio and poll for completion of the current Flash transaction. */
bool music_player_service_shutdown(void);
void music_player_service_snapshot(struct music_player_state *);
/* UI commands are nonblocking; all Flash/Codec work runs in one owner thread. */
int music_player_service_action(enum music_player_command);
/* Importer is a single synchronous caller. Payload remains valid until return. */
int music_player_service_import(uint8_t command, const uint8_t *data, size_t size,
                                 uint32_t *arg, uint32_t *extra);
void music_player_usb_start(void);
void music_player_usb_shutdown(void);
#endif
