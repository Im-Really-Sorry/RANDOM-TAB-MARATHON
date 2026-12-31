#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include "Models.hpp"

namespace marathon {
    class RunSummaryPopup : public geode::Popup {
    public:
        static RunSummaryPopup* create(RunRecord const& record);

    protected:
        bool init(RunRecord const& record);
    };
}
