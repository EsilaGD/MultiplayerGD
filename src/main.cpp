#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/loader/Event.hpp>
#include <cmath>

using namespace geode::prelude;

// =========================================================
// GLOBAL MULTIPLAYER STATE
// Replace with your hosted server URL (e.g., Render/Railway/VPS)
// =========================================================
static std::string g_serverUrl = "https://your-server-url.com";
static bool g_isMultiplayer = false;
static std::string g_roomId = "";
static std::string g_playerId = "";

// =========================================================
// VERSUS LOBBY LAYER
// =========================================================
class VersusLayer : public CCLayer {
protected:
    CCMenu* m_roomMenu = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;
    EventListener<web::WebTask> m_listListener;
    EventListener<web::WebTask> m_createListener;

    bool init() override {
        if (!CCLayer::init()) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        // Background
        auto bg = CCSprite::createWithSpriteFrameName("MultiplayerBG.png"_spr);
        if (!bg) bg = CCSprite::create("MultiplayerBG.png"_spr);
        if (bg) {
            bg->setPosition(winSize / 2);
            bg->setScaleX(winSize.width / bg->getContentSize().width);
            bg->setScaleY(winSize.height / bg->getContentSize().height);
            this->addChild(bg, -1);
        }

        // Top-left Back Button
        auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
        auto backBtn = CCMenuItemSpriteExtra::create(
            backSpr, this, menu_selector(VersusLayer::onBack)
        );
        auto topMenu = CCMenu::create();
        topMenu->setPosition({ 25.f, winSize.height - 25.f });
        topMenu->addChild(backBtn);
        this->addChild(topMenu, 10);

        // Create Room Button
        auto createSpr = CCSprite::createWithSpriteFrameName("Createbutton.png"_spr);
        if (!createSpr) createSpr = CCSprite::create("Createbutton.png"_spr);
        auto createBtn = CCMenuItemSpriteExtra::create(
            createSpr, this, menu_selector(VersusLayer::onCreateRoom)
        );
        auto bottomMenu = CCMenu::create();
        bottomMenu->setPosition({ winSize.width / 2, 42.f });
        bottomMenu->addChild(createBtn);
        this->addChild(bottomMenu, 10);

        // Status / Error Label
        m_statusLabel = CCLabelBMFont::create("LOADING ROOMS...", "goldFont.fnt");
        m_statusLabel->setPosition(winSize / 2);
        m_statusLabel->setScale(0.55f);
        this->addChild(m_statusLabel, 5);

        // Room List Container
        m_roomMenu = CCMenu::create();
        m_roomMenu->setPosition({ winSize.width / 2, winSize.height / 2 + 10.f });
        this->addChild(m_roomMenu, 5);

        // Generate unique player ID if needed
        if (g_playerId.empty()) {
            g_playerId = fmt::format("player_{}", rand() % 900000 + 100000);
        }

        this->setKeypadEnabled(true);
        this->fetchRooms();
        return true;
    }

    void fetchRooms() {
        m_listListener.bind([this](web::WebTask::Event* e) {
            if (auto res = e->getValue()) {
                if (!res->ok()) {
                    m_statusLabel->setString("NO ROOMS WERE CREATED OR YOU HAVE NO INTERNET");
                    m_statusLabel->setVisible(true);
                    return;
                }
                auto jsonRes = res->json();
                if (!jsonRes.isOk()) return;

                auto rooms = jsonRes.unwrap();
                m_roomMenu->removeAllChildren();

                if (!rooms.isArray() || rooms.asArray().unwrap().empty()) {
                    m_statusLabel->setString("NO ROOMS WERE CREATED OR YOU HAVE NO INTERNET");
                    m_statusLabel->setVisible(true);
                    return;
                }

                m_statusLabel->setVisible(false);
                float yOffset = 50.f;
                for (auto& room : rooms.asArray().unwrap()) {
                    std::string rId = room["id"].asString().unwrapOr("room");
                    int levelId = room["levelId"].asInt().unwrapOr(1);

                    auto playSpr = CCSprite::createWithSpriteFrameName("Playbutton.png"_spr);
                    if (!playSpr) playSpr = CCSprite::create("Playbutton.png"_spr);

                    auto joinBtn = CCMenuItemSpriteExtra::create(
                        playSpr, this, menu_selector(VersusLayer::onJoinRoom)
                    );
                    joinBtn->setID(rId);
                    joinBtn->setTag(levelId);
                    joinBtn->setPosition({ 0.f, yOffset });
                    m_roomMenu->addChild(joinBtn);
                    yOffset -= 55.f;
                }
            }
        });

        web::WebRequest req;
        m_listListener.setFilter(req.get(fmt::format("{}/rooms", g_serverUrl)));
    }

    void onCreateRoom(CCObject*) {
        m_statusLabel->setString("CREATING ROOM...");
        m_statusLabel->setVisible(true);

        matjson::Value body = matjson::makeObject({
            { "playerId", g_playerId },
            { "levelId", 1 } // Stereo Madness default; swap with selected level ID
        });

        m_createListener.bind([this](web::WebTask::Event* e) {
            if (auto res = e->getValue()) {
                if (!res->ok()) {
                    FLAlertLayer::create("Error", "Could not reach multiplayer server.", "OK")->show();
                    return;
                }
                auto jsonRes = res->json();
                if (jsonRes.isOk()) {
                    auto data = jsonRes.unwrap();
                    g_roomId = data["roomId"].asString().unwrapOr("room_1");
                    int levelId = data["levelId"].asInt().unwrapOr(1);
                    this->enterMultiplayerLevel(levelId);
                }
            }
        });

        web::WebRequest req;
        req.bodyJSON(body);
        m_createListener.setFilter(req.post(fmt::format("{}/create", g_serverUrl)));
    }

    void onJoinRoom(CCObject* sender) {
        auto btn = static_cast<CCNode*>(sender);
        g_roomId = btn->getID();
        int levelId = btn->getTag();
        this->enterMultiplayerLevel(levelId);
    }

    void enterMultiplayerLevel(int levelId) {
        g_isMultiplayer = true;
        auto level = GameLevelManager::sharedState()->getMainLevel(levelId, false);
        if (level) {
            auto scene = PlayLayer::scene(level, false, false);
            CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
        }
    }

    void onBack(CCObject*) {
        g_isMultiplayer = false;
        GameManager::sharedState()->fadeInMenuMusic();
        auto scene = MenuLayer::scene(false);
        CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
    }

    void keyBackClicked() override {
        this->onBack(nullptr);
    }

public:
    static VersusLayer* create() {
        auto ret = new VersusLayer();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    static CCScene* scene() {
        auto scene = CCScene::create();
        scene->addChild(VersusLayer::create());
        return scene;
    }
};

// =========================================================
// PLAYLAYER HOOK: PAUSE WHILE WAITING + 10-MINUTE TIMER
// =========================================================
class $modify(MyPlayLayer, PlayLayer) {
    struct Fields {
        bool isWaitingForPlayer = true;
        float matchTimeRemaining = 600.0f; // 10 minutes = 600 seconds
        CCLabelBMFont* waitLabel = nullptr;
        CCLabelBMFont* timerLabel = nullptr;
        SimplePlayer* opponentIcon = nullptr;
        EventListener<web::WebTask> syncListener;
        bool syncInFlight = false;
    };

    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;

        if (g_isMultiplayer) {
            m_fields->isWaitingForPlayer = true;
            m_fields->matchTimeRemaining = 600.0f;

            auto winSize = CCDirector::sharedDirector()->getWinSize();

            // 1. Waiting Overlay Label
            m_fields->waitLabel = CCLabelBMFont::create("WAITING FOR OTHER PLAYER...", "bigFont.fnt");
            m_fields->waitLabel->setPosition(winSize / 2);
            m_fields->waitLabel->setScale(0.6f);
            m_fields->waitLabel->setZOrder(999);
            this->addChild(m_fields->waitLabel);

            // 2. 10-Minute Match Countdown Label (Top Center)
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
                schedule_selector(MyPlayLayer::networkSyncTick), this, 0.05f, false
            );
        }
return true;
}
void pauseGame(bool p0) {
// Block manual pause/unpause while waiting for opponent
if (g_isMultiplayer && m_fields->isWaitingForPlayer) return;
PlayLayer::pauseGame(p0);
}
void onOpponentConnected() {
if (!m_fields->isWaitingForPlayer) return;
m_fields->isWaitingForPlayer = false;
if (m_fields->waitLabel) m_fields->waitLabel->setVisible(false);
if (m_fields->timerLabel) m_fields->timerLabel->setVisible(true);
if (m_fields->opponentIcon) m_fields->opponentIcon->setVisible(true);
// Unfreeze Level & Start 10-Minute Match
this->resumeSchedulerAndActions();
FMODAudioEngine::sharedEngine()->resumeAllMusic();
}
void networkSyncTick(float dt) {
if (!g_isMultiplayer || m_fields->syncInFlight) return;
m_fields->syncInFlight = true;
float px = m_player1 ? m_player1->getPositionX() : 0.f;
float py = m_player1 ? m_player1->getPositionY() : 0.f;
float rot = m_player1 ? m_player1->getRotation() : 0.f;
matjson::Value payload = matjson::makeObject({
{ "roomId", g_roomId },
{ "playerId", g_playerId },
{ "x", px },
{ "y", py },
{ "rotation", rot }
});
m_fields->syncListener.bind([this](web::WebTask::Event* e) {
if (auto res = e->getValue()) {
m_fields->syncInFlight = false;
if (!res->ok()) return;
auto jsonRes = res->json();
if (!jsonRes.isOk()) return;
auto data = jsonRes.unwrap();
bool opponentReady = data["opponentConnected"].asBool().unwrapOr(false);
if (opponentReady) {
this->onOpponentConnected();
if (m_fields->opponentIcon && data.contains("opponent")) {
float ox = static_cast(data["opponent"]["x"].asDouble().unwrapOr(0.0));
float oy = static_cast(data["opponent"]["y"].asDouble().unwrapOr(0.0));
float orot = static_cast(data["opponent"]["rotation"].asDouble().unwrapOr(0.0));
m_fields->opponentIcon->setPosition({ ox, oy });
m_fields->opponentIcon->setRotation(orot);
}
}
}
});
web::WebRequest req;
req.bodyJSON(payload);
m_fields->syncListener.setFilter(req.post(fmt::format("{}/sync", g_serverUrl)));
}
void postUpdate(float dt) {
PlayLayer::postUpdate(dt);
if (!g_isMultiplayer || m_fields->isWaitingForPlayer) return;
// Count down 10-minute match timer
m_fields->matchTimeRemaining -= dt;
if (m_fields->matchTimeRemaining <= 0.0f) {
m_fields->matchTimeRemaining = 0.0f;
if (m_fields->timerLabel) {
m_fields->timerLabel->setString("00:00");
}
this->onQuit();
return;
}
if (m_fields->timerLabel) {
int totalSecs = static_cast(std::ceil(m_fields->matchTimeRemaining));
int mins = totalSecs / 60;
int secs = totalSecs % 60;
m_fields->timerLabel->setString(fmt::format("{:02}:{:02}", mins, secs).c_str());
}
}
void onQuit() {
if (g_isMultiplayer) {
CCDirector::sharedDirector()->getScheduler()->unscheduleSelector(
schedule_selector(MyPlayLayer::networkSyncTick), this
);
g_isMultiplayer = false;
}
PlayLayer::onQuit();
}
};
// =========================================================
// MAIN MENU HOOK: ADD MULTIPLAYER BUTTON
// =========================================================
class $modify(MyMenuLayer, MenuLayer) {
bool init() {
if (!MenuLayer::init()) return false;
auto menu = this->getChildByID("bottom-menu");
if (menu) {
auto mpSpr = CCSprite::createWithSpriteFrameName("MainMenuButton.png"_spr);
if (!mpSpr) mpSpr = CCSprite::create("MainMenuButton.png"_spr);
auto mpBtn = CCMenuItemSpriteExtra::create(
mpSpr, this, menu_selector(MyMenuLayer::onMultiplayer)
);
mpBtn->setID("multiplayer-button");
menu->addChild(mpBtn);
menu->updateLayout();
}
return true;
}
void onMultiplayer(CCObject*) {
auto musicPath = (Mod::get()->getResourcesDir() / "MultiplayerMusic.mp3").string();
FMODAudioEngine::sharedEngine()->playMusic(musicPath, true, 0.5f, 0);
auto scene = VersusLayer::scene();
CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
}
};
