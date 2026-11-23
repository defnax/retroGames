/*******************************************************************************
 * core/GameProtocol.h                                                         *
 *                                                                             *
 * Copyright (C) 2026 RetroShare Team <retroshare.project@gmail.com>           *
 *                                                                             *
 * This program is free software: you can redistribute it and/or modify        *
 * it under the terms of the GNU Affero General Public License as              *
 * published by the Free Software Foundation, either version 3 of the          *
 * License, or (at your option) any later version.                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful,             *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                *
 * GNU Affero General Public License for more details.                         *
 *                                                                             *
 * You should have received a copy of the GNU Affero General Public License    *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.       *
 *                                                                             *
 *******************************************************************************/

// Wire format of RetroGames.
//
// A packet is the 4 bytes "RGM1" followed by a compact UTF-8 JSON object:
//   { "v": 1, "sid": "<table uuid>", "t": "<type>", ... }
//
// Types (H = host, G = guest):
//   invite   H->G  g (game id), gv (game protocol), host (name), seat (int),
//                  seats [{n,k,s,c}]
//   seen     G->H  the invitation arrived (shown to the host while waiting)
//   accept   G->H
//   decline  G->H  why
//   lobby    H->G  seats            (seat list changed while waiting)
//   start    H->G  seats            (game starts, seats are final)
//   seats    H->G  seats            (seat list changed during the game)
//   game     both  d (object, owned by the game module)
//   leave    both  why  (guest left / host closed the table)
//
// Seat entry: n = name, k = "human" | "bot", s = "host" | "invited" |
// "joined" | "declined" | "left", c = connected (bool).

#pragma once

#include <QByteArray>
#include <QJsonObject>

#include <cstdint>

namespace GameProtocol {

constexpr int kVersion = 1;
// GxsTunnel client service id, "RGAM". Must differ from RetroChess (0xC4E5)
// and Connect Four (0x34434e54).
constexpr uint32_t kTunnelServiceId = 0x5247414d;
constexpr int kMaxPacketSize = 256 * 1024;

namespace Type {
constexpr const char *Invite  = "invite";
constexpr const char *Accept  = "accept";
constexpr const char *Decline = "decline";
constexpr const char *Lobby   = "lobby";
constexpr const char *Start   = "start";
constexpr const char *Seats   = "seats";
constexpr const char *Game    = "game";
constexpr const char *Leave   = "leave";
constexpr const char *Seen    = "seen";
}

QByteArray encode(const QJsonObject &packet);
// False for anything that is not a well formed RetroGames packet.
bool decode(const QByteArray &bytes, QJsonObject &packet);

} // namespace GameProtocol
