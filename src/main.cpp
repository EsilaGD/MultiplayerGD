#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/web.hpp>
#include <unordered_map>
#include <vector>
#include <string>
#include <algorithm>

using namespace geode::prelude;

struct MainLevelInfo { int id; std::string name; };

struct RemotePlayerState {
    std::string id, name;
    float x = 0.f, y = 0.f, rot = 0.f;
    int gamemode = 0, cubeId = 1, shipId = 1, ballId = 1, ufoId = 1, waveId = 1, robotId = 1, spiderId = 1, swingId = 1;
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

typedef std::vector<MainLevelInfo> LevelList;
typedef std::vector<RemotePlayerState> PlayerStateList;
typedef std::unordered_map<std::string, RemotePlayerVisual> VisualMap;
typedef async::TaskHolder<web::WebResponse> WebTaskHolder;

static bool g_isMultiplayerMatch = false;
static std::string g_activeRoomId = "";
static std::string g_serverUrl = "http://localhost:3000";

static std::string resolveModResource(const std::string& f) {
    auto p = Mod::get()->getResourcesDir() / f;
    return p.exists() ? fmt::format("{}", p) : f;
}

static CCLayer* createCleanStripedBG(CCSize s) {
    auto bg = CCLayer::create();
    ccColor3B c[7] = {{0,255,255},{0,200,255},{0,140,255},{0,50,255},{70,0,255},{130,0,255},{180,0,255}};
    float h = s.height / 7.f;
    for (int i = 0; i < 7; i++) {
        auto st = CCLayerColor::create({c[i].r, c[i].g, c[i].b, 255}, s.width, h + 1.f);
        st->setPosition({0.f, s.height - (i + 1) * h}); bg->addChild(st);
    }
    return bg;
}

class $modify(MpPlayLayer, PlayLayer) {
    struct Fields {
        VisualMap visuals;
        PlayerStateList latestPlayers;
        CCLabelBMFont* hudLabel = nullptr;
        bool matchStarted = false;
        bool countdownActive = false;
        float countdownTime = 0.f;
        float syncTimer = 0.f;
        WebTaskHolder syncListener;
    };

    int getLocalGamemode(PlayerObject* p) {
        if (p->m_isShip) return 1; if (p->m_isBall) return 2; if (p->m_isBird) return 3;
        if (p->m_isDart) return 4; if (p->m_isRobot) return 5; if (p->m_isSpider) return 6;
        if (p->m_isSwing) return 7; return 0;
    }

    IconType modeToIconType(int mode) {
        switch (mode) {
            case 1: return IconType::Ship; case 2: return IconType::Ball; case 3: return IconType::Ufo;
            case 4: return IconType::Wave; case 5: return IconType::Robot; case 6: return IconType::Spider;
            case 7: return IconType::Swing; default: return IconType::Cube;
        }
    }

    int frameForRemoteMode(const RemotePlayerState& st) {
        switch (st.gamemode) {
            case 1: return st.shipId; case 2: return st.ballId; case 3: return st.ufoId;
            case 4: return st.waveId; case 5: return st.robotId; case 6: return st.spiderId;
            case 7: return st.swingId; default: return st.cubeId;
        }
    }

    bool init(GJGameLevel* lvl, bool dontCreateObjects) {
        if (!PlayLayer::init(lvl, dontCreateObjects)) return false;
        if (!g_isMultiplayerMatch) return true;
        auto s = CCDirector::sharedDirector()->getWinSize();
        m_fields->hudLabel = CCLabelBMFont::create("WAITING FOR OTHER PLAYER...", "bigFont.fnt");
        m_fields->hudLabel->setScale(0.6f);
        m_fields->hudLabel->setPosition({s.width / 2, s.height * 0.72f});
        this->addChild(m_fields->hudLabel, 100);
        return true;
    }

    void syncWithServer() {
        if (!m_player1 || g_activeRoomId.empty()) return;
        auto gm = GameManager::sharedState();
        std::string myName = gm->m_playerName.empty() ? "Player" : gm->m_playerName;

        matjson::Value body = matjson::makeObject({
            {"roomId", g_activeRoomId}, {"name", myName},
            {"x", m_player1->getPositionX()}, {"y", m_player1->getPositionY()}, {"rot", m_player1->getRotation()},
            {"gamemode", getLocalGamemode(m_player1)},
            {"cubeId", gm->getPlayerFrame()}, {"shipId", gm->getPlayerShip()}, {"ballId", gm->getPlayerBall()},
            {"ufoId", gm->getPlayerBird()}, {"waveId", gm->getPlayerDart()}, {"robotId", gm->getPlayerRobot()},
            {"spiderId", gm->getPlayerSpider()}, {"swingId", gm->getPlayerSwing()},
            {"color1", gm->getPlayerColor()}, {"color2", gm->getPlayerColor2()}
        });

        auto req = web::WebRequest();
        req.bodyJSON(body);
        m_fields->syncListener.spawn(req.post(fmt::format("{}/sync", g_serverUrl)), [this, myName](web::WebResponse res) {
            if (!res.ok()) return;
            auto jsonRes = res.json();
            if (!jsonRes.isOk()) return;
            auto json = jsonRes.unwrap();
            if (!json["players"].isArray()) return;

            m_fields->latestPlayers.clear();
            for (auto& p : json["players"].asArray().unwrap()) {
                std::string pName = p["name"].asString().unwrapOr("");
                if (pName.empty() || pName == myName) continue;
                RemotePlayerState st;
                st.id = p["id"].asString().unwrapOr(pName); st.name = pName;
                st.x = static_cast<float>(p["x"].asDouble().unwrapOr(0.0));
                st.y = static_cast<float>(p["y"].asDouble().unwrapOr(0.0));
                st.rot = static_cast<float>(p["rot"].asDouble().unwrapOr(0.0));
                st.gamemode = static_cast<int>(p["gamemode"].asInt().unwrapOr(0));
                st.cubeId = static_cast<int>(p["cubeId"].asInt().unwrapOr(1));
                st.shipId = static_cast<int>(p["shipId"].asInt().unwrapOr(1));
                st.ballId = static_cast<int>(p["ballId"].asInt().unwrapOr(1));
                st.ufoId = static_cast<int>(p["ufoId"].asInt().unwrapOr(1));
                st.waveId = static_cast<int>(p["waveId"].asInt().unwrapOr(1));
                st.robotId = static_cast<int>(p["robotId"].asInt().unwrapOr(1));
                st.spiderId = static_cast<int>(p["spiderId"].asInt().unwrapOr(1));
                st.swingId = static_cast<int>(p["swingId"].asInt().unwrapOr(1));
                st.color1 = static_cast<int>(p["color1"].asInt().unwrapOr(0));
                st.color2 = static_cast<int>(p["color2"].asInt().unwrapOr(3));
                m_fields->latestPlayers.push_back(st);
            }
            if (!m_fields->latestPlayers.empty() && !m_fields->matchStarted && !m_fields->countdownActive) {
                m_fields->countdownActive = true;
                m_fields->countdownTime = 0.f;
            }
        });
    }

    void postUpdate(float dt) {
        if (g_isMultiplayerMatch && !m_fields->matchStarted && m_player1) {
            m_player1->setPosition({0.f, m_player1->getPositionY()});
        }
        PlayLayer::postUpdate(dt);
        if (!g_isMultiplayerMatch || !m_objectLayer) return;

        if (m_fields->countdownActive && m_fields->hudLabel) {
            m_fields->countdownTime += dt;
            float t = m_fields->countdownTime;
            if (t < 1.0f) { m_fields->hudLabel->setScale(1.1f); m_fields->hudLabel->setString("3..."); }
            else if (t < 2.0f) { m_fields->hudLabel->setString("2..."); }
            else if (t < 3.0f) { m_fields->hudLabel->setString("1..."); }
            else if (t < 3.8f) { m_fields->hudLabel->setScale(1.4f); m_fields->hudLabel->setString("GO!"); m_fields->matchStarted = true; }
            else { m_fields->hudLabel->setVisible(false); m_fields->countdownActive = false; }
        }

        m_fields->syncTimer += dt;
        if (m_fields->syncTimer >= 0.05f) { m_fields->syncTimer = 0.f; syncWithServer(); }

        auto gm = GameManager::sharedState();
        for (const auto& st : m_fields->latestPlayers) {
            auto& vis = m_fields->visuals[st.id];
            auto c1 = gm->colorForIdx(st.color1), c2 = gm->colorForIdx(st.color2);
            if (!vis.icon) {
                vis.icon = SimplePlayer::create(st.cubeId); vis.icon->setColor(c1); vis.icon->setSecondColor(c2); m_objectLayer->addChild(vis.icon, 10);
                vis.nameTag = CCLabelBMFont::create(st.name.c_str(), "chatFont.fnt"); vis.nameTag->setScale(0.55f); m_objectLayer->addChild(vis.nameTag, 11);
                vis.regularTrail = CCMotionStreak::create(0.3f, 3.f, 10.f, c1, "streak_01_001.png"); m_objectLayer->addChild(vis.regularTrail, 9);
                vis.waveTrail = HardStreak::create(); vis.waveTrail->setColor(c1); m_objectLayer->addChild(vis.waveTrail, 9);
            }
            if (st.gamemode != vis.lastMode) {
                vis.lastMode = st.gamemode;
                vis.icon->updatePlayerFrame(frameForRemoteMode(st), modeToIconType(st.gamemode));
                vis.icon->setColor(c1); vis.icon->setSecondColor(c2);
            }
            CCPoint pos = {st.x, st.y};
            vis.icon->setPosition(pos); vis.icon->setRotation(st.rot);
            vis.nameTag->setPosition({st.x, st.y + 24.f}); vis.regularTrail->setPosition(pos);
            bool isWave = (st.gamemode == 4);
            if (isWave) { if (!vis.wasWave) vis.waveTrail->reset(); vis.waveTrail->addPoint(pos); }
            else if (vis.wasWave) vis.waveTrail->stopStroke();
            vis.wasWave = isWave;
        }
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        for (auto& [id, vis] : m_fields->visuals) {
            if (vis.regularTrail) vis.regularTrail->reset();
            if (vis.waveTrail) { vis.waveTrail->stopStroke(); vis.waveTrail->reset(); }
            vis.wasWave = false;
        }
    }
};

class VersusLayer;

struct LayerRouter : public CCObject {
    VersusLayer* target = nullptr;
    void handle(CCObject* sender);
    static LayerRouter* create(VersusLayer* t) {
        auto r = new LayerRouter(); r->target = t; r->autorelease(); return r;
}
};
class VersusLayer : public CCLayer {
public:
CCNode *m_lobbyContainer = nullptr, *m_roomsContainer = nullptr, *m_emptyContainer = nullptr;
CCNode *m_createRoomContainer = nullptr, m_levelPickerContainer = nullptr, m_roomLobbyContainer = nullptr;
CCMenuItemSpriteExtra m_backBtn = nullptr;
TextInput m_roomNameInput = nullptr;
CCLabelBMFont *m_chooseLevelLabel = nullptr, *m_maxPlayersLabel = nullptr, *m_privacyLabel = nullptr, m_createErrorLabel = nullptr;
LayerRouter m_router = nullptr;
int m_levelPage = 0, m_selectedLevelID = 1, m_maxPlayers = 100;
std::string m_selectedLevelName = "Stereo Madness", m_createdRoomTitle = "";
bool m_hasChosenLevel = false, m_hasCreatedRoom = false, m_isPublic = true;
LevelList m_mainLevels = {
{1,"Stereo Madness"},{2,"Back On Track"},{3,"Polargeist"},{4,"Dry Out"},{5,"Base After Base"},
{6,"Cant Let Go"},{7,"Jumper"},{8,"Time Machine"},{9,"Cycles"},{10,"xStep"},{11,"Clutterfunk"},
{12,"Theory of Everything"},{13,"Electroman Adventures"},{14,"Clubstep"},{15,"Electrodynamix"},
{16,"Hexagon Force"},{17,"Blast Processing"},{18,"Theory of Everything 2"},
{19,"Geometrical Dominator"},{20,"Deadlocked"},{21,"Fingerdash"},{22,"Dash"}
};
~VersusLayer() override { CC_SAFE_RELEASE(m_router); }
CCMenuItemSpriteExtra* makeBtn(CCNode* spr, int actionTag, CCPoint pos) {
auto btn = CCMenuItemSpriteExtra::create(spr, m_router, menu_selector(LayerRouter::handle));
btn->setTag(actionTag); btn->setPosition(pos); return btn;
}
CCMenuItemSpriteExtra* makeBoxBtn(CCSize sz, const char* txt, CCLabelBMFont*& outLbl, int actionTag, CCPoint pos) {
auto bg = CCScale9Sprite::create("square02b_001.png"); bg->setColor({130, 65, 20}); bg->setContentSize(sz);
outLbl = CCLabelBMFont::create(txt, "goldFont.fnt"); outLbl->setScale(0.65f); outLbl->setPosition(sz / 2); bg->addChild(outLbl);
return makeBtn(bg, actionTag, pos);
}
void hideAllViews() {
for (auto* n : {m_lobbyContainer, m_roomsContainer, m_emptyContainer, m_createRoomContainer, m_levelPickerContainer, m_roomLobbyContainer})
if (n) n->setVisible(false);
}
void buildCreateRoomView(CCSize s) {
m_createRoomContainer = CCNode::create(); m_createRoomContainer->setVisible(false); this->addChild(m_createRoomContainer, 4);
m_createRoomContainer->addChild(createCleanStripedBG(s), -1);
auto panel = CCScale9Sprite::create("GJ_square01.png"); panel->setContentSize({380.f, 250.f}); panel->setPosition(s / 2); m_createRoomContainer->addChild(panel);
m_roomNameInput = TextInput::create(320.f, "ENTER YOUR ROOM NAME", "goldFont.fnt");
m_roomNameInput->setPosition({s.width / 2, s.height / 2 + 80.f}); m_roomNameInput->setMaxCharCount(24); m_createRoomContainer->addChild(m_roomNameInput);
auto menu = CCMenu::create(); menu->setPosition({0, 0}); m_createRoomContainer->addChild(menu);
menu->addChild(makeBoxBtn({280.f, 36.f}, "CHOOSE LEVEL", m_chooseLevelLabel, 3, {s.width / 2, s.height / 2 + 25.f}));
menu->addChild(makeBoxBtn({110.f, 34.f}, "100", m_maxPlayersLabel, 4, {s.width / 2 - 80.f, s.height / 2 - 25.f}));
menu->addChild(makeBoxBtn({130.f, 34.f}, "PUBLIC", m_privacyLabel, 5, {s.width / 2 + 75.f, s.height / 2 - 25.f}));
menu->addChild(makeBtn(ButtonSprite::create("CREATE", 130, true, "bigFont.fnt", "GJ_button_01.png", 32.f, 0.7f), 6, {s.width / 2, s.height / 2 - 78.f}));
m_createErrorLabel = CCLabelBMFont::create("", "bigFont.fnt"); m_createErrorLabel->setColor({255, 80, 80});
m_createErrorLabel->setScale(0.38f); m_createErrorLabel->setPosition({s.width / 2, s.height / 2 - 108.f});
m_createErrorLabel->setVisible(false); m_createRoomContainer->addChild(m_createErrorLabel);
}
void rebuildLevelPickerPage() {
auto s = CCDirector::sharedDirector()->getWinSize();
m_levelPickerContainer->removeAllChildrenWithCleanup(true);
m_levelPickerContainer->addChild(CCLayerColor::create({165, 65, 0, 255}, s.width, s.height), -1);
auto menu = CCMenu::create(); menu->setPosition({0, 0}); m_levelPickerContainer->addChild(menu);
for (int i = 0; i < 4; i++) {
int idx = m_levelPage * 4 + i;
if (idx >= (int)m_mainLevels.size()) break;
auto lbl = CCLabelBMFont::create(m_mainLevels[idx].name.c_str(), "bigFont.fnt"); lbl->setScale(0.75f);
auto btn = makeBtn(lbl, 100 + m_mainLevels[idx].id, {45.f, s.height - 55.f - (i * 58.f)});
btn->setAnchorPoint({0.f, 0.5f}); menu->addChild(btn);
}
if (m_levelPage == 5) {
auto soon = CCLabelBMFont::create("Coming soon...", "bigFont.fnt"); soon->setScale(0.8f); soon->setPosition({s.width / 2, 65.f}); m_levelPickerContainer->addChild(soon);
}
auto down = CCSprite::createWithSpriteFrameName("edit_downBtn_001.png"); down->setColor({120, 45, 0}); down->setScale(1.6f);
menu->addChild(makeBtn(down, 7, {s.width / 2, 28.f}));
}
void rebuildActiveRoomLobby() {
auto s = CCDirector::sharedDirector()->getWinSize();
m_roomLobbyContainer->removeAllChildrenWithCleanup(true);
m_roomLobbyContainer->addChild(createCleanStripedBG(s), -1);
auto title = CCLabelBMFont::create("MULTIPLAYER", "bigFont.fnt"); title->setScale(0.8f); title->setPosition({s.width / 2, s.height - 25.f}); m_roomLobbyContainer->addChild(title);
auto panel = CCScale9Sprite::create("GJ_square01.png"); panel->setContentSize({350.f, 220.f}); panel->setPosition({s.width * 0.46f, s.height * 0.48f}); m_roomLobbyContainer->addChild(panel);
auto gm = GameManager::sharedState();
std::string pName = gm->m_playerName.empty() ? "Player" : gm->m_playerName;
auto card = CCScale9Sprite::create("square02b_001.png"); card->setColor({185, 75, 0}); card->setContentSize({210.f, 44.f});
card->setPosition({panel->getPositionX() - 60.f, panel->getPositionY() + 75.f}); m_roomLobbyContainer->addChild(card);
auto icon = SimplePlayer::create(gm->getPlayerFrame()); icon->setColor(gm->colorForIdx(gm->getPlayerColor())); icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
icon->setPosition({24.f, 22.f}); icon->setScale(0.85f); card->addChild(icon);
auto nameLbl = CCLabelBMFont::create(pName.c_str(), "bigFont.fnt"); nameLbl->setAnchorPoint({0.f, 0.5f}); nameLbl->setScale(0.55f); nameLbl->setPosition({52.f, 22.f}); card->addChild(nameLbl);
auto menu = CCMenu::create(); menu->setPosition({0, 0}); m_roomLobbyContainer->addChild(menu);
auto startSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png"); startSpr->setScale(0.45f);
menu->addChild(makeBtn(startSpr, 8, {s.width - 30.f, s.height * 0.56f}));
auto gearSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png"); gearSpr->setScale(0.65f);
menu->addChild(makeBtn(gearSpr, 9, {s.width - 30.f, s.height * 0.38f}));
menu->addChild(makeBtn(ButtonSprite::create("Cancel Room", 110, true, "bigFont.fnt", "GJ_button_06.png", 28.f, 0.55f), 10, {s.width * 0.46f, s.height * 0.16f}));
}
void rebuildRoomList() {
auto s = CCDirector::sharedDirector()->getWinSize();
m_roomsContainer->removeAllChildrenWithCleanup(true);
m_roomsContainer->addChild(createCleanStripedBG(s), -1);
auto gm = GameManager::sharedState();
std::string pName = gm->m_playerName.empty() ? "Player" : gm->m_playerName;
std::string titleText = m_createdRoomTitle.empty() ? fmt::format("{}'s room", pName) : m_createdRoomTitle;
auto card = CCLayerColor::create({255, 255, 255, 255}, 360.f, 68.f);
auto icon = SimplePlayer::create(gm->getPlayerFrame()); icon->setColor(gm->colorForIdx(gm->getPlayerColor())); icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
icon->setPosition({42.f, 34.f}); icon->setScale(1.1f); card->addChild(icon);
auto nLbl = CCLabelBMFont::create(titleText.c_str(), "bigFont.fnt"); nLbl->setColor({0,0,0}); nLbl->setAnchorPoint({0.f,0.5f}); nLbl->setScale(0.65f); nLbl->setPosition({95.f,44.f}); card->addChild(nLbl);
auto lLbl = CCLabelBMFont::create(fmt::format("(Level: {})", m_selectedLevelName).c_str(), "chatFont.fnt"); lLbl->setColor({0,0,0}); lLbl->setAnchorPoint({0.f,0.5f}); lLbl->setScale(0.85f); lLbl->setPosition({95.f,20.f}); card->addChild(lLbl);
auto menu = CCMenu::create(); menu->setPosition({0, 0}); m_roomsContainer->addChild(menu);
menu->addChild(makeBtn(card, 11, {s.width / 2, s.height * 0.72f}));
}
bool init() override {
if (!CCLayer::init()) return false;
m_router = LayerRouter::create(this); m_router->retain();
auto s = CCDirector::sharedDirector()->getWinSize();
auto bMenu = CCMenu::create(); bMenu->setPosition({0, 0});
m_backBtn = makeBtn(CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png"), 12, {25.f, s.height - 25.f});
bMenu->addChild(m_backBtn); this->addChild(bMenu, 30);
m_lobbyContainer = CCNode::create(); this->addChild(m_lobbyContainer, 1);
if (auto bg = CCSprite::create(resolveModResource("MultiplayerBG.png").c_str())) {
bg->setPosition(s / 2); bg->setScaleX(s.width / bg->getContentWidth()); bg->setScaleY(s.height / bg->getContentHeight()); m_lobbyContainer->addChild(bg, -1);
}
auto lMenu = CCMenu::create(); lMenu->setPosition({0, 0}); m_lobbyContainer->addChild(lMenu);
if (auto pSpr = CCSprite::create(resolveModResource("Playbutton.png").c_str())) {
pSpr->setScale(1.6f); lMenu->addChild(makeBtn(pSpr, 1, {s.width * 0.28f, s.height * 0.65f}));
}
if (auto cSpr = CCSprite::create(resolveModResource("Createbutton.png").c_str())) {
cSpr->setScale(1.6f); lMenu->addChild(makeBtn(cSpr, 2, {s.width * 0.28f, s.height * 0.28f}));
}
m_roomsContainer = CCNode::create(); m_roomsContainer->setVisible(false); this->addChild(m_roomsContainer, 2);
m_emptyContainer = CCNode::create(); m_emptyContainer->setVisible(false); this->addChild(m_emptyContainer, 3);
m_emptyContainer->addChild(createCleanStripedBG(s), -1);
auto eLbl = CCLabelBMFont::create("NO ROOMS WERE CREATED\nOR YOU HAVE NO INTERNET", "bigFont.fnt");
eLbl->setAlignment(kCCTextAlignmentCenter); eLbl->setScale(0.65f); eLbl->setPosition(s / 2); m_emptyContainer->addChild(eLbl);
this->buildCreateRoomView(s);
m_levelPickerContainer = CCNode::create(); m_levelPickerContainer->setVisible(false); this->addChild(m_levelPickerContainer, 5);
m_roomLobbyContainer = CCNode::create(); m_roomLobbyContainer->setVisible(false); this->addChild(m_roomLobbyContainer, 6);
this->setKeypadEnabled(true); return true;
}
void onAction(int tag) {
if (tag >= 100) {
m_selectedLevelID = tag - 100; m_hasChosenLevel = true;
for (auto& lvl : m_mainLevels) if (lvl.id == m_selectedLevelID) { m_selectedLevelName = lvl.name; break; }
m_chooseLevelLabel->setString(m_selectedLevelName.c_str()); hideAllViews(); m_createRoomContainer->setVisible(true);
return;
}
switch (tag) {
case 1: hideAllViews(); if (!m_hasCreatedRoom) m_emptyContainer->setVisible(true); else { rebuildRoomList(); m_roomsContainer->setVisible(true); } break;
case 2: m_createErrorLabel->setVisible(false); hideAllViews(); m_createRoomContainer->setVisible(true); break;
case 3: m_createErrorLabel->setVisible(false); hideAllViews(); m_levelPage = 0; rebuildLevelPickerPage(); m_levelPickerContainer->setVisible(true); break;
case 4: m_maxPlayers = (m_maxPlayers == 100) ? 50 : (m_maxPlayers == 50) ? 10 : (m_maxPlayers == 10) ? 2 : 100; m_maxPlayersLabel->setString(fmt::format("{}", m_maxPlayers).c_str()); break;
case 5: m_isPublic = !m_isPublic; m_privacyLabel->setString(m_isPublic ? "PUBLIC" : "PRIVATE"); break;
case 6: {
std::string enteredName = m_roomNameInput ? m_roomNameInput->getString() : "";
if (enteredName.empty() || !m_hasChosenLevel) {
m_createErrorLabel->setString(enteredName.empty() && !m_hasChosenLevel ? "Error: Enter a room name and choose a level." : enteredName.empty() ? "Error: Enter a room name." : "Error: Choose a level.");
m_createErrorLabel->setVisible(true); return;
}
m_createErrorLabel->setVisible(false); m_hasCreatedRoom = true; m_createdRoomTitle = enteredName; g_activeRoomId = enteredName;
if (m_backBtn) m_backBtn->setVisible(false);
hideAllViews(); rebuildActiveRoomLobby(); m_roomLobbyContainer->setVisible(true);
break;
}
case 7: m_levelPage = (m_levelPage + 1) % 6; rebuildLevelPickerPage(); break;
case 8: {
g_isMultiplayerMatch = true;
auto lvl = GameLevelManager::sharedState()->getMainLevel(m_selectedLevelID, false);
CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.4f, PlayLayer::scene(lvl, false)));
break;
}
case 9: if (m_backBtn) m_backBtn->setVisible(true); hideAllViews(); m_createRoomContainer->setVisible(true); break;
case 10: {
m_hasCreatedRoom = false; m_hasChosenLevel = false; m_createdRoomTitle = ""; g_activeRoomId = "";
if (m_roomNameInput) m_roomNameInput->setString("");
if (m_chooseLevelLabel) m_chooseLevelLabel->setString("CHOOSE LEVEL");
if (m_backBtn) m_backBtn->setVisible(true);
hideAllViews(); m_lobbyContainer->setVisible(true);
break;
}
case 11: g_activeRoomId = m_createdRoomTitle; if (m_backBtn) m_backBtn->setVisible(false); hideAllViews(); rebuildActiveRoomLobby(); m_roomLobbyContainer->setVisible(true); break;
case 12: onBack(); break;
}
}
void onBack() {
if (m_roomLobbyContainer && m_roomLobbyContainer->isVisible()) return;
if (m_levelPickerContainer->isVisible()) { hideAllViews(); m_createRoomContainer->setVisible(true); }
else if (!m_lobbyContainer->isVisible()) { hideAllViews(); m_lobbyContainer->setVisible(true); }
else { g_isMultiplayerMatch = false; GameManager::sharedState()->fadeInMenuMusic(); CCDirector::sharedDirector()->popSceneWithTransition(0.5f, PopTransition::kPopTransitionFade); }
}
void keyBackClicked() override { onBack(); }
static VersusLayer* create() { auto r = new VersusLayer(); if (r && r->init()) { r->autorelease(); return r; } delete r; return nullptr; }
};
void LayerRouter::handle(CCObject* sender) { if (target && sender) target->onAction(sender->getTag()); }
struct MenuBtnHandler : public CCObject {
void onOpen(CCObject*) {
FMODAudioEngine::sharedEngine()->playMusic(resolveModResource("MultiplayerMusic.mp3").c_str(), true, 0.5f, 0);
auto scene = CCScene::create(); scene->addChild(VersusLayer::create());
CCDirector::sharedDirector()->pushScene(CCTransitionFade::create(0.5f, scene));
}
static MenuBtnHandler* create() { auto r = new MenuBtnHandler(); r->autorelease(); return r; }
};
class $modify(MyMenuLayer, MenuLayer) {
struct Fields { Ref handler; };
bool init() override {
if (!MenuLayer::init()) return false;
g_isMultiplayerMatch = false;
m_fields->handler = MenuBtnHandler::create();
auto btnSpr = CCSprite::create(resolveModResource("MainMenuButton.png").c_str());
if (!btnSpr || btnSpr->getContentSize().width <= 2.f) { btnSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png"); btnSpr->setScale(0.45f); }
else btnSpr->setScale(48.f / (std::max)(btnSpr->getContentWidth(), btnSpr->getContentHeight()));
auto mpBtn = CCMenuItemSpriteExtra::create(btnSpr, m_fields->handler, menu_selector(MenuBtnHandler::onOpen));
mpBtn->setID("multiplayer-button"_spr);
if (auto bm = this->getChildByID("bottom-menu")) { bm->addChild(mpBtn); bm->updateLayout(); }
return true;
}
};
