#include <opensdk/aliro.h>
#include "aliro/init.h"
#include <reader_storage/reader.h>
#include <psa/crypto.h>
#include <zephyr/kernel.h>
#include <cerrno>
#include <cstdlib>

namespace {
K_MUTEX_DEFINE(lifecycle_mutex);
sdk_aliro_state state = SDK_ALIRO_UNINITIALIZED;
sdk_aliro_event_callback event_callback;
void *event_context;

int complete(int result, sdk_aliro_state next)
{
    state = next;
    auto callback = event_callback;
    auto context = event_context;
    k_mutex_unlock(&lifecycle_mutex);
    if (callback) {
        callback(next, result, context);
    }
    return result;
}
} // namespace

void sdk_aliro_set_event_callback(sdk_aliro_event_callback callback, void *user_data)
{
    k_mutex_lock(&lifecycle_mutex, K_FOREVER);
    event_callback = callback;
    event_context = user_data;
    k_mutex_unlock(&lifecycle_mutex);
}

int sdk_aliro_init(void)
{
    k_mutex_lock(&lifecycle_mutex, K_FOREVER);
    if (state == SDK_ALIRO_READY || state == SDK_ALIRO_RUNNING) {
        k_mutex_unlock(&lifecycle_mutex);
        return 0;
    }
    // Vendor initialization is not transactional; do not retry partial init.
    if (state == SDK_ALIRO_FAILED) {
        k_mutex_unlock(&lifecycle_mutex);
        return -EIO;
    }
    int result = psa_crypto_init() == PSA_SUCCESS && AliroInit() == EXIT_SUCCESS ? 0 : -EIO;
    return complete(result, result ? SDK_ALIRO_FAILED : SDK_ALIRO_READY);
}

int sdk_aliro_start(void)
{
    k_mutex_lock(&lifecycle_mutex, K_FOREVER);
    if (state == SDK_ALIRO_RUNNING) {
        k_mutex_unlock(&lifecycle_mutex);
        return 0;
    }
    if (state != SDK_ALIRO_READY) {
        k_mutex_unlock(&lifecycle_mutex);
        return -EACCES;
    }
    if (!DoorLock::ReaderStorage::IsIdentifierSet() || !DoorLock::ReaderStorage::IsPrivateKeySet()) {
        k_mutex_unlock(&lifecycle_mutex);
        return -ENODATA;
    }
    int result = AliroStart() == EXIT_SUCCESS ? 0 : -EIO;
    if (result) {
        AliroStop(); // Roll back transports already started by the vendor glue.
    }
    return complete(result, result ? SDK_ALIRO_FAILED : SDK_ALIRO_RUNNING);
}

int sdk_aliro_stop(void)
{
    k_mutex_lock(&lifecycle_mutex, K_FOREVER);
    if (state == SDK_ALIRO_UNINITIALIZED || state == SDK_ALIRO_READY) {
        k_mutex_unlock(&lifecycle_mutex);
        return 0;
    }
    bool was_failed = state == SDK_ALIRO_FAILED;
    int result = AliroStop() == EXIT_SUCCESS ? 0 : -EIO;
    return complete(result, result || was_failed ? SDK_ALIRO_FAILED : SDK_ALIRO_READY);
}

sdk_aliro_state sdk_aliro_get_state(void)
{
    k_mutex_lock(&lifecycle_mutex, K_FOREVER);
    auto current = state;
    k_mutex_unlock(&lifecycle_mutex);
    return current;
}

int sdk_aliro_clear_storage(bool reinitialize_storage)
{
    k_mutex_lock(&lifecycle_mutex, K_FOREVER);
    if (state != SDK_ALIRO_READY) {
        k_mutex_unlock(&lifecycle_mutex);
        return -EBUSY;
    }
    ClearStorageAliro(reinitialize_storage);
    k_mutex_unlock(&lifecycle_mutex);
    // Vendor ClearStorageAliro returns void; errors are logged by its backends.
    return 0;
}
