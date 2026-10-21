#include <cassert>
#include "../../subsys/aliro/time_utils/src/time_utils.cpp"

#if defined(CONFIG_CHIP)
namespace DoorLock::TimeUtils::Matter {
std::optional<uint32_t> GetCurrentUnixTime() { return 7; }
std::optional<Aliro::Time> GetCurrentTime() { return Aliro::Time(2026, 10, 19, 0, 0, 0); }
}
#endif

static bool provider(uint32_t *seconds, void *context)
{
    if (!context) {
        return false;
    }
    *seconds = *static_cast<uint32_t *>(context);
    return true;
}

int main()
{
    using namespace DoorLock::TimeUtils;
    uint32_t seconds = 1709164800; // 2024-02-29 00:00:00 UTC.
    sdk_aliro_set_time_provider(provider, &seconds);
    assert(GetCurrentUnixTime() == seconds);
    assert(GetCurrentTime() == Aliro::Time(2024, 2, 29, 0, 0, 0));
    seconds = 0;
    assert(GetCurrentTime() == Aliro::Time(1970, 1, 1, 0, 0, 0));
    sdk_aliro_set_time_provider(provider, nullptr);
    assert(!GetCurrentUnixTime() && !GetCurrentTime());
    sdk_aliro_set_time_provider(nullptr, nullptr);
#if defined(CONFIG_CHIP)
    assert(GetCurrentUnixTime() == 7);
    assert(GetCurrentTime() == Aliro::Time(2026, 10, 19, 0, 0, 0));
#else
    assert(!GetCurrentUnixTime() && !GetCurrentTime());
#endif
}
