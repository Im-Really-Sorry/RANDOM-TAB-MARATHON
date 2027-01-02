#pragma once

#include <matjson.hpp>
#include <optional>
#include <string>
#include <vector>

namespace marathon {
    struct LevelSplit {
        int levelID = 0;
        std::string levelName;
        std::string creatorName;
        int accountID = 0;
        double levelTime = 0.0;        // Time spent on this level
        double cumulativeTime = 0.0;   // Total run time when cleared/skipped
        bool skipped = false;
        bool completed = false;
    };

    struct RunRecord {
        std::string timestamp;         // e.g. "2026-12-30 14:30"
        int streak = 0;                // Levels beaten in this run
        int skipsUsed = 0;
        int targetLevels = 200;
        double timeLimitSeconds = 7200.0;
        double totalTimeSeconds = 0.0;
        bool completedGoal = false;    // Beat all targetLevels before timeout
        bool timedOut = false;
        bool isNewBestStreak = false;
        bool pinned = false;
        std::vector<LevelSplit> levels;
    };

    struct ActiveRunSave {
        double totalTime = 0.0;
        double currentLevelTime = 0.0;
        int currentStreak = 0;
        int skipsUsed = 0;
        int currentLevelID = 0;
        std::vector<LevelSplit> currentSplits;
        std::vector<int> seenLevelIDs;
    };

    struct MarathonSaveData {
        int bestStreak = 0;
        std::vector<double> bestSplits;
        std::vector<RunRecord> history;
        std::optional<ActiveRunSave> activeRun;
    };
}

template <>
struct matjson::Serialize<marathon::LevelSplit> {
    static geode::Result<marathon::LevelSplit> fromJson(matjson::Value const& value) {
        marathon::LevelSplit s;
        s.levelID = value["levelID"].asInt().unwrapOr(0);
        s.levelName = value["levelName"].asString().unwrapOr("Unknown");
        s.creatorName = value["creatorName"].asString().unwrapOr("Unknown");
        s.accountID = value["accountID"].asInt().unwrapOr(0);
        s.levelTime = value["levelTime"].asDouble().unwrapOr(0.0);
        s.cumulativeTime = value["cumulativeTime"].asDouble().unwrapOr(0.0);
        s.skipped = value["skipped"].asBool().unwrapOr(false);
        s.completed = value["completed"].asBool().unwrapOr(false);
        return geode::Ok(s);
    }

    static matjson::Value toJson(marathon::LevelSplit const& s) {
        return matjson::makeObject({
            { "levelID", s.levelID },
            { "levelName", s.levelName },
            { "creatorName", s.creatorName },
            { "accountID", s.accountID },
            { "levelTime", s.levelTime },
            { "cumulativeTime", s.cumulativeTime },
            { "skipped", s.skipped },
            { "completed", s.completed }
        });
    }
};

template <>
struct matjson::Serialize<marathon::RunRecord> {
    static geode::Result<marathon::RunRecord> fromJson(matjson::Value const& value) {
        marathon::RunRecord r;
        r.timestamp = value["timestamp"].asString().unwrapOr("");
        r.streak = value["streak"].asInt().unwrapOr(0);
        r.skipsUsed = value["skipsUsed"].asInt().unwrapOr(0);
        r.targetLevels = value["targetLevels"].asInt().unwrapOr(200);
        r.timeLimitSeconds = value["timeLimitSeconds"].asDouble().unwrapOr(7200.0);
        r.totalTimeSeconds = value["totalTimeSeconds"].asDouble().unwrapOr(0.0);
        r.completedGoal = value["completedGoal"].asBool().unwrapOr(false);
        r.timedOut = value["timedOut"].asBool().unwrapOr(false);
        r.isNewBestStreak = value["isNewBestStreak"].asBool().unwrapOr(false);
        r.pinned = value["pinned"].asBool().unwrapOr(false);
        if (auto levelsRes = value["levels"].as<std::vector<marathon::LevelSplit>>(); levelsRes) {
            r.levels = levelsRes.unwrap();
        }
        return geode::Ok(r);
    }

    static matjson::Value toJson(marathon::RunRecord const& r) {
        return matjson::makeObject({
            { "timestamp", r.timestamp },
            { "streak", r.streak },
            { "skipsUsed", r.skipsUsed },
            { "targetLevels", r.targetLevels },
            { "timeLimitSeconds", r.timeLimitSeconds },
            { "totalTimeSeconds", r.totalTimeSeconds },
            { "completedGoal", r.completedGoal },
            { "timedOut", r.timedOut },
            { "isNewBestStreak", r.isNewBestStreak },
            { "pinned", r.pinned },
            { "levels", r.levels }
        });
    }
};

template <>
struct matjson::Serialize<marathon::ActiveRunSave> {
    static geode::Result<marathon::ActiveRunSave> fromJson(matjson::Value const& value) {
        marathon::ActiveRunSave a;
        a.totalTime = value["totalTime"].asDouble().unwrapOr(0.0);
        a.currentLevelTime = value["currentLevelTime"].asDouble().unwrapOr(0.0);
        a.currentStreak = value["currentStreak"].asInt().unwrapOr(0);
        a.skipsUsed = value["skipsUsed"].asInt().unwrapOr(0);
        a.currentLevelID = value["currentLevelID"].asInt().unwrapOr(0);
        if (auto s = value["currentSplits"].as<std::vector<marathon::LevelSplit>>(); s) {
            a.currentSplits = s.unwrap();
        }
        if (auto ids = value["seenLevelIDs"].as<std::vector<int>>(); ids) {
            a.seenLevelIDs = ids.unwrap();
        }
        return geode::Ok(a);
    }

    static matjson::Value toJson(marathon::ActiveRunSave const& a) {
        return matjson::makeObject({
            { "totalTime", a.totalTime },
            { "currentLevelTime", a.currentLevelTime },
            { "currentStreak", a.currentStreak },
            { "skipsUsed", a.skipsUsed },
            { "currentLevelID", a.currentLevelID },
            { "currentSplits", a.currentSplits },
            { "seenLevelIDs", a.seenLevelIDs }
        });
    }
};

template <>
struct matjson::Serialize<marathon::MarathonSaveData> {
    static geode::Result<marathon::MarathonSaveData> fromJson(matjson::Value const& value) {
        marathon::MarathonSaveData d;
        d.bestStreak = value["bestStreak"].asInt().unwrapOr(0);
        if (auto splitsRes = value["bestSplits"].as<std::vector<double>>(); splitsRes) {
            d.bestSplits = splitsRes.unwrap();
        }
        if (auto histRes = value["history"].as<std::vector<marathon::RunRecord>>(); histRes) {
            d.history = histRes.unwrap();
        }
        if (value.contains("activeRun") && !value["activeRun"].isNull()) {
            if (auto actRes = value["activeRun"].as<marathon::ActiveRunSave>(); actRes) {
                d.activeRun = actRes.unwrap();
            }
        }
        return geode::Ok(d);
    }

    static matjson::Value toJson(marathon::MarathonSaveData const& d) {
        matjson::Value obj = matjson::makeObject({
            { "bestStreak", d.bestStreak },
            { "bestSplits", d.bestSplits },
            { "history", d.history }
        });
        if (d.activeRun.has_value()) {
            obj.set("activeRun", d.activeRun.value());
        }
        return obj;
    }
};
