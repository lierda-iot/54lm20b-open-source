#include <opensdk/aliro.h>
#include <time_utils/time_utils.h>
#include <ctime>

#if defined(CONFIG_CHIP)
namespace DoorLock::TimeUtils::Matter {
std::optional<Aliro::Time> GetCurrentTime();
std::optional<uint32_t> GetCurrentUnixTime();
}
#endif

namespace {
sdk_aliro_time_provider time_provider;
void *time_context;
}

void sdk_aliro_set_time_provider(sdk_aliro_time_provider provider, void *user_data)
{
    time_context = user_data;
    time_provider = provider;
}

namespace DoorLock::TimeUtils {
std::optional<uint32_t> GetCurrentUnixTime()
{
    if (time_provider) {
        uint32_t seconds;
        return time_provider(&seconds, time_context) ? std::optional<uint32_t>(seconds) : std::nullopt;
    }
#if defined(CONFIG_CHIP)
    return Matter::GetCurrentUnixTime();
#else
    return std::nullopt;
#endif
}

std::optional<Aliro::Time> GetCurrentTime()
{
    if (time_provider) {
        auto seconds = GetCurrentUnixTime();
        if (!seconds) {
            return std::nullopt;
        }
        time_t epoch = *seconds;
        struct tm calendar;
        if (!gmtime_r(&epoch, &calendar)) {
            return std::nullopt;
        }
        return Aliro::Time(calendar.tm_year + 1900, calendar.tm_mon + 1, calendar.tm_mday,
                          calendar.tm_hour, calendar.tm_min, calendar.tm_sec);
    }
#if defined(CONFIG_CHIP)
    return Matter::GetCurrentTime();
#else
    return std::nullopt;
#endif
}
}
