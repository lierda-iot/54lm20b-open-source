#include <cassert>
#include <cstring>
#include "../src/sdk_aliro.cpp"

static int init_result, start_result, stop_result;
static int init_calls, start_calls, stop_calls, clear_calls, events;
static bool provisioned;
int AliroInit() { ++init_calls; return init_result; }
int AliroStart() { ++start_calls; return start_result; }
int AliroStop() { ++stop_calls; return stop_result; }
void ClearStorageAliro(bool) { ++clear_calls; }
namespace DoorLock::ReaderStorage {
bool IsIdentifierSet() { return provisioned; }
bool IsPrivateKeySet() { return provisioned; }
}
static void callback(sdk_aliro_state next, int error, void *context)
{
    assert(context == &events);
    assert(sdk_aliro_get_state() == next); // Must be called after unlocking.
    assert((next == SDK_ALIRO_FAILED) == (error != 0));
    ++events;
}
int main(int argc, char **argv)
{
    assert(argc == 2);
    assert(sdk_aliro_start() == -EACCES);
    assert(sdk_aliro_clear_storage(false) == -EBUSY && clear_calls == 0);
    assert(sdk_aliro_stop() == 0 && stop_calls == 0);
    sdk_aliro_set_event_callback(callback, &events);
    if (!std::strcmp(argv[1], "init_failure")) {
        init_result = 1;
        assert(sdk_aliro_init() == -EIO);
        assert(sdk_aliro_init() == -EIO && init_calls == 1);
        assert(events == 1 && sdk_aliro_start() == -EACCES);
        return 0;
    }
    assert(sdk_aliro_init() == 0);
    assert(sdk_aliro_init() == 0 && init_calls == 1 && events == 1);
    assert(sdk_aliro_start() == -ENODATA && start_calls == 0);
    provisioned = true;
    if (!std::strcmp(argv[1], "start_failure")) {
        start_result = 1;
        assert(sdk_aliro_start() == -EIO && stop_calls == 1);
        assert(sdk_aliro_get_state() == SDK_ALIRO_FAILED);
        assert(sdk_aliro_init() == -EIO && init_calls == 1);
        return 0;
    }
    assert(sdk_aliro_start() == 0 && start_calls == 1);
    assert(sdk_aliro_start() == 0 && start_calls == 1);
    assert(sdk_aliro_clear_storage(false) == -EBUSY && clear_calls == 0);
    if (!std::strcmp(argv[1], "stop_failure")) {
        stop_result = 1;
        assert(sdk_aliro_stop() == -EIO);
        assert(sdk_aliro_get_state() == SDK_ALIRO_FAILED);
        return 0;
    }
    assert(sdk_aliro_stop() == 0 && stop_calls == 1);
    assert(sdk_aliro_stop() == 0 && stop_calls == 1);
    assert(sdk_aliro_clear_storage(true) == 0 && clear_calls == 1);
    assert(events == 3 && sdk_aliro_get_state() == SDK_ALIRO_READY);
    sdk_aliro_set_event_callback(nullptr, nullptr);
}
