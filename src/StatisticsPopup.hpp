#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>

namespace marathon {
    class StatisticsPopup : public geode::Popup {
    public:
        static StatisticsPopup* create();

    protected:
        static constexpr size_t kRunsPerPage = 10;

        bool init();
        void rebuildList();

    private:
        cocos2d::CCNode* m_listContainer = nullptr;
        geode::Label* m_summaryLbl = nullptr;
        geode::Label* m_pageLbl = nullptr;
        CCMenuItemSpriteExtra* m_prevBtn = nullptr;
        CCMenuItemSpriteExtra* m_nextBtn = nullptr;
        size_t m_currentPage = 0;
    };
}
