#include "RunSummaryPopup.hpp"
#include "AssetConfig.hpp"
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ScrollLayer.hpp>

using namespace geode::prelude;

namespace marathon {
    // CCMenu subclass that ignores touches outside its parent ScrollLayer's visible rect
    // so scrolled-out clickable rows never fire phantom clicks on long run lists.
    class ClippedScrollMenu : public CCMenu {
    public:
        CCNode* m_clipNode = nullptr;

        static ClippedScrollMenu* create(CCNode* clipNode) {
            auto ret = new ClippedScrollMenu();
            if (ret && ret->init()) {
                ret->m_clipNode = clipNode;
                ret->autorelease();
                return ret;
            }
            delete ret;
            return nullptr;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            if (m_clipNode) {
                CCPoint local = m_clipNode->convertTouchToNodeSpace(touch);
                CCSize s = m_clipNode->getContentSize();
                CCRect bounds(0.f, 0.f, s.width, s.height);
                if (!bounds.containsPoint(local)) {
                    return false;
                }
            }
            return CCMenu::ccTouchBegan(touch, event);
        }
    };

    RunSummaryPopup* RunSummaryPopup::create(RunRecord const& record) {
        auto ret = new RunSummaryPopup();
        if (ret && ret->init(record)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool RunSummaryPopup::init(RunRecord const& record) {
        if (!Popup::init(450.f, 278.f)) return false;

        std::string titleText = record.completedGoal
            ? "MARATHON COMPLETE!"
            : (record.timedOut ? "RUN OVER - TIME UP!" : "RUN SUMMARY");
        this->setTitle(titleText);

        auto size = m_mainLayer->getContentSize();

        auto statsText = fmt::format(
            "Streak: {} / {}   |   Skips: {}   |   Time: {}",
            record.streak,
            record.targetLevels,
            record.skipsUsed,
            assets::formatTime(record.totalTimeSeconds, false)
        );
        auto* statsLbl = Label::create(statsText, assets::kGoldFont);
        statsLbl->setPosition({ size.width / 2.f, size.height - 46.f });
        statsLbl->setLimitLabelWidth(400.f, 0.5f, 0.25f);
        m_mainLayer->addChild(statsLbl);

        if (record.isNewBestStreak) {
            auto* pbLbl = Label::create("NEW PERSONAL BEST STREAK!", assets::kBodyFont);
            pbLbl->setPosition({ size.width / 2.f, size.height - 64.f });
            pbLbl->setScale(0.38f);
            pbLbl->setColor({ 80, 255, 100 });
            m_mainLayer->addChild(pbLbl);
        }

        // Scrollable list of played levels: Level Name | Creator | Status | Time
        auto* listBg = NineSlice::create("square02b_001.png");
        listBg->setColor({ 0, 0, 0 });
        listBg->setOpacity(95);
        listBg->setContentSize({ 410.f, 152.f });
        listBg->setPosition({ size.width / 2.f, 124.f });
        m_mainLayer->addChild(listBg);

        auto* scroll = ScrollLayer::create({ 402.f, 144.f });
        scroll->setAnchorPoint({ 0.5f, 0.5f });
        scroll->ignoreAnchorPointForPosition(false);
        scroll->setPosition({ size.width / 2.f, 124.f });

        auto* content = scroll->m_contentLayer;
        float rowH = 24.f;
        float totalH = std::max(144.f, static_cast<float>(record.levels.size()) * rowH + 10.f);
        content->setContentSize({ 402.f, totalH });

        auto* listMenu = ClippedScrollMenu::create(scroll);
        listMenu->setPosition({ 0.f, 0.f });
        listMenu->setContentSize({ 402.f, totalH });
        content->addChild(listMenu, 5);

        float y = totalH - 14.f;
        if (record.levels.empty()) {
            auto* emptyLbl = Label::create("No levels played in this run.", assets::kSmallFont);
            emptyLbl->setPosition({ 201.f, 72.f });
            emptyLbl->setScale(0.7f);
            content->addChild(emptyLbl);
        } else {
            for (size_t i = 0; i < record.levels.size(); ++i) {
                auto const& lvl = record.levels[i];

                std::string status = lvl.completed ? "CLEAR" : (lvl.skipped ? "SKIP" : "DNF");
                ccColor3B statusColor = lvl.completed
                    ? ccColor3B{ 80, 255, 100 }
                    : (lvl.skipped ? ccColor3B{ 255, 190, 60 } : ccColor3B{ 255, 85, 85 });

                // 1. Level Name label rendered directly on content
                auto* nameLbl = Label::create(
                    fmt::format("{}. {}", i + 1, lvl.levelName),
                    assets::kSmallFont
                );
                nameLbl->setAnchorPoint({ 0.f, 0.5f });
                nameLbl->setPosition({ 8.f, y });
                nameLbl->setLimitLabelWidth(140.f, 0.62f, 0.30f);
                nameLbl->setColor({ 220, 240, 255 });
                content->addChild(nameLbl, 2);

                CCSize nameSize = nameLbl->getScaledContentSize();
                float nameW = std::min(140.f, std::max(16.f, nameSize.width));
                float nameH = std::min(rowH - 2.f, std::max(12.f, nameSize.height + 2.f));

                int levelID = lvl.levelID;
                auto* nameHit = CCNode::create();
                nameHit->setContentSize({ nameW, nameH });
                nameHit->setAnchorPoint({ 0.f, 0.5f });
                nameHit->ignoreAnchorPointForPosition(false);
                auto* nameBtn = CCMenuItemExt::createSpriteExtra(nameHit, [levelID](CCMenuItemSpriteExtra*) {
                    if (levelID <= 0) return;
                    if (auto* saved = GameLevelManager::sharedState()->getSavedLevel(levelID)) {
                        CCDirector::sharedDirector()->pushScene(
                            CCTransitionFade::create(0.3f, LevelInfoLayer::scene(saved, false))
                        );
                    } else {
                        auto* search = GJSearchObject::create(SearchType::Search, std::to_string(levelID));
                        CCDirector::sharedDirector()->pushScene(
                            CCTransitionFade::create(0.3f, LevelBrowserLayer::scene(search))
                        );
                    }
                });
                nameBtn->setContentSize({ nameW, nameH });
                nameBtn->ignoreAnchorPointForPosition(false);
                nameBtn->setAnchorPoint({ 0.f, 0.5f });
                nameBtn->setPosition({ 8.f, y });
                listMenu->addChild(nameBtn);

                // 2. Creator Name label rendered directly on content
                std::string creatorText = lvl.creatorName.empty() ? "Unknown" : lvl.creatorName;
                auto* creatorLbl = Label::create(creatorText, assets::kSmallFont);
                creatorLbl->setAnchorPoint({ 0.f, 0.5f });
                creatorLbl->setPosition({ 156.f, y });
                creatorLbl->setLimitLabelWidth(104.f, 0.58f, 0.28f);
                creatorLbl->setColor({ 255, 220, 90 });
                content->addChild(creatorLbl, 2);

                CCSize creatorSize = creatorLbl->getScaledContentSize();
                float creatorW = std::min(104.f, std::max(16.f, creatorSize.width));
                float creatorH = std::min(rowH - 2.f, std::max(12.f, creatorSize.height + 2.f));

                int accountID = lvl.accountID;
                auto* creatorHit = CCNode::create();
                creatorHit->setContentSize({ creatorW, creatorH });
                creatorHit->setAnchorPoint({ 0.f, 0.5f });
                creatorHit->ignoreAnchorPointForPosition(false);
                auto* creatorBtn = CCMenuItemExt::createSpriteExtra(creatorHit, [accountID, creatorText](CCMenuItemSpriteExtra*) {
                    if (accountID > 0) {
                        ProfilePage::create(accountID, false)->show();
                    } else if (!creatorText.empty() && creatorText != "Unknown") {
                        auto* search = GJSearchObject::create(SearchType::Users, creatorText);
                        CCDirector::sharedDirector()->pushScene(
                            CCTransitionFade::create(0.3f, LevelBrowserLayer::scene(search))
                        );
                    }
                });
                creatorBtn->setContentSize({ creatorW, creatorH });
                creatorBtn->ignoreAnchorPointForPosition(false);
                creatorBtn->setAnchorPoint({ 0.f, 0.5f });
                creatorBtn->setPosition({ 156.f, y });
                listMenu->addChild(creatorBtn);

                // 3. Status column
                auto* statusLbl = Label::create(status, assets::kBodyFont);
                statusLbl->setAnchorPoint({ 0.5f, 0.5f });
                statusLbl->setPosition({ 296.f, y });
                statusLbl->setScale(0.30f);
                statusLbl->setColor(statusColor);
                content->addChild(statusLbl, 2);

                // 4. Time column
                auto* timeLbl = Label::create(
                    assets::formatTime(lvl.levelTime, true),
                    assets::kSmallFont
                );
                timeLbl->setAnchorPoint({ 1.f, 0.5f });
                timeLbl->setPosition({ 394.f, y });
                timeLbl->setScale(0.62f);
                content->addChild(timeLbl, 2);

                y -= rowH;
            }
        }

        scroll->moveToTop();
        m_mainLayer->addChild(scroll);

        auto* okSpr = ButtonSprite::create("OK", 70, true, assets::kBodyFont, "GJ_button_01.png", 30.f, 0.8f);
        auto* okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCMenuItemSpriteExtra*) {
            this->onClose(nullptr);
        });
        okBtn->setPosition({ size.width / 2.f, 24.f });
        m_buttonMenu->addChild(okBtn);

        return true;
    }
}
