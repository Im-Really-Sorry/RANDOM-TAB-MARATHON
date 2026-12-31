#pragma once

#include <Geode/Geode.hpp>

namespace marathon {
    class MarathonLayer : public cocos2d::CCLayer {
    public:
        static MarathonLayer* create();
        static cocos2d::CCScene* scene();

    protected:
        bool init() override;
        void update(float dt) override;
        void keyBackClicked() override;
        void onBack(cocos2d::CCObject* sender);

    private:
        cocos2d::CCSprite* m_bg1 = nullptr;
        cocos2d::CCSprite* m_bg2 = nullptr;
        float m_bgScaledWidth = 0.f;
    };
}
