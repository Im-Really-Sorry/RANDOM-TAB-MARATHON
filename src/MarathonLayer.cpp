#include "MarathonLayer.hpp"
#include "MarathonManager.hpp"
#include "RolledLevelPopup.hpp"
#include "StatisticsPopup.hpp"
#include "RunSummaryPopup.hpp"
#include "AssetConfig.hpp"
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/MDPopup.hpp>

using namespace geode::prelude;

namespace marathon {
    static constexpr float kBgScrollSpeed = 22.f;

    static constexpr const char* kRulesMarkdown =
        "The **RANDOM TAB MARATHON** is a self-imposed challenge inspired by the speedrun category "
        "\u201cRandomized Testing Initiative\u201d from Portal 2. The rules are very simple: You have 2 hours "
        "to complete 200 randomly chosen levels. The goal is to complete as many levels as possible "
        "(or reach the coveted 200 levels mark if you can). Every level is randomly picked, so you never "
        "know what you\u2019ll get next! Unlike the original speedrun category however, you are allowed to "
        "skip levels if the level you rolled is too hard for you. Do note that skipping levels will add "
        "7 minutes to your timer, so choose wisely on which levels you skip or not!\n\n"
        "While it is recommended that you play with the default setting first for the intended experience, "
        "everything that you\u2019ll want to change is in the setting to fit your type of playstyle.\n\n"
        "The **Statistics** tab on the right will show you all of your previous runs, along with detailed "
        "descriptions on each run and even your personal best. Also note that you can click on a level\u2019s "
        "name or creator to see their profile. From here you can also clear your history which will in turn "
        "reset your personal best score as well.";

    MarathonLayer* MarathonLayer::create() {
        auto ret = new MarathonLayer();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    CCScene* MarathonLayer::scene() {
        auto* scene = CCScene::create();
        scene->addChild(MarathonLayer::create());
        return scene;
    }

    bool MarathonLayer::init() {
        if (!CCLayer::init()) return false;

        this->setKeypadEnabled(true);
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        // Seamless left-scrolling background (loaded directly via Geode's _spr macro)
        m_bg1 = CCSprite::create("menu_bg.png"_spr);
        m_bg2 = CCSprite::create("menu_bg.png"_spr);
        if (m_bg1 && m_bg2 && m_bg1->getContentSize().width > 0.f) {
            float bgW = m_bg1->getContentSize().width;
            float bgH = m_bg1->getContentSize().height;
            float scale = std::max(winSize.height / bgH, winSize.width / bgW);
            m_bgScaledWidth = bgW * scale;

            m_bg1->setAnchorPoint({ 0.f, 0.5f });
            m_bg1->setScale(scale);
            m_bg1->setPosition({ 0.f, winSize.height / 2.f });
            this->addChild(m_bg1, -2);

            m_bg2->setAnchorPoint({ 0.f, 0.5f });
            m_bg2->setScale(scale);
            m_bg2->setPosition({ m_bgScaledWidth, winSize.height / 2.f });
            this->addChild(m_bg2, -2);

            this->scheduleUpdate();
        } else {
            m_bg1 = nullptr;
            m_bg2 = nullptr;
            this->addChild(createLayerBG(), -2);
        }
        addSideArt(this, SideArt::All);
        if (auto* topLeftArt = this->getChildByID("side-art-top-left")) {
            topLeftArt->removeFromParentAndCleanup(true);
        }

        // Top-left back button (explicitly returns to Level Search page)
        auto* backMenu = CCMenu::create();
        backMenu->setPosition({ 0.f, 0.f });
        this->addChild(backMenu, 10);

        auto* backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        auto* backBtn = CCMenuItemExt::createSpriteExtra(backSpr, [this](CCMenuItemSpriteExtra*) {
            this->keyBackClicked();
        });
        backBtn->setPosition({ 24.f, winSize.height - 22.f });
        backMenu->addChild(backBtn);

        // Bottom-right info icon (rules popup)
        auto* infoSpr = CCSprite::createWithSpriteFrameName("GJ_infoIcon_001.png");
        auto* infoBtn = CCMenuItemExt::createSpriteExtra(infoSpr, [](CCMenuItemSpriteExtra*) {
            MDPopup::create("Random Tab Marathon", kRulesMarkdown, "OK")->show();
        });
        infoBtn->setPosition({ winSize.width - 24.f, 24.f });
        backMenu->addChild(infoBtn);

        // Top title ("RANDOM TAB\nMARATHON")
        auto* title = assets::createTitleOrFallback(
            assets::kMenuTitle,
            "RANDOM TAB\nMARATHON",
            1.05f,
            { 60, 240, 255 },
            88.f
        );
        title->setPosition({ winSize.width / 2.f, winSize.height - 68.f });
        this->addChild(title);

        // Three main menu buttons: Settings (left), Play (middle, larger), Statistics (right)
        auto* menu = CCMenu::create();
        menu->setPosition({ winSize.width / 2.f, winSize.height / 2.f - 24.f });
        this->addChild(menu);

        // Settings button
        auto* settingsSpr = assets::createSpriteOrFallback(assets::kBtnSettings, "GJ_optionsBtn_001.png", 1.35f, 76.f);
        auto* settingsBtn = CCMenuItemExt::createSpriteExtra(settingsSpr, [](CCMenuItemSpriteExtra*) {
            openSettingsPopup(Mod::get());
        });
        settingsBtn->setPosition({ -155.f, 6.f });
        menu->addChild(settingsBtn);

        auto* settingsLbl = Label::create("SETTINGS", assets::kBodyFont);
        settingsLbl->setPosition({ -155.f, -52.f });
        settingsLbl->setScale(0.5f);
        menu->addChild(settingsLbl);

        // Play button (middle, larger)
        auto* playSpr = assets::createSpriteOrFallback(assets::kBtnPlay, "GJ_playBtn2_001.png", 1.1f, 100.f);
        auto* playBtn = CCMenuItemExt::createSpriteExtra(playSpr, [](CCMenuItemSpriteExtra*) {
            auto& mgr = MarathonManager::get();
            if (mgr.hasSavedActiveRun() && mgr.hasExitedMarathonMenu()) {
                if (!mgr.isRunActive()) {
                    mgr.restoreSavedRun();
                }
                int streak = mgr.getCurrentStreak();
                double time = mgr.getTotalTime();
                createQuickPopup(
                    "Saved Run Found",
                    fmt::format(
                        "You have a run in progress (Streak: {}, Time: {}).\nWould you like to continue or start a new run?",
                        streak,
                        assets::formatTime(time, false)
                    ),
                    "New Run",
                    "Continue",
                    [](FLAlertLayer*, bool continueRun) {
                        auto& m = MarathonManager::get();
                        m.setExitedMarathonMenu(false);
                        if (continueRun) {
                            m.restoreSavedRun();
                        } else {
                            // Log the previous run to Statistics before starting fresh
                            m.abandonRun();
                            m.discardSavedRun();
                            m.startNewRun();
                        }
                        RolledLevelPopup::create()->show();
                    }
                );
            } else {
                RolledLevelPopup::create()->show();
            }
        });
        playBtn->setPosition({ 0.f, 12.f });
        menu->addChild(playBtn);

        auto* playLbl = Label::create("PLAY", assets::kBodyFont);
        playLbl->setPosition({ 0.f, -58.f });
        playLbl->setScale(0.65f);
        menu->addChild(playLbl);

        // Statistics button
        auto* statsSpr = assets::createSpriteOrFallback(assets::kBtnStatistics, "GJ_starsBtn_001.png", 1.35f, 76.f);
        auto* statsBtn = CCMenuItemExt::createSpriteExtra(statsSpr, [](CCMenuItemSpriteExtra*) {
            StatisticsPopup::create()->show();
        });
        statsBtn->setPosition({ 155.f, 6.f });
        menu->addChild(statsBtn);

        auto* statsLbl = Label::create("STATISTICS", assets::kBodyFont);
        statsLbl->setPosition({ 155.f, -52.f });
        statsLbl->setScale(0.5f);
        menu->addChild(statsLbl);

        // If we just exited from a Game Over / finished run, show the Run Summary popup automatically.
        // Otherwise, if returning from a marathon level or its level page, reopen RolledLevelPopup.
        if (auto summary = MarathonManager::get().consumePendingSummary(); summary.has_value()) {
            this->runAction(CCSequence::create(
                CCDelayTime::create(0.05f),
                CallFuncExt::create([rec = summary.value()]() {
                    RunSummaryPopup::create(rec)->show();
                }),
                nullptr
            ));
        } else if (MarathonManager::get().consumeAutoOpenRolledPopup() && MarathonManager::get().isRunActive()) {
            this->runAction(CCSequence::create(
                CCDelayTime::create(0.05f),
                CallFuncExt::create([]() {
                    RolledLevelPopup::create()->show();
                }),
                nullptr
            ));
        }

        return true;
    }

    void MarathonLayer::update(float dt) {
        if (!m_bg1 || !m_bg2 || m_bgScaledWidth <= 0.f) return;

        float dx = kBgScrollSpeed * dt;
        float x1 = m_bg1->getPositionX() - dx;
        float x2 = m_bg2->getPositionX() - dx;

        if (x1 <= -m_bgScaledWidth) x1 += m_bgScaledWidth * 2.f;
        if (x2 <= -m_bgScaledWidth) x2 += m_bgScaledWidth * 2.f;

        m_bg1->setPositionX(x1);
        m_bg2->setPositionX(x2);
    }

    void MarathonLayer::onBack(CCObject*) {
        keyBackClicked();
    }

    void MarathonLayer::keyBackClicked() {
        MarathonManager::get().setExitedMarathonMenu(true);
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.3f, LevelSearchLayer::scene(0)));
    }
}
