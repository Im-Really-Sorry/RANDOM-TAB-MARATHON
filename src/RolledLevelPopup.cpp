#include "RolledLevelPopup.hpp"
#include "MarathonManager.hpp"
#include "AssetConfig.hpp"
#include "RunSummaryPopup.hpp"

using namespace geode::prelude;

namespace marathon {
    RolledLevelPopup* RolledLevelPopup::create() {
        auto ret = new RolledLevelPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool RolledLevelPopup::init() {
        if (!Popup::init(400.f, 260.f)) return false;

        auto size = m_mainLayer->getContentSize();

        // Keep close X button at top-left (matching concept art)
        if (m_closeBtn) {
            m_closeBtn->setPosition({ 10.f, size.height - 10.f });
            m_buttonMenu->setZOrder(20);
        }

        // Top-right button to start a new run (with warning confirmation)
        if (auto* newRunSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png")) {
            newRunSpr->setScale(0.7f);
            auto* newRunBtn = CCMenuItemExt::createSpriteExtra(newRunSpr, [this](CCMenuItemSpriteExtra*) {
                createQuickPopup(
                    "New Run",
                    "Are you sure you want to start a new run?\nYour current run will end and be logged in Statistics.",
                    "Cancel",
                    "New Run",
                    [this](FLAlertLayer*, bool confirmed) {
                        if (!confirmed || !this->getParent()) return;
                        if (m_downloading) {
                            auto* glm = GameLevelManager::sharedState();
                            if (glm->m_levelDownloadDelegate == this) {
                                glm->m_levelDownloadDelegate = nullptr;
                            }
                            m_downloading = false;
                        }
                        auto& m = MarathonManager::get();
                        m.abandonRun();
                        m.discardSavedRun();
                        m.startNewRun();
                        m.setExitedMarathonMenu(false);
                        m.setTimerPaused(Mod::get()->getSettingValue<bool>("pause-between-levels"));
                        this->requestRoll();
                    }
                );
            });
            newRunBtn->setPosition({ size.width - 10.f, size.height - 10.f });
            m_buttonMenu->addChild(newRunBtn);
        }

        // Container that will hold the DailyLevelNode
        m_cardContainer = CCNode::create();
        m_cardContainer->setPosition({ size.width / 2.f, size.height - 72.f });
        m_cardContainer->setContentSize({ 360.f, 110.f });
        m_cardContainer->setAnchorPoint({ 0.5f, 0.5f });
        m_cardContainer->ignoreAnchorPointForPosition(false);
        m_mainLayer->addChild(m_cardContainer, 5);

        m_statusLabel = Label::create("Rolling a random level...", assets::kBodyFont);
        m_statusLabel->setPosition({ size.width / 2.f, size.height - 72.f });
        m_statusLabel->setScale(0.45f);
        m_mainLayer->addChild(m_statusLabel, 6);

        // Streak & Best Streak labels
        m_timeRemainingLabel = Label::create("", assets::kSmallFont);
        m_timeRemainingLabel->setPosition({ size.width / 2.f, 116.f });
        m_timeRemainingLabel->setScale(0.65f);
        m_timeRemainingLabel->setColor({ 180, 225, 255 });
        m_mainLayer->addChild(m_timeRemainingLabel);

        m_streakLabel = Label::create("CURRENT STREAK: 0", assets::kBodyFont);
        m_streakLabel->setPosition({ size.width / 2.f, 94.f });
        m_streakLabel->setScale(0.55f);
        m_mainLayer->addChild(m_streakLabel);

        m_bestStreakLabel = Label::create("BEST STREAK: 0", assets::kGoldFont);
        m_bestStreakLabel->setPosition({ size.width / 2.f, 70.f });
        m_bestStreakLabel->setScale(0.55f);
        m_mainLayer->addChild(m_bestStreakLabel);

        // Skip Level button at bottom (RED when available, GRAY when unavailable)
        auto* skipNode = assets::createButtonOrFallback(
            assets::kSkipLevelBtn,
            "Skip Level",
            "GJ_button_06.png",
            120.f,
            0.7f,
            32.f
        );
        m_skipBtn = CCMenuItemExt::createSpriteExtra(skipNode, [this](CCMenuItemSpriteExtra*) {
            this->onSkipLevel();
        });
        m_skipBtn->setPosition({ size.width / 2.f, 34.f });
        m_buttonMenu->addChild(m_skipBtn);

        this->scheduleUpdate();

        auto& mgr = MarathonManager::get();
        mgr.setExitedMarathonMenu(false);
        if (!mgr.isRunActive()) {
            mgr.startNewRun();
        }
        mgr.setCurrentLevelAcknowledged(true);
        mgr.setInMarathonPlay(false);
        mgr.setTimerPaused(Mod::get()->getSettingValue<bool>("pause-between-levels"));

        if (!mgr.getCurrentLevel() && !mgr.isRollingLevel()) {
            this->requestRoll();
        } else {
            this->refreshUI();
        }

        return true;
    }

    void RolledLevelPopup::update(float dt) {
        auto& mgr = MarathonManager::get();
        if (!Mod::get()->getSettingValue<bool>("pause-between-levels")) {
            mgr.setTimerPaused(false);
            mgr.tick(dt);
        }

        if (m_timeRemainingLabel) {
            m_timeRemainingLabel->setText(fmt::format(
                "Time Remaining: {}   |   Skip Penalty: +{}m",
                assets::formatTime(mgr.getRemainingTime(), false),
                static_cast<int>(mgr.getSkipPenaltySeconds() / 60.0 + 0.5)
            ));
        }

        // Swap Skip Level button between RED (GJ_button_06.png) and GRAY (GJ_button_04.png)
        if (m_skipBtn) {
            bool allowed = mgr.canSkipLevel() && !m_downloading;
            m_skipBtn->setEnabled(allowed);
            if (allowed != m_lastSkipAllowed) {
                m_lastSkipAllowed = allowed;
                auto* newSpr = assets::createButtonOrFallback(
                    assets::kSkipLevelBtn,
                    "Skip Level",
                    allowed ? "GJ_button_06.png" : "GJ_button_04.png",
                    120.f,
                    0.7f,
                    32.f
                );
                if (auto* customSpr = typeinfo_cast<CCSprite*>(newSpr)) {
                    customSpr->setColor(allowed ? ccColor3B{ 255, 255, 255 } : ccColor3B{ 115, 115, 115 });
                    customSpr->setOpacity(allowed ? 255 : 175);
                }
                m_skipBtn->setNormalImage(newSpr);
            }
        }
    }

    void RolledLevelPopup::refreshUI() {
        auto& mgr = MarathonManager::get();

        m_streakLabel->setText(fmt::format("CURRENT STREAK: {}", mgr.getCurrentStreak()));
        m_bestStreakLabel->setText(fmt::format("BEST STREAK: {}", mgr.getBestStreak()));

        m_cardContainer->removeAllChildren();
        if (m_playBtn) {
            m_playBtn->removeFromParentAndCleanup(true);
            m_playBtn = nullptr;
        }

        auto* level = mgr.getCurrentLevel();
        if (!level) {
            m_statusLabel->setVisible(true);
            m_statusLabel->setText(mgr.isRollingLevel() ? "Rolling a random level..." : "No level loaded.");
            return;
        }

        m_statusLabel->setVisible(false);

        // Render the rolled level using GD's native DailyLevelNode
        // DailyLevelNode::init dereferences page->m_type without null-checking page.
        // Allocate a lightweight DailyLevelPage (without running DailyLevelPage::init)
        // so there is no crash and no extra online Daily level request.
        if (!m_dummyDailyPage) {
            auto* dummy = new DailyLevelPage();
            dummy->m_type = GJTimedLevelType::Daily;
            m_dummyDailyPage = dummy;
            dummy->release();
        }
        // Temporarily mask m_normalPercent and m_dailyID during DailyLevelNode::create
        // so beaten levels don't spawn the Daily reward "CLAIM" state.
        int savedNormalPct = level->m_normalPercent.value();
        int savedDailyID = level->m_dailyID.value();
        level->m_normalPercent = 0;
        level->m_dailyID = 0;
        auto* dailyNode = DailyLevelNode::create(level, m_dummyDailyPage.data(), false);
        level->m_normalPercent = savedNormalPct;
        level->m_dailyID = savedDailyID;
        if (dailyNode) {
            // If GD still created a completed-daily card (via GameStatsManager), remember the CLAIM slot
            // so we can place the Play button in the normal far-right position and restore the blue bg.
            if (auto* claimBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(dailyNode->getChildByIDRecursive("claim-button"))) {
                claimBtn->setVisible(false);
                claimBtn->setEnabled(false);
            }
            // Force any green DailyLevelNode background panel (direct or nested) back to standard blue
            auto fixCardBgColor = [](CCNode* node, auto& self) -> void {
                if (!node) return;
                if (auto* s9 = typeinfo_cast<CCScale9Sprite*>(node)) {
                    auto col = s9->getColor();
                    if (col.g > col.b) {
                        s9->setColor({ 39, 60, 150 });
                    }
                }
                for (auto* ch : CCArrayExt<CCNode*>(node->getChildren())) {
                    self(ch, self);
                }
            };
            fixCardBgColor(dailyNode, fixCardBgColor);
            dailyNode->setScale(0.95f);
            dailyNode->setPosition(m_cardContainer->getContentSize() / 2.f);
            m_cardContainer->addChild(dailyNode);

            // Hide direct DailyLevelNode clutter overlays (crown, BONUS:, 3X, diamond icon, #0)
            // without touching the inner LevelCell card contents.
            for (auto* child : CCArrayExt<CCNode*>(dailyNode->getChildren())) {
                if (!child) continue;
                std::string id = child->getID();
                if (id == "crown-sprite"
                    || id == "bonus-label"
                    || id == "bonus-number-label"
                    || id == "bonus-diamond"
                    || id == "diamond-icon"
                    || id == "daily-number-label"
                    || id == "time-label"
                    || id == "new-label"
                    || exact_cast<CCSprite*>(child) != nullptr
                    || exact_cast<CCLabelBMFont*>(child) != nullptr) {
                    child->setVisible(false);
                }
            }

            // Rebind the built-in green Play button inside DailyLevelNode to our handler
            // so it downloads the level if needed and honors the open-level-page setting.
            // Hide DailyLevelNode's internal Play button so it can never shift or go off-screen
            if (auto* viewBtn = typeinfo_cast<CCMenuItemSpriteExtra*>(dailyNode->getChildByIDRecursive("view-button"))) {
                viewBtn->setVisible(false);
                viewBtn->setEnabled(false);
            }

            // Place our Play button directly in the popup's own m_buttonMenu at a fixed
            // spot on the right side of the card (immune to DailyLevelNode coordinate shifts).
            if (auto* playSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png")) {
                auto size = m_mainLayer->getContentSize();
                playSpr->setScale(0.62f);
                m_playBtn = CCMenuItemExt::createSpriteExtra(playSpr, [this](CCMenuItemSpriteExtra*) {
                    this->onPlayLevel();
                });
                m_playBtn->setPosition({ size.width / 2.f + 132.f, size.height - 72.f });
                m_playBtn->setZOrder(25);
                m_buttonMenu->addChild(m_playBtn);
            }
        }
    }

    void RolledLevelPopup::requestRoll() {
        auto& mgr = MarathonManager::get();
        m_statusLabel->setVisible(true);
        m_statusLabel->setText("Rolling a random level...");
        m_cardContainer->removeAllChildren();

        mgr.rollRandomLevel([this](GJGameLevel* level, std::string const& err) {
            if (!this->getParent()) return;
            if (!level) {
                m_statusLabel->setVisible(true);
                m_statusLabel->setText(err);
                Notification::create(err, NotificationIcon::Error)->show();
            }
            this->refreshUI();
        });
    }

    void RolledLevelPopup::onSkipLevel() {
        auto& mgr = MarathonManager::get();
        if (!mgr.canSkipLevel() || m_downloading) return;

        int penaltyMins = static_cast<int>(mgr.getSkipPenaltySeconds() / 60.0 + 0.5);
        Notification::create(
            fmt::format("Level skipped (+{}m penalty)", penaltyMins),
            NotificationIcon::Warning
        )->show();

        m_statusLabel->setVisible(true);
        m_statusLabel->setText("Rolling next level...");
        m_cardContainer->removeAllChildren();

        mgr.skipCurrentLevel([this](GJGameLevel* level, std::string const& err) {
            if (!this->getParent()) return;
            if (!level) {
                m_statusLabel->setVisible(true);
                m_statusLabel->setText(err);
            }
            this->refreshUI();
        });
    }

    void RolledLevelPopup::onPlayLevel() {
        if (m_downloading) return;
        auto& mgr = MarathonManager::get();
        auto* level = mgr.getCurrentLevel();
        if (!level) return;

        if (level->m_levelString.empty()) {
            m_downloading = true;
            m_statusLabel->setVisible(true);
            m_statusLabel->setText("Downloading level...");
            auto* glm = GameLevelManager::sharedState();
            glm->m_levelDownloadDelegate = this;
            glm->downloadLevel(level->m_levelID.value(), false, 0);
            return;
        }

        this->levelDownloadFinished(level);
    }

    void RolledLevelPopup::levelDownloadFinished(GJGameLevel* level) {
        m_downloading = false;
        auto* glm = GameLevelManager::sharedState();
        if (glm->m_levelDownloadDelegate == this) {
            glm->m_levelDownloadDelegate = nullptr;
        }

        if (!level) return;
        auto& mgr = MarathonManager::get();
        bool openLevelPage = Mod::get()->getSettingValue<bool>("open-level-page");

        if (openLevelPage) {
            mgr.setInMarathonPlay(false);
            mgr.setTimerPaused(true);
            mgr.setViewingMarathonLevelPage(true);
            mgr.setShouldReturnToMarathon(true);

            auto* scene = LevelInfoLayer::scene(level, false);
            CCDirector::sharedDirector()->replaceScene(
                CCTransitionFade::create(0.3f, scene)
            );
        } else {
            mgr.setViewingMarathonLevelPage(false);
            mgr.setInMarathonPlay(true);
            mgr.setTimerPaused(false);
            mgr.setShouldReturnToMarathon(true);

            auto* scene = PlayLayer::scene(level, false);
            CCDirector::sharedDirector()->replaceScene(
                CCTransitionFade::create(0.3f, scene)
            );
        }
        this->removeFromParentAndCleanup(true);
    }

    void RolledLevelPopup::levelDownloadFailed(int id) {
        m_downloading = false;
        auto* glm = GameLevelManager::sharedState();
        if (glm->m_levelDownloadDelegate == this) {
            glm->m_levelDownloadDelegate = nullptr;
        }
        Notification::create("Failed to download level. Try skipping or retrying.", NotificationIcon::Error)->show();
        this->refreshUI();
    }

    void RolledLevelPopup::onClose(CCObject* sender) {
        auto* glm = GameLevelManager::sharedState();
        if (glm->m_levelDownloadDelegate == this) {
            glm->m_levelDownloadDelegate = nullptr;
        }
        auto& mgr = MarathonManager::get();
        mgr.setInMarathonPlay(false);
        mgr.setTimerPaused(true);
        mgr.persistActiveRun();

        Popup::onClose(sender);
    }
}
