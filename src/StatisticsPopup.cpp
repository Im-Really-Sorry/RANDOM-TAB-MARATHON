#include "StatisticsPopup.hpp"
#include "MarathonManager.hpp"
#include "RunSummaryPopup.hpp"
#include "AssetConfig.hpp"
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ScrollLayer.hpp>

using namespace geode::prelude;

namespace marathon {
    StatisticsPopup* StatisticsPopup::create() {
        auto ret = new StatisticsPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool StatisticsPopup::init() {
        if (!Popup::init(420.f, 280.f)) return false;

        this->setTitle("MARATHON STATISTICS");
        auto size = m_mainLayer->getContentSize();

        m_summaryLbl = Label::create("", assets::kGoldFont);
        m_summaryLbl->setPosition({ size.width / 2.f, size.height - 46.f });
        m_summaryLbl->setLimitLabelWidth(380.f, 0.52f, 0.28f);
        m_mainLayer->addChild(m_summaryLbl);

        auto* listBg = NineSlice::create("square02b_001.png");
        listBg->setColor({ 0, 0, 0 });
        listBg->setOpacity(95);
        listBg->setContentSize({ 384.f, 174.f });
        listBg->setPosition({ size.width / 2.f, 130.f });
        m_mainLayer->addChild(listBg);

        m_listContainer = CCNode::create();
        m_listContainer->setPosition({ 0.f, 0.f });
        m_listContainer->setContentSize(size);
        m_mainLayer->addChild(m_listContainer);

        m_pageLbl = Label::create("", assets::kSmallFont);
        m_pageLbl->setAnchorPoint({ 1.f, 0.5f });
        m_pageLbl->setPosition({ size.width - 20.f, 22.f });
        m_pageLbl->setScale(0.65f);
        m_pageLbl->setColor({ 220, 235, 255 });
        m_mainLayer->addChild(m_pageLbl);

        auto* prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        prevSpr->setScale(0.65f);
        m_prevBtn = CCMenuItemExt::createSpriteExtra(prevSpr, [this](CCMenuItemSpriteExtra*) {
            if (m_currentPage > 0) {
                --m_currentPage;
                this->rebuildList();
            }
        });
        m_prevBtn->setPosition({ -20.f, 130.f });
        m_buttonMenu->addChild(m_prevBtn);

        auto* nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_03_001.png");
        nextSpr->setFlipX(true);
        nextSpr->setScale(0.65f);
        m_nextBtn = CCMenuItemExt::createSpriteExtra(nextSpr, [this](CCMenuItemSpriteExtra*) {
            auto const& history = MarathonManager::get().getHistory();
            size_t totalPages = history.empty() ? 1 : (history.size() + kRunsPerPage - 1) / kRunsPerPage;
            if (m_currentPage + 1 < totalPages) {
                ++m_currentPage;
                this->rebuildList();
            }
        });
        m_nextBtn->setPosition({ size.width + 20.f, 130.f });
        m_buttonMenu->addChild(m_nextBtn);

        auto* clearSpr = ButtonSprite::create("Clear History", 90, true, assets::kBodyFont, "GJ_button_06.png", 26.f, 0.55f);
        auto* clearBtn = CCMenuItemExt::createSpriteExtra(clearSpr, [this](CCMenuItemSpriteExtra*) {
            createQuickPopup(
                "Clear History",
                "Delete all saved marathon runs and personal best splits?",
                "Cancel",
                "Clear",
                [this](FLAlertLayer*, bool confirmed) {
                    if (confirmed) {
                        MarathonManager::get().clearHistory();
                        m_currentPage = 0;
                        this->rebuildList();
                    }
                }
            );
        });
        clearBtn->setPosition({ size.width / 2.f, 22.f });
        m_buttonMenu->addChild(clearBtn);

        this->rebuildList();
        return true;
    }

    void StatisticsPopup::rebuildList() {
        auto& mgr = MarathonManager::get();
        auto const& history = mgr.getHistory();
        auto size = m_mainLayer->getContentSize();

        size_t totalPages = history.empty() ? 1 : (history.size() + kRunsPerPage - 1) / kRunsPerPage;
        if (m_currentPage >= totalPages) {
            m_currentPage = totalPages - 1;
        }

        m_summaryLbl->setText(fmt::format(
            "Best Streak: {}   |   Total Runs: {}",
            mgr.getBestStreak(),
            history.size()
        ));

        if (m_pageLbl) {
            m_pageLbl->setText(fmt::format("Page {}/{}", m_currentPage + 1, totalPages));
            m_pageLbl->setVisible(totalPages > 1);
        }
        if (m_prevBtn) {
            m_prevBtn->setVisible(totalPages > 1 && m_currentPage > 0);
            m_prevBtn->setEnabled(m_currentPage > 0);
        }
        if (m_nextBtn) {
            m_nextBtn->setVisible(totalPages > 1 && m_currentPage + 1 < totalPages);
            m_nextBtn->setEnabled(m_currentPage + 1 < totalPages);
        }

        m_listContainer->removeAllChildren();

        auto* scroll = ScrollLayer::create({ 376.f, 168.f });
        scroll->setAnchorPoint({ 0.5f, 0.5f });
        scroll->ignoreAnchorPointForPosition(false);
        scroll->setPosition({ size.width / 2.f, 130.f });

        auto* content = scroll->m_contentLayer;
        float rowH = 38.f;

        if (history.empty()) {
            content->setContentSize({ 376.f, 168.f });
            auto* emptyLbl = Label::create("No completed runs yet.\nStart a marathon from the Play menu!", assets::kSmallFont);
            emptyLbl->setAlignment(Label::Alignment::Center);
            emptyLbl->setPosition({ 188.f, 84.f });
            emptyLbl->setScale(0.75f);
            content->addChild(emptyLbl);
        } else {
            size_t startIdx = m_currentPage * kRunsPerPage;
            size_t endIdx = std::min(history.size(), startIdx + kRunsPerPage);
            size_t count = endIdx - startIdx;

            float totalH = std::max(168.f, static_cast<float>(count) * rowH + 8.f);
            content->setContentSize({ 376.f, totalH });

            auto* rowsMenu = CCMenu::create();
            rowsMenu->setPosition({ 0.f, 0.f });
            rowsMenu->setContentSize({ 376.f, totalH });
            rowsMenu->setZOrder(5);
            content->addChild(rowsMenu);

            float y = totalH - 22.f;
            for (size_t i = startIdx; i < endIdx; ++i) {
                auto record = history[i];

                auto* rowBg = NineSlice::create("square02b_001.png");
                rowBg->setColor({ 30, 45, 80 });
                rowBg->setOpacity(150);
                rowBg->setContentSize({ 368.f, 33.f });
                rowBg->setPosition({ 188.f, y });
                content->addChild(rowBg, 0);

                auto* titleLbl = Label::create(
                    fmt::format("Run #{}  •  {}", history.size() - i, record.timestamp),
                    assets::kSmallFont
                );
                titleLbl->setAnchorPoint({ 0.f, 0.5f });
                titleLbl->setPosition({ 14.f, y + 7.f });
                titleLbl->setScale(0.6f);
                titleLbl->setColor({ 200, 230, 255 });
                content->addChild(titleLbl, 1);

                auto* detailLbl = Label::create(
                    fmt::format(
                        "Streak: {}/{}   Skips: {}   Time: {}{}",
                        record.streak,
                        record.targetLevels,
                        record.skipsUsed,
                        assets::formatTime(record.totalTimeSeconds, false),
                        record.isNewBestStreak ? "  [PB]" : ""
                    ),
                    assets::kBodyFont
                );
                detailLbl->setAnchorPoint({ 0.f, 0.5f });
                detailLbl->setPosition({ 14.f, y - 7.f });
                detailLbl->setLimitLabelWidth(270.f, 0.30f, 0.20f);
                detailLbl->setColor(record.completedGoal
                    ? ccColor3B{ 80, 255, 100 }
                    : ccColor3B{ 255, 255, 255 });
                content->addChild(detailLbl, 1);

                auto* viewSpr = ButtonSprite::create("View", 44, true, assets::kBodyFont, "GJ_button_01.png", 22.f, 0.5f);
                auto* viewBtn = CCMenuItemExt::createSpriteExtra(viewSpr, [record](CCMenuItemSpriteExtra*) {
                    RunSummaryPopup::create(record)->show();
                });
                viewBtn->setPosition({ 336.f, y });
                rowsMenu->addChild(viewBtn);

                y -= rowH;
            }
        }

        scroll->moveToTop();
        m_listContainer->addChild(scroll);
    }
}
