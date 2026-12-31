#include "VersusLayer.hpp"
#include "MultiplayerState.hpp"
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

using namespace geode::prelude;

// =========================================================
// 1. MAIN LEVEL SELECTOR POPUP (Stereo Madness -> Dash)
// =========================================================
class LevelSelectPopup : public geode::Popup<> {
protected:
    std::function<void(int, std::string)> m_onSelect;

    bool setup() override {
        this->setTitle("Choose Level");

        static const std::vector<std::pair<int, std::string>> kMainLevels = {
            { 1, "Stereo Madness" },
            { 2, "Back On Track" },
            { 3, "Polargeist" },
            { 4, "Dry Out" },
            { 5, "Base After Base" },
            { 6, "Cant Let Go" },
            { 7, "Jumper" },
            { 8, "Time Machine" },
            { 9, "Cycles" },
            { 10, "xStep" },
            { 11, "Clutterfunk" },
            { 12, "Theory of Everything" },
            { 13, "Electroman Adventures" },
            { 14, "Clubstep" },
            { 15, "Electrodynamix" },
            { 16, "Hexagon Force" },
            { 17, "Blast Processing" },
            { 18, "Theory of Everything 2" },
            { 19, "Geometrical Dominator" },
            { 20, "Deadlocked" },
            { 21, "Fingerdash" },
            { 22, "Dash" }
        };

        auto scroll = geode::ScrollLayer::create({ 260.f, 180.f });
        scroll->setPosition({ m_size.width / 2 - 130.f, m_size.height / 2 - 95.f });

        float itemHeight = 36.f;
        float totalHeight = std::max(180.f, itemHeight * float(kMainLevels.size()));
        scroll->m_contentLayer->setContentSize({ 260.f, totalHeight });

        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        scroll->m_contentLayer->addChild(menu);

        for (size_t i = 0; i < kMainLevels.size(); ++i) {
            int lvlId = kMainLevels[i].first;
            const auto& lvlName = kMainLevels[i].second;

            auto label = CCLabelBMFont::create(lvlName.c_str(), "bigFont.fnt");
            label->setScale(0.45f);
            label->setAnchorPoint({ 0.f, 0.5f });

            auto btn = CCMenuItemSpriteExtra::create(
                label, this, menu_selector(LevelSelectPopup::onPickLevel)
            );
            btn->setTag(lvlId);
            btn->setUserObject("levelName", CCString::create(lvlName));
            btn->setAnchorPoint({ 0.f, 0.5f });
            btn->setPosition({ 14.f, totalHeight - (float(i) + 0.5f) * itemHeight });
            menu->addChild(btn);
        }

        scroll->moveToTop();
        m_mainLayer->addChild(scroll);
        return true;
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
        ret->m_onSelect = std::move(cb);
        if (ret && ret->initAnchored(300.f, 230.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// =========================================================
// 2. CREATE ROOM POPUP (Your Exact Brown Box Design)
// =========================================================
class CreateRoomPopup : public geode::Popup<> {
protected:
    geode::TextInput* m_nameInput = nullptr;
    geode::TextInput* m_maxPlayersInput = nullptr;
    CCLabelBMFont* m_levelBtnLabel = nullptr;
    CCLabelBMFont* m_privacyLabel = nullptr;
    async::TaskHolder<web::WebResponse> m_createHolder;

    bool setup() override {
        auto& mp = MultiplayerState::get();
        mp.selectedLevelId = 1;
        mp.maxPlayers = 100;
        mp.isPublic = true;

        // Room Name Input
        m_nameInput = geode::TextInput::create(240.f, "ENTER YOUR ROOM NAME", "bigFont.fnt");
        m_nameInput->setPosition({ m_size.width / 2, m_size.height - 45.f });
        m_mainLayer->addChild(m_nameInput);

        // Choose Level Button
        auto lvlBg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
        lvlBg->setColor({ 40, 20, 10 });
        lvlBg->setContentSize({ 210.f, 34.f });
        m_levelBtnLabel = CCLabelBMFont::create("CHOOSE LEVEL", "goldFont.fnt");
        m_levelBtnLabel->setScale(0.5f);
        m_levelBtnLabel->setPosition(lvlBg->getContentSize() / 2);
        lvlBg->addChild(m_levelBtnLabel);

        auto lvlBtn = CCMenuItemSpriteExtra::create(
            lvlBg, this, menu_selector(CreateRoomPopup::onOpenLevelList)
        );
        lvlBtn->setPosition({ 0.f, 18.f });

        // Max Players Input (100)
        m_maxPlayersInput = geode::TextInput::create(95.f, "100", "goldFont.fnt");
        m_maxPlayersInput->setString("100");
        m_maxPlayersInput->setFilter("0123456789");
        m_maxPlayersInput->setPosition({ m_size.width / 2 - 75.f, m_size.height / 2 - 28.f });
        m_mainLayer->addChild(m_maxPlayersInput);

        // PUBLIC / PRIVATE Toggle Button
        auto privBg = cocos2d::extension::CCScale9Sprite::create("square02b_001.png");
        privBg->setColor({ 40, 20, 10 });
        privBg->setContentSize({ 95.f, 30.f });
        m_privacyLabel = CCLabelBMFont::create("PUBLIC", "goldFont.fnt");
        m_privacyLabel->setScale(0.45f);
        m_privacyLabel->setPosition(privBg->getContentSize() / 2);
        privBg->addChild(m_privacyLabel);

        auto privBtn = CCMenuItemSpriteExtra::create(
            privBg, this, menu_selector(CreateRoomPopup::onTogglePrivacy)
        );
        privBtn->setPosition({ 75.f, -28.f });

        // Green CREATE Button
        auto createSpr = ButtonSprite::create("CREATE", 110, true, "bigFont.fnt", "GJ_button_01.png", 36.f, 0.7f);
        auto createBtn = CCMenuItemSpriteExtra::create(
            createSpr, this, menu_selector(CreateRoomPopup::onConfirmCreate)
        );
        createBtn->setPosition({ 0.f, -75.f });

        auto menu = CCMenu::create();
        menu->setPosition(m_size / 2);
        menu->addChild(lvlBtn);
        menu->addChild(privBtn);
        menu->addChild(createBtn);
        m_mainLayer->addChild(menu);

        return true;
    }

    void onOpenLevelList(CCObject*) {
        LevelSelectPopup::create([this](int lvlId, std::string name) {
            MultiplayerState::get().selectedLevelId = lvlId;
            if (m_levelBtnLabel) {
                m_levelBtnLabel->setString(name.c_str());
            }
        })->show();
    }

    void onTogglePrivacy(CCObject*) {
        auto& mp = MultiplayerState::get();
        mp.isPublic = !mp.isPublic;
        if (m_privacyLabel) {
            m_privacyLabel->setString(mp.isPublic ? "PUBLIC" : "PRIVATE");
        }
    }

    void onConfirmCreate(CCObject*) {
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
            [this](web::WebResponse res) {
                auto& mp = MultiplayerState::get();
                if (res.ok() && res.json().isOk()) {
                    auto data = res.json().unwrap();
                    mp.roomId = data["roomId"].asString().unwrapOr("room_1");
                } else {
                    mp.roomId = "local_room";
                }
                this->onClose(nullptr);
                CCDirector::sharedDirector()->replaceScene(
                    CCTransitionFade::create(0.4f, RoomLobbyLayer::scene())
                );
            }
        );
    }

public:
    static CreateRoomPopup* create() {
        auto ret = new CreateRoomPopup();
        if (ret && ret->initAnchored(330.f, 220.f)) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// =========================================================
// 3. MULTIPLAYER ROOM LOBBY (Your Player Card + Play/Gear/Cancel)
// =========================================================
bool RoomLobbyLayer::init() {
    if (!CCLayer::init()) return false;

    auto winSize = CCDirector::sharedDirector()->getWinSize();

    // Background
    auto bg = CCSprite::create("MultiplayerBG.png"_spr);
    if (bg) {
        bg->setPosition(winSize / 2);
        bg->setScaleX(winSize.width / bg->getContentSize().width);
        bg->setScaleY(winSize.height / bg->getContentSize().height);
        this->addChild(bg, -1);
    }

    // Header "MULTIPLAYER"
auto title = CCLabelBMFont::create("MULTIPLAYER", "bigFont.fnt");
title->setPosition({ winSize.width / 2, winSize.height - 24.f });
title->setScale(0.75f);
this->addChild(title, 5);
// Brown Room Box
auto panel = cocos2d::extension::CCScale9Sprite::create("GJ_square01.png");
panel->setContentSize({ 310.f, 185.f });
panel->setPosition({ winSize.width / 2 - 15.f, winSize.height / 2 + 4.f });
this->addChild(panel, 2);
m_playerListNode = CCNode::create();
m_playerListNode->setPosition({ panel->getPositionX() - 140.f, panel->getPositionY() + 65.f });
this->addChild(m_playerListNode, 4);
this->refreshPlayerCards();
// Right-Side Green Play Button + Settings Gear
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
// Bottom Red CANCEL ROOM Button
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
CreateRoomPopup::create()->show();
}
void RoomLobbyLayer::onCancelRoom(CCObject*) {
this->unschedule(schedule_selector(RoomLobbyLayer::pollRoomStatus));
MultiplayerState::get().leaveRoom();
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.4f, VersusLayer::scene())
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
// 4. MAIN VERSUS SCREEN (Play + Create Buttons on Left)
// =========================================================
bool VersusLayer::init() {
if (!CCLayer::init()) return false;
auto winSize = CCDirector::sharedDirector()->getWinSize();
// Background (Globe + Crossed Swords on the Right)
auto bg = CCSprite::create("MultiplayerBG.png"_spr);
if (bg) {
bg->setPosition(winSize / 2);
bg->setScaleX(winSize.width / bg->getContentSize().width);
bg->setScaleY(winSize.height / bg->getContentSize().height);
this->addChild(bg, -1);
}
// Top-Left Back Arrow
auto backSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
auto backBtn = CCMenuItemSpriteExtra::create(
backSpr, this, menu_selector(VersusLayer::onBack)
);
backBtn->setPosition({ 25.f, winSize.height - 25.f });
// Left-Side Play Button
auto playSpr = CCSprite::create("Playbutton.png"_spr);
if (playSpr) limitNodeSize(playSpr, { 130.f, 45.f }, 1.f, 0.1f);
auto playBtn = CCMenuItemSpriteExtra::create(
playSpr, this, menu_selector(VersusLayer::onPlay)
);
playBtn->setPosition({ 115.f, winSize.height / 2 + 36.f });
// Left-Side Create Button
auto createSpr = CCSprite::create("Createbutton.png"_spr);
if (createSpr) limitNodeSize(createSpr, { 130.f, 45.f }, 1.f, 0.1f);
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
FLAlertLayer::create("Multiplayer", "No public rooms active right now, or server is offline.", "OK")->show();
}
void VersusLayer::onCreate(CCObject*) {
CreateRoomPopup::create()->show();
}
void VersusLayer::onBack(CCObject*) {
MultiplayerState::get().leaveRoom();
GameManager::sharedState()->fadeInMenuMusic();
CCDirector::sharedDirector()->replaceScene(
CCTransitionFade::create(0.4f, MenuLayer::scene(false))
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

---

### 3. Keep `src/main.cpp` Tiny & Clean
Now `src/main.cpp` only needs to hook `MenuLayer` and open `VersusLayer::scene()` with a properly sized `MainMenuButton.png`:

```cpp
#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include "VersusLayer.hpp"

using namespace geode::prelude;

class $modify(MyMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = this->getChildByID("bottom-menu");
        if (menu) {
            auto mpSpr = CCSprite::create("MainMenuButton.png"_spr);
            if (mpSpr) limitNodeSize(mpSpr, { 45.f, 45.f }, 1.f, 0.1f);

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
        CCDirector::sharedDirector()->replaceScene(
            CCTransitionFade::create(0.4f, VersusLayer::scene())
        );
    }
};
