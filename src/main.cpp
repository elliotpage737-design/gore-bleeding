#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <chrono>
#include <optional>
#include <random>

using namespace geode::prelude;

static float rnd(float a, float b) {
    static std::mt19937 rng{std::random_device{}()};
    return std::uniform_real_distribution<float>(a, b)(rng);
}

class $modify(GorePlayLayer, PlayLayer) {
    struct Fields {
        CCDrawNode* floor = nullptr;
        int splats = 0;
        double lastHit[2] = {0, 0};
        std::optional<std::pair<ccColor3B, ccColor3B>> paint[2];
    };

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        if (!player || object == m_anticheatSpike) {
            PlayLayer::destroyPlayer(player, object);
            return;
        }
        // No dying. Normal mode stops saving progress
        if (!m_isPracticeMode) m_isTestMode = true;

        int i = player == m_player2 ? 1 : 0;
        double now = std::chrono::duration<double>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        if (now - m_fields->lastHit[i] < 0.5) return;
        m_fields->lastHit[i] = now;

        if (player->m_isBird || player->m_isDart) electrocute(player, i);
        else bleed(player);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        PlayerObject* players[2] = {m_player1, m_player2};
        for (int i = 0; i < 2; i++) {
            auto& paint = m_fields->paint[i];
            if (players[i] && paint) {
                players[i]->setColor(paint->first);
                players[i]->setSecondColor(paint->second);
                paint.reset();
            }
            m_fields->lastHit[i] = 0;
        }
    }

    void fling(CCDrawNode* bit, CCPoint from, float floorY, float time) {
        bit->setPosition(from);
        m_objectLayer->addChild(bit, 1000);
        bit->runAction(CCJumpBy::create(
            time, {rnd(-90, 90), floorY - from.y}, rnd(20, 80), 1));
        bit->runAction(CCRotateBy::create(time, rnd(-360, 360)));
        bit->runAction(CCSequence::create(
            CCDelayTime::create(time * 0.7f),
            CCScaleTo::create(time * 0.3f, 0),
            CCRemoveSelf::create(), nullptr));
    }

    void bleed(PlayerObject* player) {
        auto color = ccc4FFromccc3B(
            Mod::get()->getSettingValue<ccColor3B>("color"));
        auto count = Mod::get()->getSettingValue<int64_t>("drops");
        CCPoint pos = player->getPosition();
        float floorY = pos.y + (player->m_isUpsideDown ? 15 : -15);

        auto& floor = m_fields->floor;
        if (!floor) {
            floor = CCDrawNode::create();
            m_objectLayer->addChild(floor, 999);
        }
        if (++m_fields->splats % 50 == 0) floor->clear();
        for (int i = 0; i < 35; i++) {
            floor->drawDot({pos.x + rnd(-35, 35), floorY + rnd(-2, 2)},
                rnd(1, 3.5f), color);
        }

        auto stain = static_cast<CCDrawNode*>(player->getChildByID("blood"_spr));
        if (!stain) {
            stain = CCDrawNode::create();
            stain->setID("blood"_spr);
            stain->setPosition(ccpMult(
                ccpFromSize(player->getContentSize()), 0.5f));
            player->addChild(stain, 100);
        }
        if (m_fields->splats % 5 == 0) stain->clear();
        for (int i = 0; i < 6; i++) {
            stain->drawDot({rnd(-11, 11), rnd(-11, 11)}, rnd(1, 3), color);
        }

        for (int i = 0; i < count; i++) {
            auto drop = CCDrawNode::create();
            drop->drawDot({0, 0}, rnd(1, 3.5f), color);
            fling(drop, pos, floorY, rnd(0.4f, 0.9f));
        }
    }

    void electrocute(PlayerObject* player, int i) {
        CCPoint pos = player->getPosition();
        float floorY = pos.y + (player->m_isUpsideDown ? 15 : -15);

        // Flashing lightning
        auto zap = CCDrawNode::create();
        zap->setPosition(pos);
        for (int bolt = 0; bolt < 6; bolt++) {
            CCPoint last = {0, 0};
            float dx = rnd(-1, 1), dy = rnd(-1, 1);
            for (int s = 1; s <= 4; s++) {
                CCPoint next = {dx * s * 8 + rnd(-6, 6), dy * s * 8 + rnd(-6, 6)};
                zap->drawSegment(last, next, 0.8f, ccc4f(0.4f, 0.8f, 1, 1));
                last = next;
            }
        }
        m_objectLayer->addChild(zap, 1001);
        zap->runAction(CCSequence::create(
            CCBlink::create(0.6f, 8), CCRemoveSelf::create(), nullptr));

        // Strip the skin to bare gray
        auto& paint = m_fields->paint[i];
        if (!paint) paint = std::make_pair(
            player->m_playerColor1, player->m_playerColor2);
        player->setColor({120, 125, 130});
        player->setSecondColor({190, 195, 200});

        // Metal and plastic pieces breaking off slowly
        for (int n = 0; n < 16; n++) {
            bool metal = rnd(0, 1) < 0.62f;
            float w = rnd(2, 5), h = rnd(1.5f, 4);
            CCPoint shape[4] = {
                {-w, -h}, {w, -h * 0.6f}, {w * 0.7f, h}, {-w * 0.8f, h * 0.7f}};
            auto bit = CCDrawNode::create();
            bit->drawPolygon(shape, 4,
                metal ? ccc4f(0.55f, 0.58f, 0.62f, 1) : ccc4f(0.12f, 0.12f, 0.14f, 1),
                0.5f,
                metal ? ccc4f(0.9f, 0.92f, 0.95f, 1) : ccc4f(0.4f, 0.4f, 0.45f, 1));
            fling(bit, pos, floorY, rnd(1.2f, 2.2f));
        }
    }
};
