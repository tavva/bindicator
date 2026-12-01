// ABOUTME: Bindicator state machine implementation
// ABOUTME: Manages state transitions, persistence, and reset boundary logic
#include "src/app/bindicator.h"
#include "src/services/bin_type_json.h"
#include <cstdlib>
#include <ctime>

namespace bindicator {

// All storage keys <= 15 chars for ESP32 NVS compatibility
static const char* KEY_DEVICE_STATE = "device_state";
static const char* KEY_DUE_BIN_TYPES = "due_bin_types";
static const char* KEY_COMPLETED_AT = "completed_at";
static const char* KEY_COMPLETED_DAY = "completed_day";
static const char* KEY_COMPLETED_HR = "completed_hr";

static int64_t parseInt64(const std::string& str, int64_t fallback = 0) {
    if (str.empty()) return fallback;
    char* end = nullptr;
    long long val = std::strtoll(str.c_str(), &end, 10);
    if (end == str.c_str() || *end != '\0') return fallback;
    return static_cast<int64_t>(val);
}

// Howard Hinnant's civil-to-days algorithm (days since 1970-01-01)
int64_t Bindicator::daysFromCivil(int year, int month, int day) {
    int64_t y = year - (month <= 2 ? 1 : 0);
    int64_t era = (y >= 0 ? y : y - 399) / 400;
    uint64_t yoe = static_cast<uint64_t>(y - era * 400);
    uint64_t m = static_cast<uint64_t>(month);
    uint64_t d = static_cast<uint64_t>(day);
    uint64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    uint64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

Bindicator::Bindicator(Clock& clock, ConfigService& config, Storage& storage)
    : clock_(clock), config_(config), storage_(storage) {}

void Bindicator::transitionTo(BindicatorState state,
                               const std::vector<BinType>& binTypes) {
    state_ = state;
    if (state == BindicatorState::BIN_DUE) {
        dueBins_ = binTypes;
    } else if (state == BindicatorState::IDLE || state == BindicatorState::SETUP) {
        dueBins_.clear();
    }
    if (state != BindicatorState::COMPLETED) {
        completedAt_ = 0;
        completedDay_ = 0;
        completedHour_ = -1;
    }
    persist();
}

void Bindicator::markBinsDone() {
    if (state_ != BindicatorState::BIN_DUE) return;
    state_ = BindicatorState::COMPLETED;
    completedAt_ = clock_.now();
    LocalTime local = clock_.localNow();
    completedDay_ = daysFromCivil(local.year, local.month, local.day);
    completedHour_ = local.hour;
    persist();
}

void Bindicator::undoBinsDone() {
    if (state_ != BindicatorState::COMPLETED) return;
    state_ = BindicatorState::BIN_DUE;
    completedAt_ = 0;
    completedDay_ = 0;
    completedHour_ = -1;
    persist();
}

bool Bindicator::shouldReset() const {
    if (state_ != BindicatorState::COMPLETED) return false;

    int resetHour = config_.getResetHour();
    LocalTime now = clock_.localNow();
    int64_t nowDay = daysFromCivil(now.year, now.month, now.day);

    // If completion day/hour weren't recorded (e.g., corrupted state), fall back to reset hour
    if (completedHour_ < 0) {
        return now.hour >= resetHour;
    }

    // If marked done before resetHour (e.g. 01:00 when reset is 03:00),
    // the next reset boundary is today at resetHour.
    // Otherwise (e.g. 19:00), the next reset boundary is tomorrow at resetHour.
    int64_t resetDay = (completedHour_ < resetHour) ? completedDay_ : (completedDay_ + 1);
    return (nowDay > resetDay) || (nowDay == resetDay && now.hour >= resetHour);
}

void Bindicator::restore() {
    std::string stateStr = storage_.getString(KEY_DEVICE_STATE);
    if (!stateStr.empty()) {
        state_ = stringToState(stateStr.c_str());
    }
    std::string binsJson = storage_.getString(KEY_DUE_BIN_TYPES);
    if (!binsJson.empty()) {
        bool ok = false;
        auto parsed = bin_type_json::parse(binsJson, &ok);
        if (ok) {
            dueBins_ = parsed;
        }
    }

    completedAt_ = static_cast<time_t>(parseInt64(storage_.getString(KEY_COMPLETED_AT), 0));
    std::string dayStr = storage_.getString(KEY_COMPLETED_DAY);
    std::string hrStr = storage_.getString(KEY_COMPLETED_HR);
    if (!dayStr.empty() && !hrStr.empty()) {
        completedDay_ = parseInt64(dayStr, 0);
        completedHour_ = static_cast<int>(parseInt64(hrStr, -1));
    } else if (completedAt_ > 0) {
        // Legacy migration fallback: derive local completion day/hour from completed_at
        struct tm tmBuf = {};
        if (localtime_r(&completedAt_, &tmBuf) != nullptr) {
            completedDay_ = daysFromCivil(tmBuf.tm_year + 1900,
                                          tmBuf.tm_mon + 1,
                                          tmBuf.tm_mday);
            completedHour_ = tmBuf.tm_hour;
        }
    }
}

BindicatorState Bindicator::getState() const {
    return state_;
}

std::vector<BinType> Bindicator::getDueBins() const {
    return dueBins_;
}

void Bindicator::persist() {
    storage_.putString(KEY_DEVICE_STATE, stateToString(state_));
    storage_.putString(KEY_DUE_BIN_TYPES, bin_type_json::serialise(dueBins_));
    if (state_ == BindicatorState::COMPLETED) {
        storage_.putString(KEY_COMPLETED_AT, std::to_string(static_cast<long long>(completedAt_)));
        storage_.putString(KEY_COMPLETED_DAY, std::to_string(static_cast<long long>(completedDay_)));
        storage_.putString(KEY_COMPLETED_HR, std::to_string(completedHour_));
    } else {
        storage_.remove(KEY_COMPLETED_AT);
        storage_.remove(KEY_COMPLETED_DAY);
        storage_.remove(KEY_COMPLETED_HR);
    }
}

}  // namespace bindicator
