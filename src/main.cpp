#include <Geode/Geode.hpp>
#include <Geode/modify/LevelSearchLayer.hpp>
#include <Geode/modify/LevelInfoLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/EndLevelLayer.hpp>
#include <Geode/modify/GameManager.hpp>
#include "MarathonLayer.hpp"
#include "MarathonManager.hpp"
#include "MarathonTimerOverlay.hpp"
#include "AssetConfig.hpp"

using namespace geode::prelude;
using namespace marathon;

class $modify(MarathonSearchLayer, LevelSearchLayer) {
    static void onModify(auto& self) {

        (void)self.setHookPriority("LevelSearchLayer::init", Priority::Late);
    }

    bool init(int type) {
        if (!LevelSearchLayer::init(type)) return false;
        if (type != 0) return true;

        CCNode* quickSearchMenu = this->getChildByIDRecursive("quick-search-menu");
        if (!quickSearchMenu) {
            quickSearchMenu = this->getChildByIDRecursive("other-filter-menu");
        }
        if (!quickSearchMenu) {
            log::warn("Marathon: Could not find quick-search-menu in LevelSearchLayer");
            return true;
        }

        auto* btnNode = assets::createButtonOrFallback(
            assets::kSearchMarathonBtn,
            "Marathon",
            "GJ_button_01.png",
            100.f,
            0.7f
        );
        btnNode->setScale(1.f);
        auto* marathonBtn = CCMenuItemExt::createSpriteExtra(btnNode, [](CCMenuItemSpriteExtra*) {
            auto* scene = MarathonLayer::scene();
            CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.3f, scene));
        });
        marathonBtn->setID("marathon-button"_spr);

        if (auto* randomTabBtn = quickSearchMenu->getChildByID("alphalaneous.random_tab/random-tab-button")) {
            marathonBtn->setZOrder(randomTabBtn->getZOrder() + 1);
            quickSearchMenu->insertAfter(marathonBtn, randomTabBtn);
        } else {
            quickSearchMenu->addChild(marathonBtn);
        }
        quickSearchMenu->updateLayout();

        return true;
    }
};

class $modify(MarathonLevelInfoLayer, LevelInfoLayer) {
    void onBack(CCObject* sender) {
        auto& mgr = MarathonManager::get();
        if (mgr.isRunActive() && mgr.isViewingMarathonLevelPage()) {
            mgr.setViewingMarathonLevelPage(false);
            mgr.setShouldReturnToMarathon(false);
            mgr.setInMarathonPlay(false);
            mgr.setTimerPaused(true);
            mgr.setAutoOpenRolledPopup(true);
            CCDirector::sharedDirector()->replaceScene(
                CCTransitionFade::create(0.3f, MarathonLayer::scene())
            );
            return;
        }
        LevelInfoLayer::onBack(sender);
    }
};

class $modify(MarathonPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto& mgr = MarathonManager::get();
        bool matchesCurrentMarathonLevel = mgr.isRunActive()
            && mgr.getCurrentLevel()
            && level
            && (level->m_levelID.value() == mgr.getCurrentLevel()->m_levelID.value());

        if (mgr.isInMarathonPlay() || matchesCurrentMarathonLevel) {
            mgr.setViewingMarathonLevelPage(false);
            mgr.setLastLevelCompleted(false);
            mgr.setCurrentLevelAcknowledged(true);
            mgr.setInMarathonPlay(true);
            mgr.setShouldReturnToMarathon(true);
            mgr.setTimerPaused(false);

            if (level && Mod::get()->getSettingValue<bool>("save-played-levels")) {
                auto* glm = GameLevelManager::sharedState();
                glm->saveLevel(level);

                int maxIdx = 0;
                if (glm->m_onlineLevels) {
                    for (auto [key, obj] : CCDictionaryExt<std::string, GJGameLevel*>(glm->m_onlineLevels)) {
                        if (obj && obj != level && obj->m_levelIndex > maxIdx) {
                            maxIdx = obj->m_levelIndex;
                        }
                    }
                }
                level->m_levelIndex = maxIdx + 1;
            }

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto* overlay = MarathonTimerOverlay::create();
            overlay->setPosition({ 8.f, winSize.height - 6.f });
            overlay->setZOrder(200);
            this->addChild(overlay);
        }

        return true;
    }

    void pauseGame(bool p0) {
        if (MarathonManager::get().isGameOverSequenceActive()) return;
        PlayLayer::pauseGame(p0);
        if (MarathonManager::get().isInMarathonPlay()) {
            MarathonManager::get().setTimerPaused(true);
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        auto& mgr = MarathonManager::get();
        if (mgr.isInMarathonPlay() && !mgr.isGameOverSequenceActive() && !this->m_isPaused) {
            mgr.setTimerPaused(false);
        }
    }

    void levelComplete() {
        auto& mgr = MarathonManager::get();
        bool matchesCurrent = this->m_level
            && mgr.getCurrentLevel()
            && (this->m_level->m_levelID.value() == mgr.getCurrentLevel()->m_levelID.value());
        if (mgr.isInMarathonPlay() && !this->m_isPracticeMode && matchesCurrent) {
            mgr.onCurrentLevelCompleted();
        }
        PlayLayer::levelComplete();
    }

    void onQuit() {
        auto& mgr = MarathonManager::get();
        if (mgr.isInMarathonPlay()) {
            mgr.setShouldReturnToMarathon(true);
            mgr.setInMarathonPlay(false);
            mgr.setTimerPaused(true);
            mgr.persistActiveRun();
        }
        PlayLayer::onQuit();
    }
};

class $modify(MarathonGameManager, GameManager) {
    void returnToLastScene(GJGameLevel* level) {
        auto& mgr = MarathonManager::get();
        if (mgr.shouldReturnToMarathon() && !mgr.isGameOverSequenceActive()) {
            bool beatLevel = mgr.wasLastLevelCompleted();
            mgr.setLastLevelCompleted(false);
            mgr.setShouldReturnToMarathon(false);
            mgr.setInMarathonPlay(false);
            mgr.setTimerPaused(true);

            if (beatLevel || !level) {

                mgr.setViewingMarathonLevelPage(false);
                if (mgr.isRunActive()) {
                    mgr.setAutoOpenRolledPopup(true);
                } else {
                    mgr.setAutoOpenRolledPopup(false);
                    if (auto* audio = FMODAudioEngine::sharedEngine()) {
                        audio->stopAllMusic(true);
                        audio->stopAllEffects();
                    }
                    GameManager::sharedState()->fadeInMenuMusic();
                }
                CCDirector::sharedDirector()->replaceScene(
                    CCTransitionFade::create(0.3f, MarathonLayer::scene())
                );
            } else {

                mgr.setViewingMarathonLevelPage(true);
                CCDirector::sharedDirector()->replaceScene(
                    CCTransitionFade::create(0.3f, LevelInfoLayer::scene(level, false))
                );
            }
            return;
        }
        GameManager::returnToLastScene(level);
    }
};

class $modify(MarathonPauseLayer, PauseLayer) {
    void unpauseMarathonTimer() {
        auto& mgr = MarathonManager::get();
        if (mgr.isInMarathonPlay() && !mgr.isGameOverSequenceActive()) {
            mgr.setTimerPaused(false);
        }
    }

    void onResume(CCObject* sender) {
        PauseLayer::onResume(sender);
        unpauseMarathonTimer();
    }

    void onRestart(CCObject* sender) {
        PauseLayer::onRestart(sender);
        unpauseMarathonTimer();
    }

    void onRestartFull(CCObject* sender) {
        PauseLayer::onRestartFull(sender);
        unpauseMarathonTimer();
    }

    void onNormalMode(CCObject* sender) {
        PauseLayer::onNormalMode(sender);
        unpauseMarathonTimer();
    }

    void onPracticeMode(CCObject* sender) {
        PauseLayer::onPracticeMode(sender);
        unpauseMarathonTimer();
    }
};

class $modify(MarathonEndLevelLayer, EndLevelLayer) {
    void customSetup() {
        EndLevelLayer::customSetup();
        if (MarathonManager::get().isInMarathonPlay()) {
            MarathonManager::get().setTimerPaused(true);
        }
    }

    void onReplay(CCObject* sender) {
        EndLevelLayer::onReplay(sender);
        auto& mgr = MarathonManager::get();
        if (mgr.isInMarathonPlay() && !mgr.isGameOverSequenceActive()) {
            mgr.setTimerPaused(false);
        }
    }
};
