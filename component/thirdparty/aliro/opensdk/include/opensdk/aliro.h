#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum sdk_aliro_state {
    SDK_ALIRO_UNINITIALIZED,
    SDK_ALIRO_READY,
    SDK_ALIRO_RUNNING,
    SDK_ALIRO_FAILED,
};

/* Called after a lifecycle operation, outside the internal mutex, in the
 * caller's thread. The callback must not block. user_data remains caller-owned.
 * Register before starting the stack; unregister after stopping producers. */
typedef void (*sdk_aliro_event_callback)(enum sdk_aliro_state state, int error, void *user_data);
void sdk_aliro_set_event_callback(sdk_aliro_event_callback callback, void *user_data);

/* Optional UTC Unix seconds source, configured before init. Returning false
 * means time is unavailable. NULL selects the Matter clock backend.
 * Provider and context must remain valid while the stack is in use. */
typedef bool (*sdk_aliro_time_provider)(uint32_t *unix_seconds, void *user_data);
void sdk_aliro_set_time_provider(sdk_aliro_time_provider provider, void *user_data);

/* Thread context only. Returns 0 on success or a negative errno.
 * Init and start are idempotent; start requires a configured reader identity
 * and private key. NFC/BLE lifecycle operations are serialized. */
int sdk_aliro_init(void);
int sdk_aliro_start(void);
int sdk_aliro_stop(void);
enum sdk_aliro_state sdk_aliro_get_state(void);

/* Explicitly destructive: removes Aliro credentials. Not called by init.
 * The caller must stop the stack and coordinate Matter/credential writers.
 * 0 means cleanup was invoked; vendor backend failures are reported in logs. */
int sdk_aliro_clear_storage(bool reinitialize_storage);

#ifdef __cplusplus
}
#endif
