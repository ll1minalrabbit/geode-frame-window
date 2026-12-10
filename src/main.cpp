#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <deque>

using namespace geode::prelude;

struct PlayerSnapshot {
    int step;
    CCPoint position;
    double yVelocity;
    float rotation;
    bool isUpsideDown;
    bool isOnGround;
};

class $modify(MobileFrameWindowLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* windowLabel = nullptr;
        std::deque<PlayerSnapshot> stateHistory;
        bool isSimulating = false;
        int currentStep = 0;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        m_fields->windowLabel = CCLabelBMFont::create("Win: --", "bigFont.fnt");
        m_fields->windowLabel->setScale(0.38f);
        m_fields->windowLabel->setOpacity(200);
        // Kept slightly below top edge for mobile aspect ratios & cutouts
        m_fields->windowLabel->setPosition({ winSize.width / 2.f, winSize.height - 28.f });
        m_fields->windowLabel->setID("mobile-frame-window-label"_spr);

        if (m_uiLayer) {
            m_uiLayer->addChild(m_fields->windowLabel);
        }

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->stateHistory.clear();
        m_fields->currentStep = 0;
        if (m_fields->windowLabel) {
            m_fields->windowLabel->setString("Win: --");
        }
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (m_fields->isSimulating || !m_player1 || m_player1->m_isDead) return;

        m_fields->currentStep++;

        PlayerSnapshot snap;
        snap.step = m_fields->currentStep;
        snap.position = m_player1->getPosition();
        snap.yVelocity = m_player1->m_yVelocity;
        snap.rotation = m_player1->getRotation();
        snap.isUpsideDown = m_player1->m_isUpsideDown;
        snap.isOnGround = m_player1->m_isOnGround;

        m_fields->stateHistory.push_back(snap);
        if (m_fields->stateHistory.size() > 24) {
            m_fields->stateHistory.pop_front();
        }
    }

    bool testSurvival(const PlayerSnapshot& startState, int clickStep, bool down, int button) {
        auto origPos = m_player1->getPosition();
        auto origVel = m_player1->m_yVelocity;
        auto origRot = m_player1->getRotation();
        auto origGravity = m_player1->m_isUpsideDown;
        auto origGround = m_player1->m_isOnGround;
        bool origDead = m_player1->m_isDead;

        m_player1->setPosition(startState.position);
        m_player1->m_yVelocity = startState.yVelocity;
        m_player1->setRotation(startState.rotation);
        m_player1->m_isUpsideDown = startState.isUpsideDown;
        m_player1->m_isOnGround = startState.isOnGround;
        m_player1->m_isDead = false;

        bool survived = true;
        const float fixedDt = 1.0f / 240.0f;

        for (int i = 0; i < 72; i++) {
            if (startState.step + i == clickStep) {
                this->handleButton(down, button, true);
            }
            m_player1->update(fixedDt);
            this->checkCollisions(m_player1, fixedDt, false);

            if (m_player1->m_isDead) {
                survived = false;
                break;
            }
        }

        m_player1->setPosition(origPos);
        m_player1->m_yVelocity = origVel;
        m_player1->setRotation(origRot);
        m_player1->m_isUpsideDown = origGravity;
        m_player1->m_isOnGround = origGround;
        m_player1->m_isDead = origDead;

        return survived;
    }

    void calculateWindow(bool down, int button) {
        if (m_fields->stateHistory.empty()) return;

        m_fields->isSimulating = true;
        int actualStep = m_fields->currentStep;
        PlayerSnapshot currentSnap = m_fields->stateHistory.back();

        int lateFrames = 0;
        for (int offset = 1; offset <= 20; offset++) {
            if (testSurvival(currentSnap, actualStep + offset, down, button)) {
                lateFrames++;
            } else {
                break;
            }
        }

        int earlyFrames = 0;
        for (int i = static_cast<int>(m_fields->stateHistory.size()) - 2; i >= 0; i--) {
            const auto& pastSnap = m_fields->stateHistory[i];
            if (testSurvival(pastSnap, pastSnap.step, down, button)) {
                earlyFrames++;
            } else {
                break;
            }
        }

        int totalWindow = earlyFrames + lateFrames + 1;
        m_fields->windowLabel->setString(
            fmt::format("Win: {}f (-{}/+{})", totalWindow, earlyFrames, lateFrames).c_str()
        );

        m_fields->isSimulating = false;
    }
};

class $modify(MobileFrameWindowInput, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        GJBaseGameLayer::handleButton(down, button, isPlayer1);

        if (!isPlayer1) return;

        if (auto playLayer = typeinfo_cast<MobileFrameWindowLayer*>(this)) {
            if (!playLayer->m_fields->isSimulating) {
                playLayer->calculateWindow(down, button);
            }
        }
    }
};
