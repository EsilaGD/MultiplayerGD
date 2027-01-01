#pragma once

#include <Geode/Geode.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/utils/async.hpp>

class VersusLayer : public cocos2d::CCLayer {
protected:
    cocos2d::CCSprite* m_versusBg = nullptr;
    cocos2d::CCLayerGradient* m_plainBg = nullptr;

    bool init() override;
    void setVersusIconVisible(bool visible);
    void onBack(cocos2d::CCObject*);
    void onPlay(cocos2d::CCObject*);
    void onCreate(cocos2d::CCObject*);
    void keyBackClicked() override;

public:
    static VersusLayer* create();
    static cocos2d::CCScene* scene();
};

class PublicRoomsLayer : public cocos2d::CCLayer {
protected:
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    cocos2d::CCMenu* m_roomsMenu = nullptr;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_fetchHolder;

    bool init() override;
    void fetchPublicRooms();
    void onJoinRoom(cocos2d::CCObject* sender);
    void onBack(cocos2d::CCObject*);
    void keyBackClicked() override;

public:
    static PublicRoomsLayer* create();
    static cocos2d::CCScene* scene();
};

class RoomLobbyLayer : public cocos2d::CCLayer {
protected:
    cocos2d::CCNode* m_playerListNode = nullptr;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_pollHolder;

    bool init() override;
    void pollRoomStatus(float dt);
    void refreshPlayerCards();
    void onStartMatch(cocos2d::CCObject*);
    void onRoomSettings(cocos2d::CCObject*);
    void onCancelRoom(cocos2d::CCObject*);

public:
    static RoomLobbyLayer* create();
    static cocos2d::CCScene* scene();
};
