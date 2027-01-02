#include "MarathonTimerOverlay.hpp"
#include "MarathonManager.hpp"
#include "AssetConfig.hpp"

using namespace geode::prelude;

namespace marathon {
    MarathonTimerOverlay* MarathonTimerOverlay::create() {
        auto ret = new MarathonTimerOverlay();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool MarathonTimerOverlay::init() {
        if (!CCNode::init()) return false;

        this->setID("marathon-timer-overlay"_spr);
        this->setAnchorPoint({ 0.f, 1.f });
        this->ignoreAnchorPointForPosition(false);
        this->setContentSize({ 200.f, 140.f });

        // Top big timer (matching Timer.jpg concept art)
        m_mainTimerLabel = Label::create("0:00.00", assets::kBodyFont);
        m_mainTimerLabel->setAnchorPoint({ 0.f, 1.f });
        m_mainTimerLabel->setPosition({ 0.f, 140.f });
        m_mainTimerLabel->setScale(0.75f);
        m_mainTimerLabel->setAlignment(Label::Alignment::Left);
        this->addChild(m_mainTimerLabel);

        // Container aligned directly at origin; split rows start right beneath the big timer
        m_splitsContainer = CCNode::create();
        m_splitsContainer->setPosition({ 0.f, 0.f });
        m_splitsContainer->setContentSize({ 200.f, 114.f });
        this->addChild(m_splitsContainer);

        this->scheduleUpdate();
        this->refreshDisplay();
        return true;
    }

    void MarathonTimerOverlay::update(float dt) {
        auto& mgr = MarathonManager::get();
        if (!mgr.isInMarathonPlay()) {
            this->setVisible(false);
            return;
        }

        this->setVisible(true);
        mgr.tick(dt);
        this->refreshDisplay();
    }

    void MarathonTimerOverlay::refreshDisplay() {
        auto& mgr = MarathonManager::get();
        if (!m_mainTimerLabel || !m_splitsContainer) return;

        float timerScale = static_cast<float>(Mod::get()->getSettingValue<double>("timer-scale"));
        this->setScale(std::clamp(timerScale, 0.4f, 2.0f));

        double totalTime = mgr.getTotalTime();
        m_mainTimerLabel->setText(assets::formatTime(totalTime, true));

        // Highlight green when ahead (gaining time vs PB), red when behind (losing time vs PB)
        if (auto delta = mgr.getCurrentDelta(); delta.has_value()) {
            if (delta.value() <= 0.0) {
                m_mainTimerLabel->setColor({ 60, 255, 80 });   // Green: gaining time
            } else {
                m_mainTimerLabel->setColor({ 255, 65, 65 });   // Red: losing time
            }
        } else {
            m_mainTimerLabel->setColor({ 255, 255, 255 });     // Neutral white: no PB yet
        }

        auto const& splits = mgr.getCurrentSplits();
        int maxVisible = static_cast<int>(Mod::get()->getSettingValue<int64_t>("visible-splits"));
        if (maxVisible < 1) maxVisible = 1;

        m_splitsContainer->removeAllChildren();

        std::vector<LevelSplit const*> cleared;
        for (auto const& s : splits) {
            if (s.completed) cleared.push_back(&s);
        }

        int startIdx = std::max(0, static_cast<int>(cleared.size()) - maxVisible);
        float rowHeight = 13.5f;
        // Start directly beneath the big timer (top of m_splitsContainer = 114.f)
        float y = 114.f;

        // Columns matching Timer.jpg: Level Name (left) | Delta (middle) | Split Time (right)
        for (int i = startIdx; i < static_cast<int>(cleared.size()); ++i) {
            auto const* s = cleared[i];

            auto* nameLbl = Label::create(s->levelName, assets::kBodyFont);
            nameLbl->setAnchorPoint({ 0.f, 1.f });
            nameLbl->setPosition({ 0.f, y });
            nameLbl->setLimitLabelWidth(82.f, 0.34f, 0.18f);
            nameLbl->setColor({ 255, 255, 255 });
            m_splitsContainer->addChild(nameLbl);

            if (auto pb = mgr.getBestSplitAt(static_cast<size_t>(i)); pb.has_value()) {
                double d = s->cumulativeTime - pb.value();
                auto* deltaLbl = Label::create(assets::formatDelta(d), assets::kBodyFont);
                deltaLbl->setAnchorPoint({ 0.5f, 1.f });
                deltaLbl->setPosition({ 114.f, y });
                deltaLbl->setScale(0.34f);
                // Positive (+) = behind/slower (Red), Negative (-) = ahead/faster (Green)
                deltaLbl->setColor(d > 0.0 ? ccColor3B{ 255, 65, 65 } : ccColor3B{ 60, 255, 80 });
                m_splitsContainer->addChild(deltaLbl);
            }

            auto* timeLbl = Label::create(assets::formatTime(s->cumulativeTime, false), assets::kBodyFont);
            timeLbl->setAnchorPoint({ 1.f, 1.f });
            timeLbl->setPosition({ 184.f, y });
            timeLbl->setScale(0.34f);
            timeLbl->setColor({ 255, 255, 255 });
            m_splitsContainer->addChild(timeLbl);

            y -= rowHeight;
        }

        // Active (current) level row highlighted in cyan, matching Timer.jpg
        if (auto* cur = mgr.getCurrentLevel(); cur && mgr.isCurrentLevelAcknowledged()) {
            auto* curName = Label::create(cur->m_levelName, assets::kBodyFont);
            curName->setAnchorPoint({ 0.f, 1.f });
            curName->setPosition({ 0.f, y });
            curName->setLimitLabelWidth(82.f, 0.34f, 0.18f);
            curName->setColor({ 80, 245, 255 });
            m_splitsContainer->addChild(curName);

            auto* curTime = Label::create(assets::formatTime(totalTime, false), assets::kBodyFont);
            curTime->setAnchorPoint({ 1.f, 1.f });
            curTime->setPosition({ 184.f, y });
            curTime->setScale(0.34f);
            curTime->setColor({ 80, 245, 255 });
            m_splitsContainer->addChild(curTime);
        }
    }
}
