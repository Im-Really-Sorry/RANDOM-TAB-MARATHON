#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Label.hpp>

namespace marathon {
    class RolledLevelPopup : public geode::Popup, public LevelDownloadDelegate {
    public:
        static RolledLevelPopup* create();

        void refreshUI();

        // LevelDownloadDelegate
        void levelDownloadFinished(GJGameLevel* level) override;
        void levelDownloadFailed(int id) override;

    protected:
        bool init();
        void update(float dt) override;
        void onClose(cocos2d::CCObject* sender) override;
        void onPlayLevel();
        void onSkipLevel();
        void requestRoll();

    private:
        cocos2d::CCNode* m_cardContainer = nullptr;
        geode::Label* m_streakLabel = nullptr;
        geode::Label* m_bestStreakLabel = nullptr;
        geode::Label* m_timeRemainingLabel = nullptr;
        geode::Label* m_statusLabel = nullptr;
        CCMenuItemSpriteExtra* m_skipBtn = nullptr;
        CCMenuItemSpriteExtra* m_playBtn = nullptr;
        bool m_downloading = false;
        bool m_lastSkipAllowed = true;
        geode::Ref<DailyLevelPage> m_dummyDailyPage = nullptr;
    };
}
