#include "MarathonManager.hpp"
#include "MarathonLayer.hpp"
#include "AssetConfig.hpp"
#include <Geode/utils/random.hpp>
#include <Geode/ui/Label.hpp>
#include <ctime>

using namespace geode::prelude;

namespace marathon {
    MarathonManager& MarathonManager::get() {
        static MarathonManager instance;
        return instance;
    }

    MarathonManager::MarathonManager() {
        loadSaveData();
    }

    asp::fs::Path MarathonManager::getSavePath() const {
        return Mod::get()->getSaveDir() / "marathon_data.json";
    }

    void MarathonManager::loadSaveData() {
        auto path = getSavePath();
        if (!path.exists()) return;

        auto res = utils::file::readFromJson<MarathonSaveData>(path);
        if (res.isOk()) {
            m_saveData = res.unwrap();
            log::info("Loaded marathon save data ({} runs, best streak {})",
                m_saveData.history.size(), m_saveData.bestStreak);
        } else {
            log::warn("Failed to load marathon save data: {}", res.unwrapErr());
        }
    }

    void MarathonManager::saveSaveData() {
        auto path = getSavePath();
        auto res = utils::file::writeToJson(path, m_saveData);
        if (res.isErr()) {
            log::warn("Failed to save marathon data: {}", res.unwrapErr());
        }
    }

    std::string MarathonManager::getCurrentTimestamp() const {
        std::time_t now = std::time(nullptr);
        std::tm localTm{};
#ifdef GEODE_IS_WINDOWS
        localtime_s(&localTm, &now);
#else
        localtime_r(&now, &localTm);
#endif
        return fmt::format(
            "{:04}-{:02}-{:02} {:02}:{:02}",
            localTm.tm_year + 1900,
            localTm.tm_mon + 1,
            localTm.tm_mday,
            localTm.tm_hour,
            localTm.tm_min
        );
    }

    double MarathonManager::getTimeLimitSeconds() const {
        double hours = Mod::get()->getSettingValue<double>("time-limit-hours");
        return std::max(60.0, hours * 3600.0);
    }

    double MarathonManager::getRemainingTime() const {
        return std::max(0.0, getTimeLimitSeconds() - m_totalTime);
    }

    double MarathonManager::getSkipPenaltySeconds() const {
        double mins = Mod::get()->getSettingValue<double>("skip-penalty-minutes");
        return std::max(0.0, mins * 60.0);
    }

    int MarathonManager::getTargetLevels() const {
        return static_cast<int>(Mod::get()->getSettingValue<int64_t>("target-levels"));
    }

    void MarathonManager::startNewRun() {
        m_runActive = true;
        m_inMarathonPlay = false;
        m_timerPaused = true;
        m_gameOverActive = false;
        m_totalTime = 0.0;
        m_currentLevelTime = 0.0;
        m_currentStreak = 0;
        m_skipsUsed = 0;
        m_currentLevel = nullptr;
        m_currentSplits.clear();
        m_seenLevelIDs.clear();
        m_pendingSummary.reset();
        m_levelAcknowledged = true;
        m_saveData.activeRun.reset();
        saveSaveData();
    }

    void MarathonManager::persistActiveRun() {
        if (!m_runActive) return;
        ActiveRunSave a;
        a.totalTime = m_totalTime;
        a.currentLevelTime = m_currentLevelTime;
        a.currentStreak = m_currentStreak;
        a.skipsUsed = m_skipsUsed;
        a.currentLevelID = m_currentLevel ? m_currentLevel->m_levelID.value() : 0;
        a.currentSplits = m_currentSplits;
        a.seenLevelIDs.assign(m_seenLevelIDs.begin(), m_seenLevelIDs.end());
        m_saveData.activeRun = a;
        saveSaveData();
    }

    bool MarathonManager::hasSavedActiveRun() const {
        return m_runActive || m_saveData.activeRun.has_value();
    }

    void MarathonManager::restoreSavedRun() {
        if (m_runActive) return;
        if (!m_saveData.activeRun.has_value()) return;
        auto const& a = m_saveData.activeRun.value();
        m_runActive = true;
        m_inMarathonPlay = false;
        m_timerPaused = true;
        m_gameOverActive = false;
        m_levelAcknowledged = true;
        m_totalTime = a.totalTime;
        m_currentLevelTime = a.currentLevelTime;
        m_currentStreak = a.currentStreak;
        m_skipsUsed = a.skipsUsed;
        m_currentSplits = a.currentSplits;
        m_seenLevelIDs.clear();
        for (int id : a.seenLevelIDs) {
            m_seenLevelIDs.insert(id);
        }
        m_currentLevel = nullptr;
        if (a.currentLevelID > 0) {
            if (auto* stored = GameLevelManager::sharedState()->getSavedLevel(a.currentLevelID)) {
                m_currentLevel = stored;
            }
        }
    }

    void MarathonManager::discardSavedRun() {
        m_saveData.activeRun.reset();
        saveSaveData();
    }

    void MarathonManager::abandonRun() {
        if (!m_runActive) return;

        if (!m_currentSplits.empty() || m_currentLevel != nullptr) {
            finishRun(false, false);
        } else {
            m_runActive = false;
            m_inMarathonPlay = false;
            m_timerPaused = true;
            m_gameOverActive = false;
            m_currentLevel = nullptr;
        }
    }

    void MarathonManager::finishRun(bool completedGoal, bool timedOut) {
        if (!m_runActive) return;

        if (m_currentLevel && (m_currentLevelTime > 0.0 || timedOut)) {
            LevelSplit split;
            split.levelID = m_currentLevel->m_levelID.value();
            split.levelName = m_currentLevel->m_levelName;
            split.creatorName = m_currentLevel->m_creatorName;
        split.accountID = m_currentLevel->m_accountID.value();
            split.accountID = m_currentLevel->m_accountID.value();
            split.levelTime = m_currentLevelTime;
            split.cumulativeTime = m_totalTime;
            split.skipped = false;
            split.completed = false;
            m_currentSplits.push_back(split);
        }

        bool isNewBest = false;
        if (m_currentStreak > m_saveData.bestStreak) {
            m_saveData.bestStreak = m_currentStreak;
            isNewBest = true;
        }

        size_t clearedIdx = 0;
        for (auto const& s : m_currentSplits) {
            if (!s.completed) continue;
            if (clearedIdx >= m_saveData.bestSplits.size()) {
                m_saveData.bestSplits.push_back(s.cumulativeTime);
            } else if (s.cumulativeTime < m_saveData.bestSplits[clearedIdx]) {
                m_saveData.bestSplits[clearedIdx] = s.cumulativeTime;
            }
            ++clearedIdx;
        }

        RunRecord record;
        record.timestamp = getCurrentTimestamp();
        record.streak = m_currentStreak;
        record.skipsUsed = m_skipsUsed;
        record.targetLevels = getTargetLevels();
        record.timeLimitSeconds = getTimeLimitSeconds();
        record.totalTimeSeconds = m_totalTime;
        record.completedGoal = completedGoal;
        record.timedOut = timedOut;
        record.isNewBestStreak = isNewBest;
        record.levels = m_currentSplits;

        m_saveData.history.insert(m_saveData.history.begin(), record);
        saveSaveData();

        m_pendingSummary = record;

        m_runActive = false;
        m_inMarathonPlay = false;
        m_timerPaused = true;
        m_currentLevel = nullptr;
        m_currentLevelTime = 0.0;
        m_saveData.activeRun.reset();
        saveSaveData();
    }

    std::optional<RunRecord> MarathonManager::consumePendingSummary() {
        auto out = m_pendingSummary;
        m_pendingSummary.reset();
        return out;
    }

    void MarathonManager::clearHistory() {
        m_saveData.history.clear();
        m_saveData.bestSplits.clear();
        m_saveData.bestStreak = 0;
        saveSaveData();
    }

    std::optional<double> MarathonManager::getBestSplitAt(size_t index) const {
        if (index < m_saveData.bestSplits.size()) {
            return m_saveData.bestSplits[index];
        }
        return std::nullopt;
    }

    std::optional<double> MarathonManager::getCurrentDelta() const {
        auto pb = getBestSplitAt(static_cast<size_t>(m_currentStreak));
        if (!pb.has_value()) return std::nullopt;
        return m_totalTime - pb.value();
    }

    void MarathonManager::tick(float dt) {
        if (!m_runActive || m_timerPaused || m_gameOverActive) return;

        m_totalTime += static_cast<double>(dt);
        if (m_inMarathonPlay) {
            m_currentLevelTime += static_cast<double>(dt);
        }

        if (m_totalTime >= getTimeLimitSeconds()) {
            m_totalTime = getTimeLimitSeconds();
            if (auto* pl = PlayLayer::get(); pl && m_inMarathonPlay) {
                triggerGameOverSequence(pl);
            } else {
                finishRun(false, true);
            }
        }
    }

    bool MarathonManager::canSkipLevel() const {
        if (!m_runActive || !m_currentLevel || m_isRolling) return false;
        return getSkipPenaltySeconds() <= getRemainingTime();
    }

    bool MarathonManager::skipCurrentLevel(std::function<void(GJGameLevel*, std::string const&)> onRolled) {
        if (!canSkipLevel()) return false;

        double penalty = getSkipPenaltySeconds();
        m_totalTime += penalty;
        m_skipsUsed += 1;

        LevelSplit split;
        split.levelID = m_currentLevel->m_levelID.value();
        split.levelName = m_currentLevel->m_levelName;
        split.creatorName = m_currentLevel->m_creatorName;
        split.accountID = m_currentLevel->m_accountID.value();
        split.levelTime = m_currentLevelTime;
        split.cumulativeTime = m_totalTime;
        split.skipped = true;
        split.completed = false;
        m_currentSplits.push_back(split);

        m_currentLevelTime = 0.0;
        m_currentLevel = nullptr;
        persistActiveRun();

        rollRandomLevel(std::move(onRolled));
        return true;
    }

    void MarathonManager::onCurrentLevelCompleted() {
        if (!m_runActive || !m_inMarathonPlay || !m_currentLevel) return;

        m_timerPaused = true;

        LevelSplit split;
        split.levelID = m_currentLevel->m_levelID.value();
        split.levelName = m_currentLevel->m_levelName;
        split.creatorName = m_currentLevel->m_creatorName;
        split.accountID = m_currentLevel->m_accountID.value();
        split.levelTime = m_currentLevelTime;
        split.cumulativeTime = m_totalTime;
        split.skipped = false;
        split.completed = true;
        m_currentSplits.push_back(split);

        m_currentStreak += 1;
        m_lastLevelCompleted = true;
        m_currentLevelTime = 0.0;
        m_currentLevel = nullptr;

        if (m_currentStreak >= getTargetLevels()) {
            finishRun(true, false);
            return;
        }

        m_levelAcknowledged = false;
        persistActiveRun();
        rollRandomLevel();
    }

    void MarathonManager::triggerGameOverSequence(PlayLayer* playLayer) {
        if (m_gameOverActive) return;
        m_gameOverActive = true;
        m_timerPaused = true;

        if (playLayer) {

            playLayer->pauseSchedulerAndActions();
            playLayer->setTouchEnabled(false);
            playLayer->setKeypadEnabled(false);
            playLayer->setKeyboardEnabled(false);
            if (playLayer->m_uiLayer) {
                playLayer->m_uiLayer->setTouchEnabled(false);
                playLayer->m_uiLayer->setKeyboardEnabled(false);
            }
            if (auto* audio = FMODAudioEngine::sharedEngine()) {
                audio->pauseAllMusic(true);
            }

            auto* runningScene = CCDirector::sharedDirector()->getRunningScene();
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto overlay = CCNode::create();
            overlay->setID("game-over-overlay"_spr);
            overlay->setContentSize(winSize);
            overlay->setZOrder(1000);

            auto bg = CCLayerColor::create({ 0, 0, 0, 0 });
            bg->setContentSize(winSize);
            bg->runAction(CCFadeTo::create(0.35f, 160));
            overlay->addChild(bg, 0);

            auto title = assets::createTitleOrFallback(
                assets::kGameOverGraphic,
                "GAME OVER!",
                1.5f,
                { 255, 55, 55 },
                67.f
            );
            float targetScale = title->getScale();
            title->setPosition(winSize / 2.f);
            title->setScale(targetScale * 0.35f);
            title->runAction(CCEaseBackOut::create(CCScaleTo::create(0.4f, targetScale)));
            overlay->addChild(title, 1);

            if (runningScene) {
                runningScene->addChild(overlay);
            } else {
                playLayer->addChild(overlay);
            }

            overlay->runAction(CCSequence::create(
                CCDelayTime::create(5.0f),
                CallFuncExt::create([this]() {
                    m_gameOverActive = false;
                    finishRun(false, true);
                    if (auto* audio = FMODAudioEngine::sharedEngine()) {
                        audio->stopAllMusic(true);
                        audio->stopAllEffects();
                    }

                    m_returnToMarathon = true;
                    m_lastLevelCompleted = true;
                    if (auto* pl = PlayLayer::get()) {
                        pl->onQuit();
                    } else {
                        GameManager::sharedState()->fadeInMenuMusic();
                        CCDirector::sharedDirector()->replaceScene(
                            CCTransitionFade::create(0.3f, MarathonLayer::scene())
                        );
                    }
                }),
                nullptr
            ));
        } else {
            m_gameOverActive = false;
            finishRun(false, true);
        }
    }

    void MarathonManager::rollRandomLevel(std::function<void(GJGameLevel*, std::string const&)> callback) {
        if (m_isRolling) return;
        m_isRolling = true;
        m_rollRetryCount = 0;
        m_rollCallback = std::move(callback);

        auto* glm = GameLevelManager::sharedState();
        glm->m_levelManagerDelegate = this;

        bool ratedOnly = Mod::get()->getSettingValue<bool>("rated-only");

        if (ratedOnly) {

            int maxPage = (m_knownRatedTotal > 100) ? (m_knownRatedTotal / 10 - 1) : 4000;
            int randomPage = utils::random::generate<int>(0, std::max(0, maxPage));
            auto* search = GJSearchObject::create(SearchType::Awarded);
            search->m_page = randomPage;
            glm->getOnlineLevels(search);
        } else {

            struct EraRange { int minID; int maxID; };
            static constexpr EraRange kEras[] = {
                { 128,        2811167   },
                { 2811168,    11020437  },
                { 11020438,   28356242  },
                { 28356243,   97453699  },
                { 97453700,   154884195 }
            };

            std::string idList;

            for (int i = 0; i < 25; ++i) {
                auto const& era = kEras[i % 5];
                int id = utils::random::generate<int>(era.minID, era.maxID);
                if (!idList.empty()) idList += ',';
                idList += std::to_string(id);
            }

            auto* search = GJSearchObject::create(static_cast<SearchType>(26), idList);
            glm->getOnlineLevels(search);
        }
    }

    void MarathonManager::setupPageInfo(std::string info, char const* key) {

        if (!m_isRolling) return;
        if (!Mod::get()->getSettingValue<bool>("rated-only")) return;

        auto colonPos = info.find(':');
        if (colonPos == std::string::npos) return;
        if (auto parsed = utils::numFromString<int>(info.substr(0, colonPos)); parsed.isOk()) {
            int total = parsed.unwrap();
            if (total > 100) {
                m_knownRatedTotal = total;
            }
        }
    }

    void MarathonManager::loadLevelsFinished(CCArray* levels, char const* key, int type) {
        if (!m_isRolling) return;
        auto* glm = GameLevelManager::sharedState();
        if (glm->m_levelManagerDelegate == this) {
            glm->m_levelManagerDelegate = nullptr;
        }

        if (!levels || levels->count() == 0) {
            if (m_rollRetryCount < 6) {
                int nextRetry = m_rollRetryCount + 1;
                m_isRolling = false;
                auto savedCb = std::move(m_rollCallback);
                rollRandomLevel(std::move(savedCb));
                m_rollRetryCount = nextRetry;
                return;
            }
            finishRoll(nullptr, "No levels returned from servers. Please try again.");
            return;
        }

        bool excludePlat = Mod::get()->getSettingValue<bool>("exclude-platformers");

        std::vector<GJGameLevel*> candidates;
        candidates.reserve(levels->count());
        for (auto* lvl : CCArrayExt<GJGameLevel*>(levels)) {
            if (!lvl) continue;
            if (excludePlat && lvl->isPlatformer()) continue;
            if (!m_seenLevelIDs.contains(lvl->m_levelID.value())) {
                candidates.push_back(lvl);
            }
        }
        if (candidates.empty()) {
            for (auto* lvl : CCArrayExt<GJGameLevel*>(levels)) {
                if (!lvl) continue;
                if (excludePlat && lvl->isPlatformer()) continue;
                candidates.push_back(lvl);
            }
        }
        if (candidates.empty()) {
            if (m_rollRetryCount < 6) {
                int nextRetry = m_rollRetryCount + 1;
                m_isRolling = false;
                auto savedCb = std::move(m_rollCallback);
                rollRandomLevel(std::move(savedCb));
                m_rollRetryCount = nextRetry;
                return;
            }
            finishRoll(nullptr, "Only platformer levels found. Please try rolling again.");
            return;
        }

        int idx = utils::random::generate<int>(0, static_cast<int>(candidates.size()) - 1);
        GJGameLevel* picked = candidates[idx];
        m_seenLevelIDs.insert(picked->m_levelID.value());
        m_currentLevel = picked;
        m_currentLevelTime = 0.0;
        persistActiveRun();

        finishRoll(picked, "");
    }

    void MarathonManager::loadLevelsFailed(char const* key, int type) {
        if (!m_isRolling) return;
        auto* glm = GameLevelManager::sharedState();
        if (glm->m_levelManagerDelegate == this) {
            glm->m_levelManagerDelegate = nullptr;
        }
        finishRoll(nullptr, "Failed to roll a random level. Check connection or try again.");
    }

    void MarathonManager::finishRoll(GJGameLevel* level, std::string const& error) {
        m_isRolling = false;
        auto cb = std::move(m_rollCallback);
        m_rollCallback = nullptr;
        if (cb) {
            cb(level, error);
        }
    }
}
