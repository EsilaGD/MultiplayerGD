#pragma once

#include <Geode/Geode.hpp>

class VersusLayer : public cocos2d::CCLayer {
protected:
    bool init() override;
    void onBack(cocos2d::CCObject*);
    void onPlay(cocos2d::CCObject*);
    void onCreate(cocos2d::CCObject*);
    void keyBackClicked() override;

public:
    static VersusLayer* create();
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
