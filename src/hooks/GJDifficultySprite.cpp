#include <Geode/Geode.hpp>
#include <Geode/modify/GJDifficultySprite.hpp>
#include <array>
#include <chrono>
#include <random>

using namespace geode::prelude;

namespace {
    constexpr auto FIRE_ID = "animated-fire-sprite"_spr;
    constexpr int FRAME_COUNT = 8;

    float fireOffsetFor(GJFeatureState state) {
        return state == GJFeatureState::Epic ? 16.875f : 15.875f;
    }

    int randomStartFrame() {
        // Seeded once. std::random_device is avoided on purpose: on Android it opens
        // /dev/urandom every time it is constructed and throws if that fails.
        static std::mt19937 gen(static_cast<unsigned>(
            std::chrono::steady_clock::now().time_since_epoch().count()
        ));
        std::uniform_int_distribution<> dis(1, FRAME_COUNT);
        return dis(gen);
    }
}

class $modify(GJDifficultySprite) {
    // NOTE: the fire sprite is deliberately NOT cached in m_fields. Holding a raw,
    // unretained pointer to it (as v1.2.2 did) leaves a dangling pointer as soon as
    // the game rebuilds this sprite's children, e.g. when a level list refreshes after
    // a level is added to it. Using it afterwards crashed the game (seen on Android64).
    // Looking the sprite up by ID each time is always safe.

    void updateDifficultyFrame(int difficulty, GJDifficultyName name) {
        GJDifficultySprite::updateDifficultyFrame(difficulty, name);

        if (auto fireSpr = this->getChildByID(FIRE_ID)) {
            fireSpr->setPositionY(this->getContentHeight() / 2 + fireOffsetFor(m_featureState));
        }
    }

    void updateFeatureState(GJFeatureState state) {
        if (m_featureState == state && this->getChildByID(FIRE_ID)) {
            GJDifficultySprite::updateFeatureState(state);
            return;
        }

        if (auto oldFire = this->getChildByID(FIRE_ID)) {
            oldFire->removeFromParent();
        }

        GJDifficultySprite::updateFeatureState(state);

        char const* epicFrame = nullptr;
        char const* firePrefix = nullptr;
        switch (state) {
            case GJFeatureState::Epic:
                epicFrame = "GJ_epicCoin_001.png";
                firePrefix = "Epic";
                break;
            case GJFeatureState::Legendary:
                epicFrame = "GJ_epicCoin2_001.png";
                firePrefix = "Legendary";
                break;
            case GJFeatureState::Mythic:
                epicFrame = "GJ_epicCoin3_001.png";
                firePrefix = "Mythic";
                break;
            default:
                return;
        }

        // Collect every frame first. If any is missing (sheet not loaded, cache purged
        // on low memory, ...) keep the vanilla fire rather than passing a null frame to
        // CCArray / CCSprite, which crashes.
        auto spriteFrameCache = CCSpriteFrameCache::get();
        auto startFrame = randomStartFrame();
        auto spriteFrames = CCArray::create();
        for (int n = 0; n < FRAME_COUNT; n++) {
            auto index = (startFrame - 1 + n) % FRAME_COUNT + 1;
            auto frameName = fmt::format("{}Frame_{:02}.png"_spr, firePrefix, index);
            auto frame = spriteFrameCache->spriteFrameByName(frameName.c_str());
            if (!frame) {
                log::warn("Missing fire frame {}, keeping the vanilla fire", frameName);
                return;
            }
            spriteFrames->addObject(frame);
        }

        auto fireSpr = CCSprite::createWithSpriteFrame(static_cast<CCSpriteFrame*>(spriteFrames->objectAtIndex(0)));
        if (!fireSpr) return;

        auto epicFire = getChildBySpriteFrameName(this, epicFrame);
        if (epicFire) epicFire->setVisible(false);

        fireSpr->setPosition(this->getContentSize() / 2 + CCPoint { 0.f, fireOffsetFor(state) });
        fireSpr->setScale(epicFire ? epicFire->getScale() : 1.f);
        fireSpr->setID(FIRE_ID);
        fireSpr->runAction(CCRepeatForever::create(
            CCAnimate::create(CCAnimation::createWithSpriteFrames(spriteFrames, 1 / 12.f))
        ));
        this->addChild(fireSpr, -1);
    }
};
