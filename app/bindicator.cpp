// ABOUTME: Bindicator state machine implementation
// ABOUTME: Manages state transitions, persistence, and reset logic
#include "bindicator.h"
#include "services/json_utils.h"
#include <sstream>

static const char* KEY_DEVICE_STATE = "device_state";
static const char* KEY_DUE_BIN_TYPES = "due_bin_types";

static std::string serialiseBins(const std::vector<BinType>& bins) {
    std::ostringstream ss;
    ss << "[";
    for (size_t i = 0; i < bins.size(); i++) {
        if (i > 0) ss << ",";
        ss << "{\"name\":\"" << bins[i].name
           << "\",\"pattern\":\"" << bins[i].pattern
           << "\",\"r\":" << (int)bins[i].colour.r
           << ",\"g\":" << (int)bins[i].colour.g
           << ",\"b\":" << (int)bins[i].colour.b << "}";
    }
    ss << "]";
    return ss.str();
}

static std::vector<BinType> parseBins(const std::string& jsonStr) {
    std::vector<BinType> result;
    size_t pos = 0;
    while ((pos = jsonStr.find("{", pos)) != std::string::npos) {
        BinType bt;
        bt.name = json::extractString(jsonStr, "name", pos);
        bt.pattern = json::extractString(jsonStr, "pattern", pos);
        bt.colour = Colour(json::extractInt(jsonStr, "r", pos),
                           json::extractInt(jsonStr, "g", pos),
                           json::extractInt(jsonStr, "b", pos));

        size_t objEnd = jsonStr.find("}", pos);
        if (objEnd == std::string::npos) break;
        pos = objEnd + 1;

        if (!bt.name.empty()) result.push_back(bt);
    }
    return result;
}

Bindicator::Bindicator(Clock& clock, ConfigService& config, Storage& storage)
    : clock_(clock), config_(config), storage_(storage) {}

void Bindicator::transitionTo(BindicatorState state,
                               const std::vector<BinType>& binTypes) {
    state_ = state;
    if (state == BindicatorState::BIN_DUE) {
        dueBins_ = binTypes;
    }
    persist();
}

void Bindicator::markBinsDone() {
    if (state_ != BindicatorState::BIN_DUE) return;
    state_ = BindicatorState::COMPLETED;
    persist();
}

void Bindicator::undoBinsDone() {
    if (state_ != BindicatorState::COMPLETED) return;
    state_ = BindicatorState::BIN_DUE;
    persist();
}

bool Bindicator::shouldReset() const {
    if (state_ != BindicatorState::COMPLETED) return false;
    return clock_.localNow().hour >= config_.getResetHour();
}

void Bindicator::restore() {
    std::string stateStr = storage_.getString(KEY_DEVICE_STATE);
    if (!stateStr.empty()) {
        state_ = stringToState(stateStr.c_str());
    }
    std::string binsJson = storage_.getString(KEY_DUE_BIN_TYPES);
    if (!binsJson.empty()) {
        dueBins_ = parseBins(binsJson);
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
    storage_.putString(KEY_DUE_BIN_TYPES, serialiseBins(dueBins_));
}
