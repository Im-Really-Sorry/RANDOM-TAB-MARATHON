#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>

namespace marathon {
    class MarathonTimerOverlay : public cocos2d::CCNode {
    public:
        static MarathonTimerOverlay* create();
        void refreshDisplay();

    protected:
        bool init() override;
        void update(float dt) override;

    private:
        geode::Label* m_mainTimerLabel = nullptr;
        cocos2d::CCNode* m_splitsContainer = nullptr;
        size_t m_lastSplitCount = static_cast<size_t>(-1);
        std::string m_lastCurrentLevelName;
    };
}
