#pragma once

#include <Geode/Geode.hpp>
#include <string>
#include <vector>

struct RoomPlayerInfo {
    std::string playerId;
    std::string username;
    int iconId = 1;
    int color1 = 0;
    int color2 = 3;
};

struct MultiplayerState {
    // Server & Session
    std::string serverUrl = "https://your-server-url.com";
    bool isMultiplayer = false;
    bool isHost = false;
    std::string roomId = "";
    std::string playerId = "";

    // Room Creation Settings (from your Create Room UI)
    std::string roomName = "Multiplayer Room";
    int selectedLevelId = 1;       // 1 = Stereo Madness ... 22 = Dash
    int maxPlayers = 100;          // Default 100 from your UI
    bool isPublic = true;          // PUBLIC / PRIVATE toggle

    // Lobby & Active Match State
    std::vector<RoomPlayerInfo> playersInRoom;
    bool isWaitingForPlayer = true;
    float matchTimeRemaining = 600.0f; // 10 minutes (600 seconds)

    static MultiplayerState& get() {
        static MultiplayerState instance;
        return instance;
    }

    void resetMatch() {
        isWaitingForPlayer = true;
        matchTimeRemaining = 600.0f;
    }

    void leaveRoom() {
        isMultiplayer = false;
        isHost = false;
        roomId.clear();
        playersInRoom.clear();
        resetMatch();
    }
};
