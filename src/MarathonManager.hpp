#pragma once

#include <Geode/Geode.hpp>
#include "Models.hpp"
#include <functional>
#include <optional>
#include <unordered_set>

namespace marathon {
    class MarathonManager : public LevelManagerDelegate {
    public:
        static MarathonManager& get();

        // Persistence
        void loadSaveData();
        void saveSaveData();

        // Run lifecycle
        void startNewRun();
        void persistActiveRun();
        bool hasSavedActiveRun() const;
        void restoreSavedRun();
        void discardSavedRun();
        void abandonRun();
        void finishRun(bool completedGoal, bool timedOut);
        void tick(float dt);

        // State queries
        bool isRunActive() const { return m_runActive; }
        bool isInMarathonPlay() const { return m_runActive && m_inMarathonPlay; }
        bool isTimerPaused() const { return m_timerPaused; }
        bool isGameOverSequenceActive() const { return m_gameOverActive; }
        bool isRollingLevel() const { return m_isRolling; }

        double getTotalTime() const { return m_totalTime; }
        double getCurrentLevelTime() const { return m_currentLevelTime; }
        double getTimeLimitSeconds() const;
        double getRemainingTime() const;
        double getSkipPenaltySeconds() const;
        int getTargetLevels() const;
        int getCurrentStreak() const { return m_currentStreak; }
        int getBestStreak() const { return m_saveData.bestStreak; }
        int getSkipsUsed() const { return m_skipsUsed; }

        // Split helpers (LiveSplit comparison)
        std::optional<double> getBestSplitAt(size_t index) const;
        // Returns delta (currentTime - pbTime): positive = behind/red, negative = ahead/green
        std::optional<double> getCurrentDelta() const;
        std::vector<LevelSplit> const& getCurrentSplits() const { return m_currentSplits; }

        // Current rolled level
        GJGameLevel* getCurrentLevel() const { return m_currentLevel.data(); }
        void setInMarathonPlay(bool active) { m_inMarathonPlay = active; }
        void setTimerPaused(bool paused) { m_timerPaused = paused; }
        bool shouldReturnToMarathon() const { return m_returnToMarathon; }
        void setShouldReturnToMarathon(bool val) { m_returnToMarathon = val; }
        bool isViewingMarathonLevelPage() const { return m_viewingLevelPage; }
        void setViewingMarathonLevelPage(bool val) { m_viewingLevelPage = val; }
        bool isCurrentLevelAcknowledged() const { return m_levelAcknowledged; }
        void setCurrentLevelAcknowledged(bool val) { m_levelAcknowledged = val; }
        bool hasExitedMarathonMenu() const { return m_exitedMarathonMenu; }
        void setExitedMarathonMenu(bool val) { m_exitedMarathonMenu = val; }
        bool wasLastLevelCompleted() const { return m_lastLevelCompleted; }
        void setLastLevelCompleted(bool val) { m_lastLevelCompleted = val; }
        void setAutoOpenRolledPopup(bool val) { m_autoOpenRolledPopup = val; }
        bool consumeAutoOpenRolledPopup() {
            bool val = m_autoOpenRolledPopup;
            m_autoOpenRolledPopup = false;
            return val;
        }

        // Actions
        void rollRandomLevel(std::function<void(GJGameLevel*, std::string const&)> callback = nullptr);
        bool canSkipLevel() const;
        bool skipCurrentLevel(std::function<void(GJGameLevel*, std::string const&)> onRolled = nullptr);
        void onCurrentLevelCompleted();
        void triggerGameOverSequence(PlayLayer* playLayer);

        // Pending summary popup when returning to MarathonLayer
        std::optional<RunRecord> consumePendingSummary();

        // History access
        std::vector<RunRecord> const& getHistory() const { return m_saveData.history; }
        void toggleRunPinned(size_t index);
        void clearHistory();

        // LevelManagerDelegate overrides (Geode v6 uses std::string instead of gd::string)
        void loadLevelsFinished(cocos2d::CCArray* levels, char const* key, int type) override;
        void loadLevelsFailed(char const* key, int type) override;
        void setupPageInfo(std::string info, char const* key) override;

    private:
        MarathonManager();
        asp::fs::Path getSavePath() const;
        std::string getCurrentTimestamp() const;
        void finishRoll(GJGameLevel* level, std::string const& error);

        MarathonSaveData m_saveData;

        bool m_runActive = false;
        bool m_inMarathonPlay = false;
        bool m_timerPaused = true;
        bool m_returnToMarathon = false;
        bool m_viewingLevelPage = false;
        bool m_levelAcknowledged = true;
        bool m_exitedMarathonMenu = true;
        bool m_lastLevelCompleted = false;
        bool m_autoOpenRolledPopup = false;
        bool m_gameOverActive = false;
        bool m_isRolling = false;
        int m_rollRetryCount = 0;
        int m_knownRatedTotal = 0;

        double m_totalTime = 0.0;
        double m_currentLevelTime = 0.0;
        int m_currentStreak = 0;
        int m_skipsUsed = 0;

        geode::Ref<GJGameLevel> m_currentLevel = nullptr;
        std::vector<LevelSplit> m_currentSplits;
        std::unordered_set<int> m_seenLevelIDs;
        std::optional<RunRecord> m_pendingSummary;

        std::function<void(GJGameLevel*, std::string const&)> m_rollCallback;
    };
}