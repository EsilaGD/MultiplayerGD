const express = require("express");
const app = express();
app.use(express.json());

// In-memory room storage
const rooms = new Map();

// Clean up inactive rooms older than 15 minutes
setInterval(() => {
  const now = Date.now();
  for (const [id, room] of rooms.entries()) {
    if (now - room.lastUpdated > 15 * 60 * 1000) {
      rooms.delete(id);
    }
  }
}, 60 * 1000);

// 1. GET /rooms -> List all public rooms
app.get("/rooms", (req, res) => {
  const list = [];
  for (const [id, room] of rooms.entries()) {
    if (room.isPublic && room.players.size < room.maxPlayers) {
      list.push({
        id,
        roomName: room.roomName,
        levelId: room.levelId,
        playerCount: room.players.size,
        maxPlayers: room.maxPlayers
      });
    }
  }
  res.json(list);
});

// 2. POST /create -> Host creates a new room
app.post("/create", (req, res) => {
  const { playerId, username, roomName, levelId, maxPlayers, isPublic } = req.body;
  const roomId = `room_${Math.random().toString(36).substring(2, 8)}`;

  const players = new Map();
  if (playerId) {
    players.set(playerId, {
      playerId,
      username: username || "EsilaGD",
      x: 0,
      y: 0,
      rotation: 0,
      lastSeen: Date.now()
    });
  }

  rooms.set(roomId, {
    id: roomId,
    roomName: roomName || "Multiplayer Room",
    levelId: Number(levelId) || 1,
    maxPlayers: Number(maxPlayers) || 100,
    isPublic: isPublic !== false,
    started: false,
    lastUpdated: Date.now(),
    players
  });

  res.json({ roomId, levelId: Number(levelId) || 1 });
});

// 3. GET /room/:id -> Check lobby status & players
app.get("/room/:id", (req, res) => {
  const room = rooms.get(req.params.id);
  if (!room) return res.status(404).json({ error: "Room not found" });

  res.json({
    roomId: room.id,
    roomName: room.roomName,
    levelId: room.levelId,
    started: room.started || room.players.size >= 2,
    players: Array.from(room.players.values())
  });
});

// 4. POST /sync -> Sync positions & start 10-minute timer when 2nd player joins
app.post("/sync", (req, res) => {
  const { roomId, playerId, x, y, rotation } = req.body;
  const room = rooms.get(roomId);
  if (!room) return res.status(404).json({ error: "Room not found" });

  room.lastUpdated = Date.now();

  if (playerId) {
    const existing = room.players.get(playerId) || { playerId, username: "Player" };
    existing.x = Number(x) || 0;
    existing.y = Number(y) || 0;
    existing.rotation = Number(rotation) || 0;
    existing.lastSeen = Date.now();
    room.players.set(playerId, existing);
  }

  // Find the other player in the room
  let opponent = null;
  for (const [id, p] of room.players.entries()) {
    if (id !== playerId) {
      opponent = p;
      break;
    }
  }

  const opponentConnected = opponent !== null;
  if (opponentConnected) {
    room.started = true;
  }

  res.json({
    opponentConnected,
    opponent
  });
});

const PORT = process.env.PORT || 3000;
app.listen(PORT, () => console.log(`EsilaGD Multiplayer Server running on port ${PORT}`));
