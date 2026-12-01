// ABOUTME: Core state machine for the Bindicator device
// ABOUTME: Pure logic — no display, no network, no tasks
#pragma once
#ifndef BINDICATOR_SRC_APP_BINDICATOR_H
#define BINDICATOR_SRC_APP_BINDICATOR_H

#include "src/app/state_provider.h"
#include "src/app/state.h"
#include "src/app/bin_type.h"
#include "src/platform/clock.h"
#include "src/services/config_service.h"
#include "src/platform/storage.h"
#include <ctime>
#include <vector>

namespace bindicator {

class Bindicator : public StateProvider {
public:
    Bindicator(Clock& clock, ConfigService& config, Storage& storage);

    void transitionTo(BindicatorState state,
                      const std::vector<BinType>& binTypes = {});
    void markBinsDone();
    void undoBinsDone();
    bool shouldReset() const;
    void restore();

    BindicatorState getState() const override;
    std::vector<BinType> getDueBins() const override;

    static int64_t daysFromCivil(int year, int month, int day);

private:
    void persist();

    Clock& clock_;
    ConfigService& config_;
    Storage& storage_;

    BindicatorState state_ = BindicatorState::LOADING;
    std::vector<BinType> dueBins_;
    time_t completedAt_ = 0;
    int64_t completedDay_ = 0;
    int completedHour_ = -1;
};

}  // namespace bindicator

#endif  // BINDICATOR_SRC_APP_BINDICATOR_H
