#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <unordered_map>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>

using namespace geode::prelude;

struct MainLevelInfo { int id; std::string name; };

struct RemotePlayerState {
    std::string id, name;
    float x = 0.f, y = 0.f, rot = 0.f;
    bool flipped = false, finished = false;
    float finishTime = 0.f;
    int gamemode = 0;
    int cubeId = 1, shipId = 1, ballId = 1, ufoId = 1, waveId = 1, robotId = 1, spiderId = 1, swingId = 1;
    int color1 = 0, color2 = 3;
};

struct RemotePlayerVisual {
    SimplePlayer* icon = nullptr;
    CCLabelBMFont* nameTag = nullptr;
    CCMotionStreak* regularTrail = nullptr;
    HardStreak* waveTrail = nullptr;
    int lastMode = -1;
    bool wasWave = false;
};

struct LeaderboardEntry {
    std::string name;
    int cubeId = 1, color1 = 0, color2 = 3;
    bool finished = false;
    float finishTime = 999999.f;
};

using LevelList = std::vector<MainLevelInfo>;
using PlayerStateList = std::vector<RemotePlayerState>;
using VisualMap = std::unordered_map<std::string, RemotePlayerVisual>;
using LeaderboardList = std::vector<LeaderboardEntry>;
using WebTaskHolder = async::TaskHolder<web::WebResponse>;

static bool g_isMultiplayerMatch = false;
static std::string g_activeRoomId = "";
static std::string g_serverUrl = "http://localhost:3000";

static std::string resolveModResource(const std::string& f) {
    auto p = Mod::get()->getResourcesDir() / f;
    return p.exists() ? fmt::format("{}", p) : f;
}

static std::string formatMatchTime(float seconds) {
    if (seconds < 0.f) seconds = 0.f;
    int tc = (int)std::round(seconds * 100.f);
    return fmt::format("{:02}:{:02}:{:02}", tc / 6000, (tc / 100) % 60, tc % 100);
}

static CCLayer* createCleanStripedBG(CCSize s) {
    auto bg = CCLayer::create();
    ccColor3B c[7] = {{0,255,255},{0,200,255},{0,140,255},{0,60,255},{60,0,255},{120,0,255},{170,0,255}};
    float h = s.height / 7.f;
    for (int i = 0; i < 7; i++) {
        auto st = CCLayerColor::create({c[i].r, c[i].g, c[i].b, 255}, s.width, h + 1.f);
        st->setPosition({0.f, s.height - (i + 1) * h});
        bg->addChild(st);
    }
    return bg;
}

static int getLocalGamemode(PlayerObject* p) {
    if (p->m_isShip) return 1;
    if (p->m_isBall) return 2;
    if (p->m_isBird) return 3;
    if (p->m_isDart) return 4;
    if (p->m_isRobot) return 5;
    if (p->m_isSpider) return 6;
    if (p->m_isSwing) return 7;
    return 0;
}

static IconType modeToIconType(int mode) {
    switch (mode) {
        case 1: return IconType::Ship; case 2: return IconType::Ball; case 3: return IconType::Ufo;
        case 4: return IconType::Wave; case 5: return IconType::Robot; case 6: return IconType::Spider;
        case 7: return IconType::Swing; default: return IconType::Cube;
    }
}

static int frameForRemoteMode(const RemotePlayerState& st) {
    switch (st.gamemode) {
        case 1: return st.shipId; case 2: return st.ballId; case 3: return st.ufoId;
        case 4: return st.waveId; case 5: return st.robotId; case 6: return st.spiderId;
        case 7: return st.swingId; default: return st.cubeId;
    }
}

class GGPodiumLayer : public CCLayerColor {
public:
    PlayLayer* m_playLayer = nullptr;
    void onReplay(CCObject*) { if (m_playLayer) m_playLayer->resetLevel(); this->removeFromParentAndCleanup(true); }
    void onExitMatch(CCObject*) {
        g_isMultiplayerMatch = false;
        CCDirector::sharedDirector()->popSceneWithTransition(0.5f, PopTransition::kPopTransitionFade);
    }

    bool initWithEntries(const LeaderboardList& entries, PlayLayer* pl, bool lostByTimeout) {
        if (!CCLayerColor::initWithColor({0, 0, 0, 200})) return false;
        m_playLayer = pl;
        this->setTouchEnabled(true);
        auto s = CCDirector::sharedDirector()->getWinSize();
        CCSize boxSize = {440.f, 260.f};
        CCPoint center = s / 2.f;

        auto outerGreen = CCLayerColor::create({120, 220, 40, 255}, boxSize.width + 12.f, boxSize.height + 12.f);
        outerGreen->setPosition({center.x - (boxSize.width + 12.f) / 2.f, center.y - (boxSize.height + 12.f) / 2.f});
        this->addChild(outerGreen, 1);

        auto innerBlack = CCLayerColor::create({10, 10, 12, 255}, boxSize.width, boxSize.height);
        innerBlack->setPosition({center.x - boxSize.width / 2.f, center.y - boxSize.height / 2.f});
        this->addChild(innerBlack, 2);

        float cSz = 16.f;
        CCPoint corners[4] = {
            {center.x - boxSize.width / 2.f - 6.f, center.y + boxSize.height / 2.f - cSz + 6.f},
            {center.x + boxSize.width / 2.f - cSz + 6.f, center.y + boxSize.height / 2.f - cSz + 6.f},
            {center.x - boxSize.width / 2.f - 6.f, center.y - boxSize.height / 2.f - 6.f},
            {center.x + boxSize.width / 2.f - cSz + 6.f, center.y - boxSize.height / 2.f - 6.f}
        };
        for (int i = 0; i < 4; i++) {
            auto cBox = CCLayerColor::create({0, 230, 230, 255}, cSz, cSz);
            cBox->setPosition(corners[i]);
            this->addChild(cBox, 3);
        }

        auto ggLabel = CCLabelBMFont::create(lostByTimeout ? "TIME OUT!" : "GG", "bigFont.fnt");
        ggLabel->setScale(lostByTimeout ? 0.9f : 1.35f);
        ggLabel->setColor(lostByTimeout ? ccColor3B{255, 70, 70} : ccColor3B{140, 255, 60});
        ggLabel->setPosition({center.x, center.y + boxSize.height / 2.f - 32.f});
        this->addChild(ggLabel, 4);

        auto gm = GameManager::sharedState();
        ccColor3B trophyColors[3] = {{255, 210, 40}, {210, 220, 230}, {215, 130, 60}};
        int maxRows = std::min(3, (int)entries.size());
        for (int i = 0; i < maxRows; i++) {
            float rowY = center.y + 42.f - i * 54.f;
            const auto& entry = entries[i];
            auto trophy = CCSprite::createWithSpriteFrameName("rankIcon_top10_001.png");
            if (!trophy) trophy = CCSprite::createWithSpriteFrameName("GJ_starsIcon_001.png");
            if (trophy) { trophy->setColor(trophyColors[i]); trophy->setScale(0.95f); trophy->setPosition({center.x - 165.f, rowY}); this->addChild(trophy, 4); }

            auto icon = SimplePlayer::create(entry.cubeId);
            icon->setColor(gm->colorForIdx(entry.color1));
            icon->setSecondColor(gm->colorForIdx(entry.color2));
            icon->setScale(0.85f);
            icon->setPosition({center.x - 118.f, rowY});
            this->addChild(icon, 4);

            auto nameLbl = CCLabelBMFont::create(entry.name.c_str(), "bigFont.fnt");
            nameLbl->setScale(0.52f);
            nameLbl->setAnchorPoint({0.f, 0.5f});
            nameLbl->setPosition({center.x - 88.f, rowY});
            this->addChild(nameLbl, 4);

            std::string timeStr = entry.finished ? formatMatchTime(entry.finishTime) : "DNF";
            auto timeLbl = CCLabelBMFont::create(timeStr.c_str(), "bigFont.fnt");
            timeLbl->setScale(0.52f);
            timeLbl->setAnchorPoint({1.f, 0.5f});
            timeLbl->setColor(entry.finished ? ccColor3B{255, 255, 255} : ccColor3B{255, 90, 90});
            timeLbl->setPosition({center.x + 185.f, rowY});
            this->addChild(timeLbl, 4);
        }

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 5);

        if (auto replaySpr = CCSprite::createWithSpriteFrameName("GJ_replayBtn_001.png")) {
            replaySpr->setScale(0.8f);
            auto replayBtn = CCMenuItemSpriteExtra::create(replaySpr, this, menu_selector(GGPodiumLayer::onReplay));
            replayBtn->setPosition({center.x - 95.f, center.y - boxSize.height / 2.f - 4.f});
            menu->addChild(replayBtn);
        }
        if (auto exitSpr = CCSprite::createWithSpriteFrameName("GJ_menuBtn_001.png")) {
            exitSpr->setScale(0.8f);
            auto exitBtn = CCMenuItemSpriteExtra::create(exitSpr, this, menu_selector(GGPodiumLayer::onExitMatch));
            exitBtn->setPosition({center.x + 95.f, center.y - boxSize.height / 2.f - 4.f});
            menu->addChild(exitBtn);
        }
        return true;
    }

    static GGPodiumLayer* create(const LeaderboardList& entries, PlayLayer* pl, bool lostByTimeout) {
        auto r = new GGPodiumLayer();
        if (r && r->initWithEntries(entries, pl, lostByTimeout)) { r->autorelease(); return r; }
        CC_SAFE_DELETE(r);
        return nullptr;
    }
};

class $modify(MpPlayLayer, PlayLayer) {
    struct Fields {
        VisualMap visuals;
        PlayerStateList latestPlayers;
        CCLabelBMFont* hudLabel = nullptr;
        CCLabelBMFont* timerLabel = nullptr;
        std::string joinedPlayerName = "";
        bool matchStarted = false;
        bool countdownActive = false;
        bool localFinished = false;
        bool matchEnded = false;
        bool allowInternalPause = false;
        float countdownTime = 0.f;
        float elapsedMatchTime = 0.f;
        float remainingMatchTime = 600.f;
        float syncTimer = 0.f;
        WebTaskHolder syncListener;
    };

    void setPauseButtonEnabled(bool enabled) {
        if (!m_uiLayer) return;
        if (m_uiLayer->m_pauseBtn) {
            m_uiLayer->m_pauseBtn->setVisible(enabled);
            m_uiLayer->m_pauseBtn->setEnabled(enabled);
        }
        if (auto pm = m_uiLayer->getChildByID("pause-button-menu")) {
            pm->setVisible(enabled);
        }
    }

    void ensureHudLabels() {
        auto s = CCDirector::sharedDirector()->getWinSize();
        if (!m_fields->hudLabel) {
            m_fields->hudLabel = CCLabelBMFont::create("WAITING FOR OTHER PLAYER...", "bigFont.fnt");
            m_fields->hudLabel->setScale(0.55f);
            m_fields->hudLabel->setPosition({s.width / 2.f, s.height / 2.f + 45.f});
            this->addChild(m_fields->hudLabel, 999);
        }
m_fields->hudLabel->setZOrder(999);
if (!m_fields->timerLabel) {
m_fields->timerLabel = CCLabelBMFont::create("10:00", "bigFont.fnt");
m_fields->timerLabel->setScale(0.6f);
m_fields->timerLabel->setPosition({s.width / 2.f, s.height - 18.f});
this->addChild(m_fields->timerLabel, 999);
}
m_fields->timerLabel->setVisible(true);
m_fields->timerLabel->setZOrder(999);
}
bool init(GJGameLevel* lvl, bool dontCreateObjects) {
if (!PlayLayer::init(lvl, dontCreateObjects)) return false;
if (!g_isMultiplayerMatch) return true;
this->ensureHudLabels();
m_fields->hudLabel->setString("WAITING FOR OTHER PLAYER...");
m_fields->hudLabel->setVisible(true);
this->schedule(schedule_selector(MpPlayLayer::waitLoop), 0.05f);
this->syncWithServer();
return true;
}
void pauseGame(bool p0) {
if (g_isMultiplayerMatch) {
if (!m_fields->matchStarted && m_fields->allowInternalPause) {
PlayLayer::pauseGame(p0);
if (auto scene = CCDirector::sharedDirector()->getRunningScene()) {
for (auto* child : CCArrayExt<CCNode*>(scene->getChildren())) {
if (typeinfo_cast<PauseLayer*>(child)) {
child->setVisible(false);
}
}
}
this->ensureHudLabels();
}
return;
}
PlayLayer::pauseGame(p0);
}
void resume() { if (g_isMultiplayerMatch && !m_fields->matchStarted) return; PlayLayer::resume(); }
void resumeAndRestart(bool fromStart) { if (g_isMultiplayerMatch && !m_fields->matchStarted) return; PlayLayer::resumeAndRestart(fromStart); }
void startGame() {
PlayLayer::startGame();
if (g_isMultiplayerMatch && !m_fields->matchStarted) {
m_fields->allowInternalPause = true; this->pauseGame(false); m_fields->allowInternalPause = false;
FMODAudioEngine::sharedEngine()->pauseAllMusic(true);
this->setPauseButtonEnabled(false);
this->ensureHudLabels();
}
}
void onEnterTransitionDidFinish() {
PlayLayer::onEnterTransitionDidFinish();
if (g_isMultiplayerMatch && !m_fields->matchStarted) {
m_fields->allowInternalPause = true; this->pauseGame(false); m_fields->allowInternalPause = false;
FMODAudioEngine::sharedEngine()->pauseAllMusic(true);
this->setPauseButtonEnabled(false);
this->ensureHudLabels();
}
}
void waitLoop(float dt) {
if (!g_isMultiplayerMatch || m_fields->matchStarted || m_fields->matchEnded) return;
FMODAudioEngine::sharedEngine()->pauseAllMusic(true);
this->setPauseButtonEnabled(false);
this->ensureHudLabels();
if (!m_fields->countdownActive) {
m_fields->hudLabel->setString("WAITING FOR OTHER PLAYER...");
m_fields->hudLabel->setColor({255, 255, 255});
m_fields->hudLabel->setScale(0.55f);
m_fields->hudLabel->setVisible(true);
} else {
m_fields->countdownTime += dt;
float t = m_fields->countdownTime;
m_fields->hudLabel->setVisible(true);
if (t < 1.2f) {
m_fields->hudLabel->setString(fmt::format("{} JOINED!", m_fields->joinedPlayerName).c_str());
m_fields->hudLabel->setColor({100, 255, 100});
m_fields->hudLabel->setScale(0.65f);
} else if (t < 2.2f) {
m_fields->hudLabel->setString("3...");
m_fields->hudLabel->setColor({255, 255, 255});
m_fields->hudLabel->setScale(1.0f);
} else if (t < 3.2f) {
m_fields->hudLabel->setString("2...");
} else if (t < 4.2f) {
m_fields->hudLabel->setString("1...");
} else {
m_fields->hudLabel->setString("GO!");
m_fields->hudLabel->setColor({100, 255, 100});
m_fields->matchStarted = true;
if (auto scene = CCDirector::sharedDirector()->getRunningScene()) {
CCArray* toRemove = CCArray::create();
for (auto* child : CCArrayExt<CCNode*>(scene->getChildren())) {
if (typeinfo_cast<PauseLayer*>(child)) toRemove->addObject(child);
}
for (auto* node : CCArrayExt<CCNode*>(toRemove)) node->removeFromParentAndCleanup(true);
}
PlayLayer::resume();
FMODAudioEngine::sharedEngine()->resumeAllMusic();
this->setPauseButtonEnabled(false);
}
}
this->syncWithServer();
this->renderRemotePlayers();
}
void openPodium(bool lostByTimeout) {
if (m_fields->matchEnded) return;
m_fields->matchEnded = true;
FMODAudioEngine::sharedEngine()->pauseAllMusic(true);
this->setPauseButtonEnabled(true);
auto gm = GameManager::sharedState();
std::string myName = gm->m_playerName.empty() ? "Player" : std::string(gm->m_playerName);
LeaderboardList board;
board.push_back({myName, gm->getPlayerFrame(), gm->getPlayerColor(), gm->getPlayerColor2(), m_fields->localFinished, m_fields->elapsedMatchTime});
for (const auto& p : m_fields->latestPlayers) {
board.push_back({p.name, p.cubeId, p.color1, p.color2, p.finished, p.finishTime});
}
std::sort(board.begin(), board.end(), [](const LeaderboardEntry& a, const LeaderboardEntry& b) {
if (a.finished != b.finished) return a.finished > b.finished;
return a.finishTime < b.finishTime;
});
if (auto podium = GGPodiumLayer::create(board, this, lostByTimeout)) this->addChild(podium, 1000);
}
void levelComplete() {
if (!g_isMultiplayerMatch) { PlayLayer::levelComplete(); return; }
if (m_fields->localFinished) return;
m_fields->localFinished = true;
FMODAudioEngine::sharedEngine()->pauseAllMusic(true);
this->ensureHudLabels();
m_fields->hudLabel->setString("WAITING FOR OTHER PLAYER TO FINISH...");
m_fields->hudLabel->setScale(0.5f);
m_fields->hudLabel->setVisible(true);
this->syncWithServer();
}
void syncWithServer() {
if (!m_player1 || g_activeRoomId.empty()) return;
auto gm = GameManager::sharedState();
std::string myName = gm->m_playerName.empty() ? "Player" : std::string(gm->m_playerName);
matjson::Value body = matjson::Value::object();
body["roomId"] = g_activeRoomId; body["name"] = myName;
body["x"] = m_player1->getPositionX(); body["y"] = m_player1->getPositionY();
body["rot"] = m_player1->getRotation(); body["flipped"] = m_player1->m_isUpsideDown;
body["finished"] = m_fields->localFinished; body["finishTime"] = m_fields->elapsedMatchTime;
body["gamemode"] = getLocalGamemode(m_player1);
body["cubeId"] = gm->getPlayerFrame(); body["shipId"] = gm->getPlayerShip();
body["ballId"] = gm->getPlayerBall(); body["ufoId"] = gm->getPlayerBird();
body["waveId"] = gm->getPlayerDart(); body["robotId"] = gm->getPlayerRobot();
body["spiderId"] = gm->getPlayerSpider(); body["swingId"] = gm->getPlayerSwing();
body["color1"] = gm->getPlayerColor(); body["color2"] = gm->getPlayerColor2();
auto req = web::WebRequest();
req.bodyJSON(body);
m_fields->syncListener.spawn(req.post(fmt::format("{}/sync", g_serverUrl)), [this, myName](web::WebResponse res) {
if (!res.ok()) return;
auto jsonRes = res.json();
if (!jsonRes.isOk()) return;
auto json = jsonRes.unwrap();
if (!json.contains("players") || !json["players"].isArray()) return;
m_fields->latestPlayers.clear();
bool allOthersFinished = true;
for (auto& p : json["players"].asArray().unwrap()) {
std::string pName = p["name"].asString().unwrapOr("");
if (pName.empty() || pName == myName) continue;
RemotePlayerState st;
st.id = p["id"].asString().unwrapOr(pName); st.name = pName;
st.x = (float)p["x"].asDouble().unwrapOr(0.0); st.y = (float)p["y"].asDouble().unwrapOr(0.0);
st.rot = (float)p["rot"].asDouble().unwrapOr(0.0); st.flipped = p["flipped"].asBool().unwrapOr(false);
st.finished = p["finished"].asBool().unwrapOr(false); st.finishTime = (float)p["finishTime"].asDouble().unwrapOr(0.0);
st.gamemode = (int)p["gamemode"].asInt().unwrapOr(0);
st.cubeId = (int)p["cubeId"].asInt().unwrapOr(1); st.shipId = (int)p["shipId"].asInt().unwrapOr(1);
st.ballId = (int)p["ballId"].asInt().unwrapOr(1); st.ufoId = (int)p["ufoId"].asInt().unwrapOr(1);
st.waveId = (int)p["waveId"].asInt().unwrapOr(1); st.robotId = (int)p["robotId"].asInt().unwrapOr(1);
st.spiderId = (int)p["spiderId"].asInt().unwrapOr(1); st.swingId = (int)p["swingId"].asInt().unwrapOr(1);
st.color1 = (int)p["color1"].asInt().unwrapOr(0); st.color2 = (int)p["color2"].asInt().unwrapOr(3);
if (!st.finished) allOthersFinished = false;
m_fields->latestPlayers.push_back(st);
}
if (!m_fields->latestPlayers.empty() && !m_fields->matchStarted && !m_fields->countdownActive) {
m_fields->joinedPlayerName = m_fields->latestPlayers[0].name;
m_fields->countdownActive = true;
m_fields->countdownTime = 0.f;
}
if (m_fields->localFinished && !m_fields->latestPlayers.empty() && allOthersFinished) this->openPodium(false);
});
}
void renderRemotePlayers() {
if (!m_objectLayer) return;
auto gm = GameManager::sharedState();
for (const auto& st : m_fields->latestPlayers) {
auto& vis = m_fields->visuals[st.id];
auto c1 = gm->colorForIdx(st.color1);
auto c2 = gm->colorForIdx(st.color2);
if (!vis.icon) {
vis.icon = SimplePlayer::create(st.cubeId);
vis.icon->setOpacity(195);
m_objectLayer->addChild(vis.icon, 50);
vis.nameTag = CCLabelBMFont::create(st.name.c_str(), "chatFont.fnt");
vis.nameTag->setScale(0.65f);
m_objectLayer->addChild(vis.nameTag, 51);
vis.regularTrail = CCMotionStreak::create(0.32f, 3.f, 10.f, c1, "streak_01_001.png");
vis.regularTrail->setBlendFunc({GL_SRC_ALPHA, GL_ONE});
m_objectLayer->addChild(vis.regularTrail, 49);
vis.waveTrail = HardStreak::create();
vis.waveTrail->setColor(c1);
vis.waveTrail->m_pulseSize = 2.0f;
m_objectLayer->addChild(vis.waveTrail, 49);
}
if (st.gamemode != vis.lastMode) {
vis.lastMode = st.gamemode;
vis.icon->updatePlayerFrame(frameForRemoteMode(st), modeToIconType(st.gamemode));
vis.icon->setColor(c1); vis.icon->setSecondColor(c2); vis.icon->setGlowOutline(c2);
}
CCPoint pos = {st.x, st.y};
vis.icon->setPosition(pos); vis.icon->setRotation(st.rot); vis.icon->setFlipY(st.flipped);
vis.nameTag->setPosition({st.x, st.y + 24.f});
bool isWave = (st.gamemode == 4);
if (isWave) {
if (!vis.wasWave) vis.waveTrail->resumeStroke();
vis.waveTrail->addPoint(pos);
if (vis.regularTrail) vis.regularTrail->setVisible(false);
} else {
if (vis.wasWave) vis.waveTrail->stopStroke();
if (vis.regularTrail) { vis.regularTrail->setVisible(true); vis.regularTrail->setPosition(pos); }
}
vis.wasWave = isWave;
}
}
void postUpdate(float dt) {
if (!g_isMultiplayerMatch) { PlayLayer::postUpdate(dt); return; }
if (!m_fields->matchStarted || m_fields->matchEnded) return;
this->setPauseButtonEnabled(false);
this->ensureHudLabels();
if (!m_fields->localFinished) {
m_fields->elapsedMatchTime += dt;
m_fields->remainingMatchTime -= dt;
if (m_fields->timerLabel) {
int rem = std::max(0, (int)std::ceil(m_fields->remainingMatchTime));
m_fields->timerLabel->setString(fmt::format("{:02}:{:02}", rem / 60, rem % 60).c_str());
if (rem <= 30) m_fields->timerLabel->setColor({255, 70, 70});
}
if (m_fields->remainingMatchTime <= 0.f) { this->openPodium(true); return; }
PlayLayer::postUpdate(dt);
}
if (!m_fields->localFinished && m_fields->hudLabel && m_fields->hudLabel->isVisible()) {
m_fields->countdownTime += dt;
if (m_fields->countdownTime >= 5.0f) { m_fields->hudLabel->setVisible(false); m_fields->countdownActive = false; }
}
m_fields->syncTimer += dt;
if (m_fields->syncTimer >= 0.05f) { m_fields->syncTimer = 0.f; this->syncWithServer(); }
this->renderRemotePlayers();
}
void resetLevel() {
PlayLayer::resetLevel();
m_fields->localFinished = false; m_fields->matchEnded = false;
m_fields->elapsedMatchTime = 0.f; m_fields->remainingMatchTime = 600.f;
this->ensureHudLabels();
m_fields->timerLabel->setString("10:00");
m_fields->timerLabel->setColor({255, 255, 255});
if (m_fields->matchStarted) m_fields->hudLabel->setVisible(false);
for (auto& [id, vis] : m_fields->visuals) {
if (vis.regularTrail) vis.regularTrail->reset();
if (vis.waveTrail) vis.waveTrail->stopStroke();
vis.wasWave = false;
}
}
};
class VersusLayer;
class LayerRouter : public CCObject {
public:
VersusLayer* target = nullptr;
void handle(CCObject* sender);
static LayerRouter* create(VersusLayer* t) { auto r = new LayerRouter(); r->target = t; r->autorelease(); return r; }
};
class VersusLayer : public CCLayer {
public:
CCNode* m_lobbyContainer = nullptr;
CCNode* m_roomsContainer = nullptr;
CCNode* m_emptyContainer = nullptr;
CCNode* m_createRoomContainer = nullptr;
CCNode* m_levelPickerContainer = nullptr;
CCNode* m_roomLobbyContainer = nullptr;
CCMenuItemSpriteExtra* m_backBtn = nullptr;
TextInput* m_roomNameInput = nullptr;
TextInput* m_maxPlayersInput = nullptr;
CCLabelBMFont* m_chooseLevelLabel = nullptr;
CCLabelBMFont* m_privacyLabel = nullptr;
CCLabelBMFont* m_createErrorLabel = nullptr;
LayerRouter* m_router = nullptr;
int m_levelPage = 0;
int m_selectedLevelID = 1;
int m_maxPlayers = 100;
bool m_isPublic = true;
bool m_hasChosenLevel = false;
bool m_hasCreatedRoom = false;
std::string m_selectedLevelName = "Stereo Madness";
std::string m_createdRoomTitle = "";
LevelList m_mainLevels = {
{1,"Stereo Madness"},{2,"Back On Track"},{3,"Polargeist"},{4,"Dry Out"},{5,"Base After Base"},
{6,"Can't Let Go"},{7,"Jumper"},{8,"Time Machine"},{9,"Cycles"},{10,"xStep"},{11,"Clutterfunk"},
{12,"Theory of Everything"},{13,"Electroman Adventures"},{14,"Clubstep"},{15,"Electrodynamix"},
{16,"Hexagon Force"},{17,"Blast Processing"},{18,"Theory of Everything 2"},{19,"Geometrical Dominator"},
{20,"Deadlocked"},{21,"Fingerdash"},{22,"Dash"}
};
~VersusLayer() override { CC_SAFE_RELEASE(m_router); }
CCMenuItemSpriteExtra* makeBtn(CCNode* spr, int actionTag, CCPoint pos) {
auto btn = CCMenuItemSpriteExtra::create(spr, m_router, menu_selector(LayerRouter::handle));
btn->setTag(actionTag); btn->setPosition(pos); return btn;
}
CCMenuItemSpriteExtra* makeBoxBtn(CCSize sz, const char* txt, int actionTag, CCPoint pos, CCLabelBMFont** outLbl = nullptr) {
auto bg = CCScale9Sprite::create("square02b_001.png");
bg->setContentSize(sz); bg->setColor({0, 0, 0}); bg->setOpacity(120);
auto lbl = CCLabelBMFont::create(txt, "goldFont.fnt");
lbl->setScale(0.55f); lbl->setPosition(sz / 2.f); bg->addChild(lbl);
if (outLbl) *outLbl = lbl;
return makeBtn(bg, actionTag, pos);
}
void hideAllViews() {
for (auto* n : {m_lobbyContainer, m_roomsContainer, m_emptyContainer, m_createRoomContainer, m_levelPickerContainer, m_roomLobbyContainer})
if (n) n->setVisible(false);
}
void buildCreateRoomView(CCSize s) {
m_createRoomContainer = CCNode::create();
m_createRoomContainer->setVisible(false);
m_createRoomContainer->addChild(createCleanStripedBG(s), -1);
auto panel = CCScale9Sprite::create("GJ_square01.png");
panel->setContentSize({420.f, 260.f}); panel->setPosition(s / 2.f);
m_createRoomContainer->addChild(panel);
m_roomNameInput = TextInput::create(320.f, "ENTER YOUR ROOM NAME");
m_roomNameInput->setPosition({s.width / 2.f, s.height / 2.f + 80.f});
m_createRoomContainer->addChild(m_roomNameInput);
auto maxTitle = CCLabelBMFont::create("MAX PLAYERS:", "goldFont.fnt");
maxTitle->setScale(0.45f);
maxTitle->setPosition({s.width / 2.f - 115.f, s.height / 2.f - 30.f});
m_createRoomContainer->addChild(maxTitle);
m_maxPlayersInput = TextInput::create(110.f, "100");
m_maxPlayersInput->setString("100");
m_maxPlayersInput->setCommonFilter(CommonFilter::Uint);
m_maxPlayersInput->setMaxCharCount(3);
m_maxPlayersInput->setPosition({s.width / 2.f - 115.f, s.height / 2.f - 58.f});
m_createRoomContainer->addChild(m_maxPlayersInput);
auto menu = CCMenu::create(); menu->setPosition({0.f, 0.f}); m_createRoomContainer->addChild(menu);
menu->addChild(makeBoxBtn({280.f, 36.f}, "CHOOSE LEVEL", 3, {s.width / 2.f, s.height / 2.f + 15.f}, &m_chooseLevelLabel));
menu->addChild(makeBoxBtn({130.f, 34.f}, "PUBLIC", 5, {s.width / 2.f + 115.f, s.height / 2.f - 55.f}, &m_privacyLabel));
menu->addChild(makeBtn(ButtonSprite::create("CREATE", 130, true, "bigFont.fnt", "GJ_button_01.png", 36.f, 0.7f), 6, {s.width / 2.f, s.height / 2.f - 98.f}));
m_createErrorLabel = CCLabelBMFont::create("", "bigFont.fnt");
m_createErrorLabel->setColor({255, 80, 80}); m_createErrorLabel->setScale(0.38f);
m_createErrorLabel->setPosition({s.width / 2.f, s.height / 2.f - 124.f}); m_createErrorLabel->setVisible(false);
m_createRoomContainer->addChild(m_createErrorLabel);
this->addChild(m_createRoomContainer, 5);
}
void rebuildLevelPickerPage() {
auto s = CCDirector::sharedDirector()->getWinSize();
m_levelPickerContainer->removeAllChildrenWithCleanup(true);
m_levelPickerContainer->addChild(CCLayerColor::create({165, 65, 0, 255}, s.width, s.height), -1);
auto menu = CCMenu::create(); menu->setPosition({0.f, 0.f}); m_levelPickerContainer->addChild(menu);
for (int i = 0; i < 4; i++) {
int idx = m_levelPage * 4 + i;
if (idx >= (int)m_mainLevels.size()) break;
auto lbl = CCLabelBMFont::create(m_mainLevels[idx].name.c_str(), "bigFont.fnt");
lbl->setScale(0.65f);
auto btn = makeBtn(lbl, 100 + m_mainLevels[idx].id, {45.f, s.height - 55.f - i * 52.f});
btn->setAnchorPoint({0.f, 0.5f}); menu->addChild(btn);
}
if (m_levelPage == 5) {
auto soon = CCLabelBMFont::create("Coming soon...", "bigFont.fnt");
soon->setScale(0.6f); soon->setPosition({s.width / 2.f, 75.f}); m_levelPickerContainer->addChild(soon);
}
menu->addChild(makeBtn(CCSprite::createWithSpriteFrameName("edit_downBtn_001.png"), 7, {s.width / 2.f, 28.f}));
}
void rebuildActiveRoomLobby() {
auto s = CCDirector::sharedDirector()->getWinSize();
m_roomLobbyContainer->removeAllChildrenWithCleanup(true);
m_roomLobbyContainer->addChild(createCleanStripedBG(s), -1);
auto title = CCLabelBMFont::create(fmt::format("{} (MAX {})", m_createdRoomTitle, m_maxPlayers).c_str(), "bigFont.fnt");
title->setScale(0.65f); title->setPosition({s.width / 2.f, s.height - 25.f}); m_roomLobbyContainer->addChild(title);
auto panel = CCScale9Sprite::create("GJ_square01.png");
panel->setContentSize({360.f, 220.f}); panel->setPosition({s.width / 2.f - 15.f, s.height / 2.f - 10.f});
m_roomLobbyContainer->addChild(panel);
auto gm = GameManager::sharedState();
std::string pName = gm->m_playerName.empty() ? "Player" : std::string(gm->m_playerName);
auto card = CCScale9Sprite::create("square02b_001.png");
card->setContentSize({210.f, 44.f}); card->setColor({200, 80, 0});
card->setPosition({panel->getPositionX() - 60.f, panel->getPositionY() + 75.f});
m_roomLobbyContainer->addChild(card);
auto icon = SimplePlayer::create(gm->getPlayerFrame());
icon->setColor(gm->colorForIdx(gm->getPlayerColor())); icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
icon->setPosition({24.f, 22.f}); icon->setScale(0.85f); card->addChild(icon);
auto nameLbl = CCLabelBMFont::create(pName.c_str(), "bigFont.fnt");
nameLbl->setScale(0.5f); nameLbl->setAnchorPoint({0.f, 0.5f}); nameLbl->setPosition({48.f, 22.f}); card->addChild(nameLbl);
auto menu = CCMenu::create(); menu->setPosition({0.f, 0.f}); m_roomLobbyContainer->addChild(menu);
auto startSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png"); startSpr->setScale(0.55f);
menu->addChild(makeBtn(startSpr, 8, {s.width - 30.f, s.height / 2.f + 20.f}));
auto gearSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png"); gearSpr->setScale(0.75f);
menu->addChild(makeBtn(gearSpr, 9, {s.width - 30.f, s.height / 2.f - 40.f}));
menu->addChild(makeBtn(ButtonSprite::create("Cancel Room", 110, true, "bigFont.fnt", "GJ_button_06.png", 30.f, 0.55f), 10, {s.width / 2.f - 15.f, 24.f}));
}
void rebuildRoomList() {
auto s = CCDirector::sharedDirector()->getWinSize();
m_roomsContainer->removeAllChildrenWithCleanup(true);
m_roomsContainer->addChild(createCleanStripedBG(s), -1);
auto gm = GameManager::sharedState();
std::string pName = gm->m_playerName.empty() ? "Player" : std::string(gm->m_playerName);
std::string titleText = m_createdRoomTitle.empty() ? fmt::format("{}'s Room", pName) : m_createdRoomTitle;
auto card = CCLayerColor::create({255, 255, 255, 255}, 360.f, 68.f);
auto icon = SimplePlayer::create(gm->getPlayerFrame());
icon->setColor(gm->colorForIdx(gm->getPlayerColor())); icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
icon->setPosition({42.f, 34.f}); icon->setScale(1.1f); card->addChild(icon);
auto nLbl = CCLabelBMFont::create(titleText.c_str(), "bigFont.fnt");
nLbl->setColor({0, 0, 0}); nLbl->setScale(0.55f); nLbl->setAnchorPoint({0.f, 0.5f}); nLbl->setPosition({82.f, 44.f}); card->addChild(nLbl);
auto lLbl = CCLabelBMFont::create(fmt::format("Level: {} | Max: {}", m_selectedLevelName, m_maxPlayers).c_str(), "goldFont.fnt");
lLbl->setScale(0.45f); lLbl->setAnchorPoint({0.f, 0.5f}); lLbl->setPosition({82.f, 20.f}); card->addChild(lLbl);
auto menu = CCMenu::create(); menu->setPosition({0.f, 0.f}); m_roomsContainer->addChild(menu);
menu->addChild(makeBtn(card, 11, {s.width / 2.f, s.height * 0.55f}));
}
bool init() override {
if (!CCLayer::init()) return false;
m_router = LayerRouter::create(this); m_router->retain();
auto s = CCDirector::sharedDirector()->getWinSize();
auto bMenu = CCMenu::create(); bMenu->setPosition({0.f, 0.f});
m_backBtn = makeBtn(CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png"), 12, {26.f, s.height - 26.f});
bMenu->addChild(m_backBtn); this->addChild(bMenu, 20);
m_lobbyContainer = CCNode::create(); this->addChild(m_lobbyContainer, 1);
if (auto bg = CCSprite::create("MultiplayerBG.png"_spr)) {
bg->setPosition(s / 2.f); bg->setScaleX(s.width / bg->getContentSize().width); bg->setScaleY(s.height / bg->getContentSize().height);
m_lobbyContainer->addChild(bg, -1);
} else { m_lobbyContainer->addChild(createCleanStripedBG(s), -1); }
auto lMenu = CCMenu::create(); lMenu->setPosition({0.f, 0.f}); m_lobbyContainer->addChild(lMenu, 2);
if (auto pSpr = CCSprite::create("Playbutton.png"_spr)) {
pSpr->setScale((s.width * 0.24f) / pSpr->getContentSize().width);
lMenu->addChild(makeBtn(pSpr, 1, {s.width * 0.22f, s.height * 0.62f}));
}
if (auto cSpr = CCSprite::create("Createbutton.png"_spr)) {
cSpr->setScale((s.width * 0.24f) / cSpr->getContentSize().width);
lMenu->addChild(makeBtn(cSpr, 2, {s.width * 0.22f, s.height * 0.36f}));
}
m_roomsContainer = CCNode::create(); m_roomsContainer->setVisible(false); this->addChild(m_roomsContainer, 2);
m_emptyContainer = CCNode::create(); m_emptyContainer->setVisible(false); m_emptyContainer->addChild(createCleanStripedBG(s), -1);
auto eLbl = CCLabelBMFont::create("NO ROOMS WERE FOUND.", "bigFont.fnt");
eLbl->setScale(0.6f); eLbl->setPosition(s / 2.f); m_emptyContainer->addChild(eLbl); this->addChild(m_emptyContainer, 2);
this->buildCreateRoomView(s);
m_levelPickerContainer = CCNode::create(); m_levelPickerContainer->setVisible(false); this->addChild(m_levelPickerContainer, 6);
m_roomLobbyContainer = CCNode::create(); m_roomLobbyContainer->setVisible(false); this->addChild(m_roomLobbyContainer, 7);
this->setKeypadEnabled(true);
return true;
}
void onAction(int tag) {
if (tag >= 100) {
m_selectedLevelID = tag - 100; m_hasChosenLevel = true;
for (auto& lvl : m_mainLevels) if (lvl.id == m_selectedLevelID) m_selectedLevelName = lvl.name;
if (m_chooseLevelLabel) m_chooseLevelLabel->setString(m_selectedLevelName.c_str());
hideAllViews(); m_createRoomContainer->setVisible(true); return;
}
switch (tag) {
case 1: hideAllViews(); if (!m_hasCreatedRoom) m_emptyContainer->setVisible(true); else { rebuildRoomList(); m_roomsContainer->setVisible(true); } break;
case 2: if (m_createErrorLabel) m_createErrorLabel->setVisible(false); hideAllViews(); m_createRoomContainer->setVisible(true); break;
case 3: if (m_createErrorLabel) m_createErrorLabel->setVisible(false); hideAllViews(); m_levelPage = 0; rebuildLevelPickerPage(); m_levelPickerContainer->setVisible(true); break;
case 5: m_isPublic = !m_isPublic; if (m_privacyLabel) m_privacyLabel->setString(m_isPublic ? "PUBLIC" : "PRIVATE"); break;
case 6: {
std::string enteredName = m_roomNameInput ? std::string(m_roomNameInput->getString()) : "";
std::string maxStr = m_maxPlayersInput ? std::string(m_maxPlayersInput->getString()) : "100";
int parsedMax = maxStr.empty() ? 100 : std::atoi(maxStr.c_str());
if (enteredName.empty() || !m_hasChosenLevel || parsedMax < 2) {
if (enteredName.empty()) m_createErrorLabel->setString("ENTER A ROOM NAME!");
else if (!m_hasChosenLevel) m_createErrorLabel->setString("CHOOSE A LEVEL FIRST!");
else m_createErrorLabel->setString("MAX PLAYERS MUST BE AT LEAST 2!");
m_createErrorLabel->setVisible(true); return;
}
m_maxPlayers = parsedMax;
m_createErrorLabel->setVisible(false); m_hasCreatedRoom = true; m_createdRoomTitle = enteredName; g_activeRoomId = enteredName;
if (m_backBtn) m_backBtn->setVisible(false); hideAllViews(); rebuildActiveRoomLobby(); m_roomLobbyContainer->setVisible(true); break;
}
case 7: m_levelPage = (m_levelPage + 1) % 6; rebuildLevelPickerPage(); break;
case 8: { g_isMultiplayerMatch = true; auto lvl = GameLevelManager::sharedState()->getMainLevel(m_selectedLevelID, false); CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.5f, PlayLayer::scene(lvl, false))); break; }
case 9: if (m_backBtn) m_backBtn->setVisible(true); hideAllViews(); m_createRoomContainer->setVisible(true); break;
case 10:
m_hasCreatedRoom = false; m_hasChosenLevel = false;
if (m_roomNameInput) m_roomNameInput->setString("");
if (m_maxPlayersInput) m_maxPlayersInput->setString("100");
if (m_chooseLevelLabel) m_chooseLevelLabel->setString("CHOOSE LEVEL");
if (m_backBtn) m_backBtn->setVisible(true); hideAllViews(); m_lobbyContainer->setVisible(true); break;
case 11: g_activeRoomId = m_createdRoomTitle; if (m_backBtn) m_backBtn->setVisible(false); hideAllViews(); rebuildActiveRoomLobby(); m_roomLobbyContainer->setVisible(true); break;
case 12: onBack(); break;
}
}
void onBack() {
if (m_roomLobbyContainer && m_roomLobbyContainer->isVisible()) return;
if (m_levelPickerContainer && m_levelPickerContainer->isVisible()) { hideAllViews(); m_createRoomContainer->setVisible(true); }
else if (m_lobbyContainer && !m_lobbyContainer->isVisible()) { hideAllViews(); m_lobbyContainer->setVisible(true); }
else { g_isMultiplayerMatch = false; GameManager::sharedState()->fadeInMenuMusic(); CCDirector::sharedDirector()->popSceneWithTransition(0.5f, PopTransition::kPopTransitionFade); }
}
void keyBackClicked() override { onBack(); }
static VersusLayer* create() { auto r = new VersusLayer(); if (r && r->init()) { r->autorelease(); return r; } CC_SAFE_DELETE(r); return nullptr; }
};
void LayerRouter::handle(CCObject* sender) { if (target && sender) target->onAction(sender->getTag()); }
struct MenuBtnHandler : public CCObject {
void onOpen(CCObject*) {
FMODAudioEngine::sharedEngine()->playMusic(resolveModResource("MultiplayerMusic.mp3"), true, 0.5f, 0);
auto scene = CCScene::create(); scene->addChild(VersusLayer::create());
CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.5f, scene));
}
static MenuBtnHandler* create() { auto r = new MenuBtnHandler(); r->autorelease(); return r; }
};
class $modify(MyMenuLayer, MenuLayer) {
struct Fields { MenuBtnHandler* handler = nullptr; };
~MyMenuLayer() { CC_SAFE_RELEASE(m_fields->handler); }
bool init() override {
if (!MenuLayer::init()) return false;
g_isMultiplayerMatch = false;
m_fields->handler = MenuBtnHandler::create(); m_fields->handler->retain();
auto btnSpr = CCSprite::create("MainMenuButton.png"_spr);
if (!btnSpr) btnSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
if (btnSpr && btnSpr->getContentSize().width > 0.f) btnSpr->setScale(48.f / std::max(btnSpr->getContentSize().width, btnSpr->getContentSize().height));
auto mpBtn = CCMenuItemSpriteExtra::create(btnSpr, m_fields->handler, menu_selector(MenuBtnHandler::onOpen));
mpBtn->setID("multiplayer-button"_spr);
if (auto bm = typeinfo_cast<CCMenu*>(this->getChildByID("bottom-menu"))) { bm->addChild(mpBtn); bm->updateLayout(); }
return true;
}
};
