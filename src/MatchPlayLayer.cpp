#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>
#include <cmath>
#include "MultiplayerState.hpp"

using namespace geode::prelude;

class $modify(MatchPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* waitLabel = nullptr;
        CCLabelBMFont* timerLabel = nullptr;
        SimplePlayer* opponentIcon = nullptr;
        async::TaskHolder<web::WebResponse> syncHolder;
        bool syncInFlight = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto& mp = MultiplayerState::get();
        if (!mp.isMultiplayer) return true;

        mp.resetMatch();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        // 1. "WAITING FOR OTHER PLAYER..." Overlay
        m_fields->waitLabel = CCLabelBMFont::create("WAITING FOR OTHER PLAYER...", "bigFont.fnt");
        m_fields->waitLabel->setPosition(winSize / 2);
        m_fields->waitLabel->setScale(0.6f);
        m_fields->waitLabel->setZOrder(999);
        this->addChild(m_fields->waitLabel);

        // 2. 10-Minute Match Countdown Timer (Hidden until match starts)
        m_fields->timerLabel = CCLabelBMFont::create("10:00", "goldFont.fnt");
        m_fields->timerLabel->setPosition({ winSize.width / 2, winSize.height - 20.f });
        m_fields->timerLabel->setScale(0.65f);
        m_fields->timerLabel->setVisible(false);
        m_fields->timerLabel->setZOrder(999);
        this->addChild(m_fields->timerLabel);

        // 3. Opponent Ghost Player Icon
        m_fields->opponentIcon = SimplePlayer::create(1);
        m_fields->opponentIcon->setOpacity(160);
        m_fields->opponentIcon->setVisible(false);
        if (m_objectLayer) {
            m_objectLayer->addChild(m_fields->opponentIcon, 10);
        }

        // 4. Freeze Level & Music Silently (No PauseLayer Popup)
        this->pauseSchedulerAndActions();
        FMODAudioEngine::sharedEngine()->pauseAllMusic(true);

        // 5. Run Network Sync on Global CCDirector Scheduler
        CCDirector::sharedDirector()->getScheduler()->scheduleSelector(
            schedule_selector(MatchPlayLayer::networkSyncTick), this, 0.05f, false
        );

        return true;
    }

    void pauseGame(bool p0) {
        auto& mp = MultiplayerState::get();
        if (mp.isMultiplayer && mp.isWaitingForPlayer) return;
        PlayLayer::pauseGame(p0);
    }

    void startMatchNow() {
        auto& mp = MultiplayerState::get();
        if (!mp.isWaitingForPlayer) return;

        mp.isWaitingForPlayer = false;
        mp.matchTimeRemaining = 600.0f; // 10 minutes

        if (m_fields->waitLabel) m_fields->waitLabel->setVisible(false);
        if (m_fields->timerLabel) m_fields->timerLabel->setVisible(true);
        if (m_fields->opponentIcon) m_fields->opponentIcon->setVisible(true);

        // Unfreeze Level & Music
        this->resumeSchedulerAndActions();
        FMODAudioEngine::sharedEngine()->resumeAllMusic();
    }

    void networkSyncTick(float dt) {
        auto& mp = MultiplayerState::get();
        if (!mp.isMultiplayer || m_fields->syncInFlight) return;

        m_fields->syncInFlight = true;

        float px = m_player1 ? m_player1->getPositionX() : 0.f;
        float py = m_player1 ? m_player1->getPositionY() : 0.f;
        float rot = m_player1 ? m_player1->getRotation() : 0.f;

        matjson::Value payload = matjson::makeObject({
            { "roomId", mp.roomId },
            { "playerId", mp.playerId },
            { "x", px },
            { "y", py },
            { "rotation", rot }
        });

        web::WebRequest req;
        req.bodyJSON(payload);
        m_fields->syncHolder.spawn(
            req.post(fmt::format("{}/sync", mp.serverUrl)),
            [this](web::WebResponse res) {
                m_fields->syncInFlight = false;
                if (!res.ok()) return;

                auto jsonRes = res.json();
                if (!jsonRes.isOk()) return;

                auto data = jsonRes.unwrap();
                bool opponentReady = data["opponentConnected"].asBool().unwrapOr(false);

                if (opponentReady) {
                    this->startMatchNow();

                    if (m_fields->opponentIcon && data.contains("opponent")) {
                        float ox = float(data["opponent"]["x"].asDouble().unwrapOr(0.0));
                        float oy = float(data["opponent"]["y"].asDouble().unwrapOr(0.0));
                        float orot = float(data["opponent"]["rotation"].asDouble().unwrapOr(0.0));
                        m_fields->opponentIcon->setPosition({ ox, oy });
                        m_fields->opponentIcon->setRotation(orot);
                    }
                }
            }
        );
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto& mp = MultiplayerState::get();
        if (!mp.isMultiplayer || mp.isWaitingForPlayer) return;

        // Count down 10-minute timer
        mp.matchTimeRemaining -= dt;
        if (mp.matchTimeRemaining <= 0.0f) {
            mp.matchTimeRemaining = 0.0f;
            if (m_fields->timerLabel) {
                m_fields->timerLabel->setString("00:00");
            }
            this->onQuit();
            return;
        }

        if (m_fields->timerLabel) {
            int totalSecs = int(std::ceil(mp.matchTimeRemaining));
            int mins = totalSecs / 60;
            int secs = totalSecs % 60;
            m_fields->timerLabel->setString(fmt::format("{:02}:{:02}", mins, secs).c_str());
        }
    }

    void onQuit() {
        auto& mp = MultiplayerState::get();
        if (mp.isMultiplayer) {
            CCDirector::sharedDirector()->getScheduler()->unscheduleSelector(
                schedule_selector(MatchPlayLayer::networkSyncTick), this
            );
            mp.leaveRoom();
        }
        PlayLayer::onQuit();
    }
};
