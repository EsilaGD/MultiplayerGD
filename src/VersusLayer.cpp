#include "VersusLayer.hpp"
#include "MultiplayerState.hpp"

using namespace geode::prelude;

static CCLayerGradient* createCleanGradientBG() {
    auto bg = CCLayerGradient::create({ 0, 215, 255, 255 }, { 125, 0, 255, 255 });
    bg->setVector({ 0.f, -1.f });
    return bg;
}

// =========================================================
// 1. MAIN LEVEL SELECTOR POPUP (Stereo Madness -> Dash)
// =========================================================
class LevelSelectPopup : public geode::Popup {
protected:
    std::function<void(int, std::string)> m_onSelect;
    int m_page = 0;
    CCMenu* m_listMenu = nullptr;

    static const std::vector<std::pair<int, std::string>>& getLevels() {
        static const std::vector<std::pair<int, std::string>> kMainLevels = {
            { 1, "Stereo Madness" }, { 2, "Back On Track" }, { 3, "Polargeist" },
            { 4, "Dry Out" }, { 5, "Base After Base" }, { 6, "Cant Let Go" },
            { 7, "Jumper" }, { 8, "Time Machine" }, { 9, "Cycles" },
            { 10, "xStep" }, { 11, "Clutterfunk" }, { 12, "Theory of Everything" },
            { 13, "Electroman Adventures" }, { 14, "Clubstep" }, { 15, "Electrodynamix" },
            { 16, "Hexagon Force" }, { 17, "Blast Processing" }, { 18, "Theory of Everything 2" },
            { 19, "Geometrical Dominator" }, { 20, "Deadlocked" }, { 21, "Fingerdash" },
            { 22, "Dash" }
        };
        return kMainLevels;
    }

    bool init(std::function<void(int, std::string)> cb) {
        if (!Popup::init(310.f, 230.f)) return false;

        m_onSelect = std::move(cb);
        this->setTitle("Choose Level");

        auto innerBg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
        innerBg->setColor({ 85, 35, 10 });
        innerBg->setContentSize({ 255.f, 165.f });
        innerBg->setPosition({ m_size.width / 2, m_size.height / 2 - 12.f });
        m_mainLayer->addChild(innerBg);

        m_listMenu = CCMenu::create();
        m_listMenu->setPosition({ 0.f, 0.f });
        m_mainLayer->addChild(m_listMenu, 5);

        auto navMenu = CCMenu::create();
        navMenu->setPosition({ 0.f, 0.f });
        m_mainLayer->addChild(navMenu, 10);

        auto upSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
        upSpr->setRotation(90.f);
        upSpr->setScale(0.6f);
        auto upBtn = CCMenuItemSpriteExtra::create(upSpr, this, menu_selector(LevelSelectPopup::onPrevPage));
        upBtn->setPosition({ m_size.width - 20.f, m_size.height / 2 + 25.f });
        navMenu->addChild(upBtn);

        auto downSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_02_001.png");
        downSpr->setRotation(-90.f);
        downSpr->setScale(0.6f);
        auto downBtn = CCMenuItemSpriteExtra::create(downSpr, this, menu_selector(LevelSelectPopup::onNextPage));
        downBtn->setPosition({ m_size.width - 20.f, m_size.height / 2 - 45.f });
        navMenu->addChild(downBtn);

        this->refreshPage();
        return true;
    }

    void refreshPage() {
        m_listMenu->removeAllChildren();
        const auto& levels = getLevels();
        int perPage = 4;
        int startIdx = m_page * perPage;

        for (int i = 0; i < perPage; ++i) {
            int idx = startIdx + i;
            if (idx >= int(levels.size())) break;

            int lvlId = levels[idx].first;
            const auto& lvlName = levels[idx].second;

            auto label = CCLabelBMFont::create(lvlName.c_str(), "bigFont.fnt");
            label->setScale(0.48f);
            label->setAnchorPoint({ 0.f, 0.5f });

            auto btn = CCMenuItemSpriteExtra::create(
                label, this, menu_selector(LevelSelectPopup::onPickLevel)
            );
            btn->setTag(lvlId);
            btn->setUserObject("levelName", CCString::create(lvlName));
            btn->setAnchorPoint({ 0.f, 0.5f });
            btn->setPosition({ 42.f, m_size.height / 2 + 45.f - float(i) * 38.f });
            m_listMenu->addChild(btn);
        }
    }

    void onPrevPage(CCObject*) {
        if (m_page > 0) {
            m_page--;
            this->refreshPage();
        }
    }

    void onNextPage(CCObject*) {
        int maxPage = (int(getLevels().size()) - 1) / 4;
        if (m_page < maxPage) {
            m_page++;
            this->refreshPage();
        }
    }

    void onPickLevel(CCObject* sender) {
        auto btn = static_cast<CCMenuItemSpriteExtra*>(sender);
        int lvlId = btn->getTag();
        auto strObj = static_cast<CCString*>(btn->getUserObject("levelName"));
        std::string name = strObj ? strObj->getCString() : "Stereo Madness";

        if (m_onSelect) m_onSelect(lvlId, name);
        this->onClose(nullptr);
    }

public:
    static LevelSelectPopup* create(std::function<void(int, std::string)> cb) {
        auto ret = new LevelSelectPopup();
        if (ret && ret->init(std::move(cb))) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// =========================================================
// 2. FULL-SCREEN CREATE ROOM LAYER (With Green X Button!)
// =========================================================
bool CreateRoomLayer::init() {
    if (!CCLayer::init()) return false;

    auto winSize = CCDirector::sharedDirector()->getWinSize();
    auto& mp = MultiplayerState::get();
    mp.selectedLevelId = 1;
    mp.maxPlayers = 100;
    mp.isPublic = true;

    // Clean Gradient Background (No Versus Icon, No Faded Buttons!)
    this->addChild(createCleanGradientBG(), -1);

    // Large Brown Panel
    auto panel = cocos2d::extension::CCScale9Sprite::create("GJ_square01.png");
    panel->setContentSize({ 340.f, 235.f });
    panel->setPosition(winSize / 2);
    this->addChild(panel, 1);

    // Green X Close Button on Top-Left Corner of the Brown Panel
    auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
    closeSpr->setScale(0.85f);
    auto backBtn = CCMenuItemSpriteExtra::create(
        closeSpr, this, menu_selector(CreateRoomLayer::onBack)
    );
    backBtn->setPosition({
        winSize.width / 2 - 170.f,
        winSize.height / 2 + 117.5f
    });

    // Room Name Input Bar
    m_nameInput = geode::TextInput::create(260.f, "ENTER YOUR ROOM NAME", "bigFont.fnt");
    m_nameInput->setPosition({ winSize.width / 2, winSize.height / 2 + 72.f });
    this->addChild(m_nameInput, 5);

    // CHOOSE LEVEL Bar
    auto lvlBg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
    lvlBg->setColor({ 35, 15, 5 });
    lvlBg->setContentSize({ 235.f, 34.f });
    m_levelBtnLabel = CCLabelBMFont::create("CHOOSE LEVEL", "goldFont.fnt");
    m_levelBtnLabel->setScale(0.55f);
    m_levelBtnLabel->setPosition(lvlBg->getContentSize() / 2);
    lvlBg->addChild(m_levelBtnLabel);

    auto lvlBtn = CCMenuItemSpriteExtra::create(
        lvlBg, this, menu_selector(CreateRoomLayer::onOpenLevelList)
    );
    lvlBtn->setPosition({ winSize.width / 2, winSize.height / 2 + 16.f });

    // Max Players Input (100)
    m_maxPlayersInput = geode::TextInput::create(105.f, "100", "goldFont.fnt");
    m_maxPlayersInput->setString("100");
    m_maxPlayersInput->setFilter("0123456789");
    m_maxPlayersInput->setPosition({ winSize.width / 2 - 88.f, winSize.height / 2 - 38.f });
    this->addChild(m_maxPlayersInput, 5);

    // PUBLIC / PRIVATE Toggle
    auto privBg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
    privBg->setColor({ 35, 15, 5 });
    privBg->setContentSize({ 105.f, 32.f });
    m_privacyLabel = CCLabelBMFont::create("PUBLIC", "goldFont.fnt");
    m_privacyLabel->setScale(0.5f);
    m_privacyLabel->setPosition(privBg->getContentSize() / 2);
    privBg->addChild(m_privacyLabel);

    auto privBtn = CCMenuItemSpriteExtra::create(
        privBg, this, menu_selector(CreateRoomLayer::onTogglePrivacy)
    );
    privBtn->setPosition({ winSize.width / 2 + 88.f, winSize.height / 2 - 38.f });

    // Green CREATE Button at Bottom of Panel
    auto createSpr = ButtonSprite::create("CREATE", 120, true, "bigFont.fnt", "GJ_button_01.png", 38.f, 0.75f);
    auto createBtn = CCMenuItemSpriteExtra::create(
        createSpr, this, menu_selector(CreateRoomLayer::onConfirmCreate)
    );
    createBtn->setPosition({ winSize.width / 2, winSize.height / 2 - 86.f });

    auto menu = CCMenu::create();
    menu->setPosition({ 0.f, 0.f });
    menu->addChild(backBtn);
    menu->addChild(lvlBtn);
    menu->addChild(privBtn);
    menu->addChild(createBtn);
    this->addChild(menu, 10);

    this->setKeypadEnabled(true);
    return true;
}

void CreateRoomLayer::onBack(CCObject*) {
    CCDirector::sharedDirector()->replaceScene(
        CCTransitionFade::create(0.35f, VersusLayer::scene())
    );
}

void CreateRoomLayer::keyBackClicked() {
    this->onBack(nullptr);
}

void CreateRoomLayer::onOpenLevelList(CCObject*) {
    LevelSelectPopup::create([this](int lvlId, std::string name) {
        MultiplayerState::get().selectedLevelId = lvlId;
        if (m_levelBtnLabel) {
            m_levelBtnLabel->setString(name.c_str());
        }
    })->show();
}

void CreateRoomLayer::onTogglePrivacy(CCObject*) {
    auto& mp = MultiplayerState::get();
    mp.isPublic = !mp.isPublic;
    if (m_privacyLabel) {
        m_privacyLabel->setString(mp.isPublic ? "PUBLIC" : "PRIVATE");
    }
}

void CreateRoomLayer::onConfirmCreate(CCObject*) {
    auto& mp = MultiplayerState::get();
    std::string rName = m_nameInput->getString();
    mp.roomName = rName.empty() ? "Multiplayer Room" : rName;

    int maxP = geode::utils::numFromString<int>(m_maxPlayersInput->getString()).unwrapOr(100);
    mp.maxPlayers = std::clamp(maxP, 2, 100);
    mp.isHost = true;
    mp.isMultiplayer = true;

    if (mp.playerId.empty()) {
        mp.playerId = fmt::format("player_{}", rand() % 900000 + 100000);
    }

    auto gm = GameManager::sharedState();
    mp.playersInRoom = {{
        mp.playerId,
gm->m_playerName.empty() ? "EsilaGD" : gm->m_playerName,
gm->getPlayerFrame(),
gm->getPlayerColor(),
gm->getPlayerColor2()
}};
matjson::Value body = matjson::makeObject({
{ "playerId", mp.playerId },
{ "username", mp.playersInRoom[0].username },
{ "roomName", mp.roomName },
{ "levelId", mp.selectedLevelId },
{ "maxPlayers", mp.maxPlayers },
{ "isPublic", mp.isPublic }
});
web::WebRequest req;
req.bodyJSON(body);
m_createHolder.spawn(
req.post(fmt::format("{}/create", mp.serverUrl)),
[](web::WebResponse res) {
auto& mp = MultiplayerState::get();
if (res.ok() && res.json().isOk()) {
auto data = res.json().unwrap();
mp.roomId = data["roomId"].asString().unwrapOr("room_1");
} else {
mp.roomId = "local_room";
}
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.4f, RoomLobbyLayer::scene())
);
}
);
}
CreateRoomLayer* CreateRoomLayer::create() {
auto ret = new CreateRoomLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* CreateRoomLayer::scene() {
auto scene = CCScene::create();
scene->addChild(CreateRoomLayer::create());
return scene;
}
// =========================================================
// 3. PUBLIC ROOMS SCREEN (When Tapping Play)
// =========================================================
bool PublicRoomsLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
this->addChild(createCleanGradientBG(), -1);
auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
auto backBtn = CCMenuItemSpriteExtra::create(
backSpr, this, menu_selector(PublicRoomsLayer::onBack)
);
backBtn->setPosition({ 25.f, winSize.height - 25.f });
auto topMenu = CCMenu::create();
topMenu->setPosition({ 0.f, 0.f });
topMenu->addChild(backBtn);
this->addChild(topMenu, 10);
m_statusLabel = CCLabelBMFont::create("LOADING ROOMS...", "bigFont.fnt");
m_statusLabel->setPosition(winSize / 2);
m_statusLabel->setScale(0.55f);
m_statusLabel->setAlignment(kCCTextAlignmentCenter);
this->addChild(m_statusLabel, 5);
m_roomsMenu = CCMenu::create();
m_roomsMenu->setPosition({ winSize.width / 2, winSize.height / 2 + 40.f });
this->addChild(m_roomsMenu, 5);
this->setKeypadEnabled(true);
this->fetchPublicRooms();
return true;
}
void PublicRoomsLayer::fetchPublicRooms() {
auto& mp = MultiplayerState::get();
web::WebRequest req;
m_fetchHolder.spawn(
req.get(fmt::format("{}/rooms", mp.serverUrl)),
[this](web::WebResponse res) {
if (!res.ok() || !res.json().isOk()) {
m_statusLabel->setString("NO ROOMS WERE CREATED\nOR YOU HAVE NO INTERNET");
m_statusLabel->setVisible(true);
return;
}
auto rooms = res.json().unwrap();
m_roomsMenu->removeAllChildren();
if (!rooms.isArray() || rooms.asArray().unwrap().empty()) {
m_statusLabel->setString("NO ROOMS WERE CREATED\nOR YOU HAVE NO INTERNET");
m_statusLabel->setVisible(true);
return;
}
m_statusLabel->setVisible(false);
float yOffset = 0.f;
for (auto& room : rooms.asArray().unwrap()) {
std::string rId = room["id"].asString().unwrapOr("room");
std::string rName = room["roomName"].asString().unwrapOr("Multiplayer Room");
int levelId = int(room["levelId"].asInt().unwrapOr(1));
auto btnSpr = ButtonSprite::create(
rName.c_str(), 180, true, "bigFont.fnt", "GJ_button_01.png", 34.f, 0.55f
);
auto joinBtn = CCMenuItemSpriteExtra::create(
btnSpr, this, menu_selector(PublicRoomsLayer::onJoinRoom)
);
joinBtn->setID(rId);
joinBtn->setTag(levelId);
joinBtn->setPosition({ 0.f, yOffset });
m_roomsMenu->addChild(joinBtn);
yOffset -= 44.f;
}
}
);
}
void PublicRoomsLayer::onJoinRoom(CCObject* sender) {
auto btn = static_cast<CCNode*>(sender);
auto& mp = MultiplayerState::get();
mp.roomId = btn->getID();
mp.selectedLevelId = btn->getTag();
mp.isHost = false;
mp.isMultiplayer = true;
if (mp.playerId.empty()) {
mp.playerId = fmt::format("player_{}", rand() % 900000 + 100000);
}
auto level = GameLevelManager::sharedState()->getMainLevel(mp.selectedLevelId, false);
if (level) {
auto scene = PlayLayer::scene(level, false);
CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
}
}
void PublicRoomsLayer::onBack(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, VersusLayer::scene())
);
}
void PublicRoomsLayer::keyBackClicked() {
this->onBack(nullptr);
}
PublicRoomsLayer* PublicRoomsLayer::create() {
auto ret = new PublicRoomsLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* PublicRoomsLayer::scene() {
auto scene = CCScene::create();
scene->addChild(PublicRoomsLayer::create());
return scene;
}
// =========================================================
// 4. MULTIPLAYER ROOM LOBBY
// =========================================================
bool RoomLobbyLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
this->addChild(createCleanGradientBG(), -1);
auto title = CCLabelBMFont::create("MULTIPLAYER", "bigFont.fnt");
title->setPosition({ winSize.width / 2, winSize.height - 24.f });
title->setScale(0.75f);
this->addChild(title, 5);
auto panel = cocos2d::extension::CCScale9Sprite::create("GJ_square01.png");
panel->setContentSize({ 310.f, 185.f });
panel->setPosition({ winSize.width / 2 - 15.f, winSize.height / 2 + 4.f });
this->addChild(panel, 2);
m_playerListNode = CCNode::create();
m_playerListNode->setPosition({ panel->getPositionX() - 140.f, panel->getPositionY() + 65.f });
this->addChild(m_playerListNode, 4);
this->refreshPlayerCards();
auto playSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
playSpr->setScale(0.55f);
auto playBtn = CCMenuItemSpriteExtra::create(
playSpr, this, menu_selector(RoomLobbyLayer::onStartMatch)
);
playBtn->setPosition({ winSize.width - 35.f, winSize.height / 2 + 25.f });
auto gearSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
gearSpr->setScale(0.65f);
auto gearBtn = CCMenuItemSpriteExtra::create(
gearSpr, this, menu_selector(RoomLobbyLayer::onRoomSettings)
);
gearBtn->setPosition({ winSize.width - 35.f, winSize.height / 2 - 25.f });
auto cancelSpr = ButtonSprite::create("CANCEL ROOM", 130, true, "bigFont.fnt", "GJ_button_06.png", 30.f, 0.55f);
auto cancelBtn = CCMenuItemSpriteExtra::create(
cancelSpr, this, menu_selector(RoomLobbyLayer::onCancelRoom)
);
cancelBtn->setPosition({ winSize.width / 2 - 15.f, 26.f });
auto menu = CCMenu::create();
menu->setPosition({ 0.f, 0.f });
menu->addChild(playBtn);
menu->addChild(gearBtn);
menu->addChild(cancelBtn);
this->addChild(menu, 10);
this->schedule(schedule_selector(RoomLobbyLayer::pollRoomStatus), 1.0f);
return true;
}
void RoomLobbyLayer::refreshPlayerCards() {
if (!m_playerListNode) return;
m_playerListNode->removeAllChildren();
auto& mp = MultiplayerState::get();
float yOffset = 0.f;
for (const auto& p : mp.playersInRoom) {
auto card = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
card->setColor({ 190, 85, 15 });
card->setContentSize({ 185.f, 34.f });
card->setAnchorPoint({ 0.f, 0.5f });
card->setPosition({ 0.f, yOffset });
auto icon = SimplePlayer::create(p.iconId);
icon->setColor(GameManager::sharedState()->colorForIdx(p.color1));
icon->setSecondColor(GameManager::sharedState()->colorForIdx(p.color2));
icon->setScale(0.75f);
icon->setPosition({ 20.f, 17.f });
card->addChild(icon);
auto nameLbl = CCLabelBMFont::create(p.username.c_str(), "bigFont.fnt");
nameLbl->setScale(0.45f);
nameLbl->setAnchorPoint({ 0.f, 0.5f });
nameLbl->setPosition({ 42.f, 17.f });
card->addChild(nameLbl);
m_playerListNode->addChild(card);
yOffset -= 40.f;
}
}
void RoomLobbyLayer::pollRoomStatus(float dt) {
auto& mp = MultiplayerState::get();
if (mp.roomId.empty() || mp.roomId == "local_room") return;
web::WebRequest req;
m_pollHolder.spawn(
req.get(fmt::format("{}/room/{}", mp.serverUrl, mp.roomId)),
[this](web::WebResponse res) {
if (!res.ok() || !res.json().isOk()) return;
auto data = res.json().unwrap();
if (data["started"].asBool().unwrapOr(false)) {
this->onStartMatch(nullptr);
}
}
);
}
void RoomLobbyLayer::onStartMatch(CCObject*) {
this->unschedule(schedule_selector(RoomLobbyLayer::pollRoomStatus));
auto& mp = MultiplayerState::get();
mp.isMultiplayer = true;
mp.resetMatch();
auto level = GameLevelManager::sharedState()->getMainLevel(mp.selectedLevelId, false);
if (level) {
auto scene = PlayLayer::scene(level, false);
CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
}
}
void RoomLobbyLayer::onRoomSettings(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, CreateRoomLayer::scene())
);
}
void RoomLobbyLayer::onCancelRoom(CCObject*) {
this->unschedule(schedule_selector(RoomLobbyLayer::pollRoomStatus));
MultiplayerState::get().leaveRoom();
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, VersusLayer::scene())
);
}
RoomLobbyLayer* RoomLobbyLayer::create() {
auto ret = new RoomLobbyLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* RoomLobbyLayer::scene() {
auto scene = CCScene::create();
scene->addChild(RoomLobbyLayer::create());
return scene;
}
// =========================================================
// 5. MAIN VERSUS SCREEN (Shows Versus Icon Here Only)
// =========================================================
bool VersusLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
auto bg = CCSprite::create("MultiplayerBG.png"_spr);
if (bg) {
bg->setPosition(winSize / 2);
bg->setScaleX(winSize.width / bg->getContentSize().width);
bg->setScaleY(winSize.height / bg->getContentSize().height);
this->addChild(bg, -1);
}
auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
auto backBtn = CCMenuItemSpriteExtra::create(
backSpr, this, menu_selector(VersusLayer::onBack)
);
backBtn->setPosition({ 25.f, winSize.height - 25.f });
auto playSpr = CCSprite::create("Playbutton.png"_spr);
if (playSpr) {
playSpr->setScale(125.f / playSpr->getContentSize().width);
}
auto playBtn = CCMenuItemSpriteExtra::create(
playSpr, this, menu_selector(VersusLayer::onPlay)
);
playBtn->setPosition({ 115.f, winSize.height / 2 + 36.f });
auto createSpr = CCSprite::create("Createbutton.png"_spr);
if (createSpr) {
createSpr->setScale(125.f / createSpr->getContentSize().width);
}
auto createBtn = CCMenuItemSpriteExtra::create(
createSpr, this, menu_selector(VersusLayer::onCreate)
);
createBtn->setPosition({ 115.f, winSize.height / 2 - 36.f });
auto menu = CCMenu::create();
menu->setPosition({ 0.f, 0.f });
menu->addChild(backBtn);
menu->addChild(playBtn);
menu->addChild(createBtn);
this->addChild(menu, 10);
this->setKeypadEnabled(true);
return true;
}
void VersusLayer::onPlay(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, PublicRoomsLayer::scene())
);
}
void VersusLayer::onCreate(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, CreateRoomLayer::scene())
);
}
void VersusLayer::onBack(CCObject*) {
MultiplayerState::get().leaveRoom();
GameManager::sharedState()->fadeInMenuMusic();
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, MenuLayer::scene(false))
);
}
void VersusLayer::keyBackClicked() {
this->onBack(nullptr);
}
VersusLayer* VersusLayer::create() {
auto ret = new VersusLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* VersusLayer::scene() {
auto scene = CCScene::create();
scene->addChild(VersusLayer::create());
return scene;
}
gm->getPlayerColor2()
}};
matjson::Value body = matjson::makeObject({
{ "playerId", mp.playerId },
{ "username", pName },
{ "roomName", mp.roomName },
{ "levelId", mp.selectedLevelId },
{ "maxPlayers", mp.maxPlayers },
{ "isPublic", mp.isPublic }
});
web::WebRequest req;
req.bodyJSON(body);
m_createHolder.spawn(
req.post(fmt::format("{}/create", mp.serverUrl)),
[](web::WebResponse res) {
auto& mp = MultiplayerState::get();
if (res.ok() && res.json().isOk()) {
auto data = res.json().unwrap();
mp.roomId = data["roomId"].asString().unwrapOr("room_1");
} else {
mp.roomId = "local_room";
}
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.4f, RoomLobbyLayer::scene())
);
}
);
}
CreateRoomLayer* CreateRoomLayer::create() {
auto ret = new CreateRoomLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* CreateRoomLayer::scene() {
auto scene = CCScene::create();
scene->addChild(CreateRoomLayer::create());
return scene;
}
// =========================================================
// 3. PUBLIC ROOMS SCREEN (When Tapping Play)
// =========================================================
bool PublicRoomsLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
this->addChild(createCleanGradientBG(), -1);
auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
auto backBtn = CCMenuItemSpriteExtra::create(
backSpr, this, menu_selector(PublicRoomsLayer::onBack)
);
backBtn->setPosition({ 25.f, winSize.height - 25.f });
auto topMenu = CCMenu::create();
topMenu->setPosition({ 0.f, 0.f });
topMenu->addChild(backBtn);
this->addChild(topMenu, 10);
m_statusLabel = CCLabelBMFont::create("LOADING ROOMS...", "bigFont.fnt");
m_statusLabel->setPosition(winSize / 2);
m_statusLabel->setScale(0.55f);
m_statusLabel->setAlignment(kCCTextAlignmentCenter);
this->addChild(m_statusLabel, 5);
m_roomsMenu = CCMenu::create();
m_roomsMenu->setPosition({ winSize.width / 2, winSize.height / 2 + 40.f });
this->addChild(m_roomsMenu, 5);
this->setKeypadEnabled(true);
this->fetchPublicRooms();
return true;
}
void PublicRoomsLayer::fetchPublicRooms() {
auto& mp = MultiplayerState::get();
web::WebRequest req;
m_fetchHolder.spawn(
req.get(fmt::format("{}/rooms", mp.serverUrl)),
[this](web::WebResponse res) {
if (!res.ok() || !res.json().isOk()) {
m_statusLabel->setString("NO ROOMS WERE CREATED\nOR YOU HAVE NO INTERNET");
m_statusLabel->setVisible(true);
return;
}
auto rooms = res.json().unwrap();
m_roomsMenu->removeAllChildren();
if (!rooms.isArray() || rooms.asArray().unwrap().empty()) {
m_statusLabel->setString("NO ROOMS WERE CREATED\nOR YOU HAVE NO INTERNET");
m_statusLabel->setVisible(true);
return;
}
m_statusLabel->setVisible(false);
float yOffset = 0.f;
for (auto& room : rooms.asArray().unwrap()) {
std::string rId = room["id"].asString().unwrapOr("room");
std::string rName = room["roomName"].asString().unwrapOr("Multiplayer Room");
int levelId = int(room["levelId"].asInt().unwrapOr(1));
auto btnSpr = ButtonSprite::create(
rName.c_str(), 180, true, "bigFont.fnt", "GJ_button_01.png", 34.f, 0.55f
);
auto joinBtn = CCMenuItemSpriteExtra::create(
btnSpr, this, menu_selector(PublicRoomsLayer::onJoinRoom)
);
joinBtn->setID(rId);
joinBtn->setTag(levelId);
joinBtn->setPosition({ 0.f, yOffset });
m_roomsMenu->addChild(joinBtn);
yOffset -= 44.f;
}
}
);
}
void PublicRoomsLayer::onJoinRoom(CCObject* sender) {
auto btn = static_cast<CCNode*>(sender);
auto& mp = MultiplayerState::get();
mp.roomId = btn->getID();
mp.selectedLevelId = btn->getTag();
mp.isHost = false;
mp.isMultiplayer = true;
if (mp.playerId.empty()) {
mp.playerId = fmt::format("player_{}", rand() % 900000 + 100000);
}
auto level = GameLevelManager::sharedState()->getMainLevel(mp.selectedLevelId, false);
if (level) {
auto scene = PlayLayer::scene(level, false);
CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
}
}
void PublicRoomsLayer::onBack(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, VersusLayer::scene())
);
}
void PublicRoomsLayer::keyBackClicked() {
this->onBack(nullptr);
}
PublicRoomsLayer* PublicRoomsLayer::create() {
auto ret = new PublicRoomsLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* PublicRoomsLayer::scene() {
auto scene = CCScene::create();
scene->addChild(PublicRoomsLayer::create());
return scene;
}
// =========================================================
// 4. MULTIPLAYER ROOM LOBBY
// =========================================================
bool RoomLobbyLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
this->addChild(createCleanGradientBG(), -1);
auto title = CCLabelBMFont::create("MULTIPLAYER", "bigFont.fnt");
title->setPosition({ winSize.width / 2, winSize.height - 24.f });
title->setScale(0.75f);
this->addChild(title, 5);
auto panel = cocos2d::extension::CCScale9Sprite::create("GJ_square01.png");
panel->setContentSize({ 310.f, 185.f });
panel->setPosition({ winSize.width / 2 - 15.f, winSize.height / 2 + 4.f });
this->addChild(panel, 2);
m_playerListNode = CCNode::create();
m_playerListNode->setPosition({ panel->getPositionX() - 140.f, panel->getPositionY() + 65.f });
this->addChild(m_playerListNode, 4);
this->refreshPlayerCards();
auto playSpr = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
playSpr->setScale(0.55f);
auto playBtn = CCMenuItemSpriteExtra::create(
playSpr, this, menu_selector(RoomLobbyLayer::onStartMatch)
);
playBtn->setPosition({ winSize.width - 35.f, winSize.height / 2 + 25.f });
auto gearSpr = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
gearSpr->setScale(0.65f);
auto gearBtn = CCMenuItemSpriteExtra::create(
gearSpr, this, menu_selector(RoomLobbyLayer::onRoomSettings)
);
gearBtn->setPosition({ winSize.width - 35.f, winSize.height / 2 - 25.f });
auto cancelSpr = ButtonSprite::create("CANCEL ROOM", 130, true, "bigFont.fnt", "GJ_button_06.png", 30.f, 0.55f);
auto cancelBtn = CCMenuItemSpriteExtra::create(
cancelSpr, this, menu_selector(RoomLobbyLayer::onCancelRoom)
);
cancelBtn->setPosition({ winSize.width / 2 - 15.f, 26.f });
auto menu = CCMenu::create();
menu->setPosition({ 0.f, 0.f });
menu->addChild(playBtn);
menu->addChild(gearBtn);
menu->addChild(cancelBtn);
this->addChild(menu, 10);
this->schedule(schedule_selector(RoomLobbyLayer::pollRoomStatus), 1.0f);
return true;
}
void RoomLobbyLayer::refreshPlayerCards() {
if (!m_playerListNode) return;
m_playerListNode->removeAllChildren();
auto& mp = MultiplayerState::get();
float yOffset = 0.f;
for (const auto& p : mp.playersInRoom) {
auto card = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
card->setColor({ 190, 85, 15 });
card->setContentSize({ 185.f, 34.f });
card->setAnchorPoint({ 0.f, 0.5f });
card->setPosition({ 0.f, yOffset });
auto icon = SimplePlayer::create(p.iconId);
icon->setColor(GameManager::sharedState()->colorForIdx(p.color1));
icon->setSecondColor(GameManager::sharedState()->colorForIdx(p.color2));
icon->setScale(0.75f);
icon->setPosition({ 20.f, 17.f });
card->addChild(icon);
auto nameLbl = CCLabelBMFont::create(p.username.c_str(), "bigFont.fnt");
nameLbl->setScale(0.45f);
nameLbl->setAnchorPoint({ 0.f, 0.5f });
nameLbl->setPosition({ 42.f, 17.f });
card->addChild(nameLbl);
m_playerListNode->addChild(card);
yOffset -= 40.f;
}
}
void RoomLobbyLayer::pollRoomStatus(float dt) {
auto& mp = MultiplayerState::get();
if (mp.roomId.empty() || mp.roomId == "local_room") return;
web::WebRequest req;
m_pollHolder.spawn(
req.get(fmt::format("{}/room/{}", mp.serverUrl, mp.roomId)),
[this](web::WebResponse res) {
if (!res.ok() || !res.json().isOk()) return;
auto data = res.json().unwrap();
if (data["started"].asBool().unwrapOr(false)) {
this->onStartMatch(nullptr);
}
}
);
}
void RoomLobbyLayer::onStartMatch(CCObject*) {
this->unschedule(schedule_selector(RoomLobbyLayer::pollRoomStatus));
auto& mp = MultiplayerState::get();
mp.isMultiplayer = true;
mp.resetMatch();
auto level = GameLevelManager::sharedState()->getMainLevel(mp.selectedLevelId, false);
if (level) {
auto scene = PlayLayer::scene(level, false);
CCDirector::sharedDirector()->replaceScene(CCTransitionFade::create(0.5f, scene));
}
}
void RoomLobbyLayer::onRoomSettings(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, CreateRoomLayer::scene())
);
}
void RoomLobbyLayer::onCancelRoom(CCObject*) {
this->unschedule(schedule_selector(RoomLobbyLayer::pollRoomStatus));
MultiplayerState::get().leaveRoom();
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, VersusLayer::scene())
);
}
RoomLobbyLayer* RoomLobbyLayer::create() {
auto ret = new RoomLobbyLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* RoomLobbyLayer::scene() {
auto scene = CCScene::create();
scene->addChild(RoomLobbyLayer::create());
return scene;
}
// =========================================================
// 5. MAIN VERSUS SCREEN (Shows Versus Icon Here Only)
// =========================================================
bool VersusLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
auto bg = CCSprite::create("MultiplayerBG.png"_spr);
if (bg) {
bg->setPosition(winSize / 2);
bg->setScaleX(winSize.width / bg->getContentSize().width);
bg->setScaleY(winSize.height / bg->getContentSize().height);
this->addChild(bg, -1);
}
auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
auto backBtn = CCMenuItemSpriteExtra::create(
backSpr, this, menu_selector(VersusLayer::onBack)
);
backBtn->setPosition({ 25.f, winSize.height - 25.f });
auto playSpr = CCSprite::create("Playbutton.png"_spr);
if (playSpr) {
playSpr->setScale(125.f / playSpr->getContentSize().width);
}
auto playBtn = CCMenuItemSpriteExtra::create(
playSpr, this, menu_selector(VersusLayer::onPlay)
);
playBtn->setPosition({ 115.f, winSize.height / 2 + 36.f });
auto createSpr = CCSprite::create("Createbutton.png"_spr);
if (createSpr) {
createSpr->setScale(125.f / createSpr->getContentSize().width);
}
auto createBtn = CCMenuItemSpriteExtra::create(
createSpr, this, menu_selector(VersusLayer::onCreate)
);
createBtn->setPosition({ 115.f, winSize.height / 2 - 36.f });
auto menu = CCMenu::create();
menu->setPosition({ 0.f, 0.f });
menu->addChild(backBtn);
menu->addChild(playBtn);
menu->addChild(createBtn);
this->addChild(menu, 10);
this->setKeypadEnabled(true);
return true;
}
void VersusLayer::onPlay(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, PublicRoomsLayer::scene())
);
}
void VersusLayer::onCreate(CCObject*) {
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, CreateRoomLayer::scene())
);
}
void VersusLayer::onBack(CCObject*) {
MultiplayerState::get().leaveRoom();
GameManager::sharedState()->fadeInMenuMusic();
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.35f, MenuLayer::scene(false))
);
}
void VersusLayer::keyBackClicked() {
this->onBack(nullptr);
}
VersusLayer* VersusLayer::create() {
auto ret = new VersusLayer();
if (ret && ret->init()) {
ret->autorelease();
return ret;
}
CC_SAFE_DELETE(ret);
return nullptr;
}
CCScene* VersusLayer::scene() {
auto scene = CCScene::create();
scene->addChild(VersusLayer::create());
return scene;
}
