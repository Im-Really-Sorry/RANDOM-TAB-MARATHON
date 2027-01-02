#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>
#include <string>

namespace marathon::assets {
    // -------------------------------------------------------------------------
    // Custom PNGs bundled in resources/ (declared under mod.json -> resources.files).
    // Loaded directly via Geode's expanded mod resource path; if a file fails to load,
    // each helper automatically falls back to vanilla GD art.
    // -------------------------------------------------------------------------
    inline constexpr const char* kSearchMarathonBtn = "marathon_search_btn.png";
    inline constexpr const char* kMenuTitle         = "menu_title.png";
    inline constexpr const char* kMenuBackground    = "menu_bg.png";
    inline constexpr const char* kBtnSettings       = "btn_settings.png";
    inline constexpr const char* kBtnPlay           = "btn_play.png";
    inline constexpr const char* kBtnStatistics     = "btn_statistics.png";
    inline constexpr const char* kSkipLevelBtn      = "skip_level_btn.png";
    inline constexpr const char* kGameOverGraphic   = "game_over_text.png";
    inline constexpr const char* kBtnPinRun         = "pin-profile-btn.png";
    inline constexpr const char* kBtnUnpinRun       = "unpin-profile-btn.png";

    // Fonts (swap these paths if you add custom bitmap fonts to resources/)
    inline constexpr const char* kTitleFont = "bigFont.fnt";
    inline constexpr const char* kBodyFont  = "bigFont.fnt";
    inline constexpr const char* kSmallFont = "chatFont.fnt";
    inline constexpr const char* kGoldFont  = "goldFont.fnt";

    inline cocos2d::CCSprite* tryLoadCustomSprite(char const* customName) {
        std::string sprName = geode::Mod::get()->expandSpriteName(customName);
        if (auto* spr = cocos2d::CCSprite::create(sprName.c_str())) {
            if (spr->getContentSize().width > 0.f && spr->getContentSize().height > 0.f) {
                return spr;
            }
        }
        return nullptr;
    }

    // Loads a mod-bundled custom sprite scaled to targetHeight (in GD points),
    // otherwise falls back to a GD sprite frame with fallbackScale.
    inline cocos2d::CCSprite* createSpriteOrFallback(
        char const* customName,
        char const* fallbackFrame,
        float fallbackScale = 1.f,
        float customTargetHeight = 0.f
    ) {
        if (auto* spr = tryLoadCustomSprite(customName)) {
            if (customTargetHeight > 0.f) {
                spr->setScale(customTargetHeight / spr->getContentSize().height);
            } else {
                spr->setScale(fallbackScale);
            }
            return spr;
        }
        // Vanilla GD fallback
        auto* fallback = cocos2d::CCSprite::createWithSpriteFrameName(fallbackFrame);
        if (!fallback) {
            fallback = cocos2d::CCSprite::create(fallbackFrame);
        }
        if (fallback) {
            fallback->setScale(fallbackScale);
        }
        return fallback;
    }

    // Loads a custom sprite if bundled (scaled to customTargetHeight when > 0),
    // otherwise creates a standard GD ButtonSprite.
    inline cocos2d::CCNode* createButtonOrFallback(
        char const* customName,
        char const* buttonText,
        char const* bgTexture = "GJ_button_01.png",
        float width = 0.f,
        float fontScale = 0.8f,
        float customTargetHeight = 0.f
    ) {
        if (auto* spr = tryLoadCustomSprite(customName)) {
            if (customTargetHeight > 0.f) {
                spr->setScale(customTargetHeight / spr->getContentSize().height);
            }
            return spr;
        }
        return ButtonSprite::create(
            buttonText,
            static_cast<int>(width),
            true,
            kBodyFont,
            bgTexture,
            30.f,
            fontScale
        );
    }

    // Loads a custom title graphic if bundled (scaled to customTargetHeight when > 0),
    // otherwise creates a styled geode::Label.
    inline cocos2d::CCNode* createTitleOrFallback(
        char const* customName,
        std::string const& text,
        float fontScale = 1.f,
        cocos2d::ccColor3B color = { 255, 255, 255 },
        float customTargetHeight = 0.f
    ) {
        if (auto* spr = tryLoadCustomSprite(customName)) {
            if (customTargetHeight > 0.f) {
                spr->setScale(customTargetHeight / spr->getContentSize().height);
            }
            return spr;
        }
        auto* label = geode::Label::create(text, kTitleFont);
        label->setAlignment(geode::Label::Alignment::Center);
        label->setScale(fontScale);
        label->setColor(color);
        return label;
    }

    // Helper for formatting elapsed/split times cleanly.
    inline std::string formatTime(double seconds, bool showCentiseconds = true) {
        if (seconds < 0.0) seconds = 0.0;
        int totalCentis = static_cast<int>(seconds * 100.0 + 0.5);
        int centis = totalCentis % 100;
        int totalSecs = totalCentis / 100;
        int secs = totalSecs % 60;
        int mins = (totalSecs / 60) % 60;
        int hours = totalSecs / 3600;

        if (hours > 0) {
            if (showCentiseconds) {
                return fmt::format("{}:{:02}:{:02}.{:02}", hours, mins, secs, centis);
            }
            return fmt::format("{}:{:02}:{:02}", hours, mins, secs);
        }
        if (showCentiseconds) {
            return fmt::format("{}:{:02}.{:02}", mins, secs, centis);
        }
        return fmt::format("{}:{:02}", mins, secs);
    }

    // LiveSplit-style delta formatter: positive (+) = losing time (behind PB), negative (-) = gaining time (ahead of PB)
    inline std::string formatDelta(double deltaSeconds) {
        char sign = deltaSeconds >= 0.0 ? '+' : '-';
        double absVal = std::abs(deltaSeconds);
        if (absVal >= 60.0) {
            int mins = static_cast<int>(absVal) / 60;
            double rem = absVal - mins * 60;
            return fmt::format("{}{}:{:04.1f}", sign, mins, rem);
        }
        return fmt::format("{}{:.1f}", sign, absVal);
    }
}
