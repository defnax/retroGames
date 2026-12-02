/*******************************************************************************
 * core/GameSettings.h                                                         *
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

// Settings of RetroGames that are not about one game (the "Settings…"
// dialog of the RetroGames page), plus the sound switch of each game, so the
// dialog and the button on the table change the same value.

#pragma once

#include <QString>

namespace GameSettings {

bool invitePopup();               // show a window when an invitation arrives
void setInvitePopup(bool on);
bool inviteBeep();                // beep when an invitation arrives
void setInviteBeep(bool on);
bool onlyMyPlayers();             // decline invitations from people not in "My players"
void setOnlyMyPlayers(bool on);
bool autoAddPlayers();            // add the people you play with to "My players"
void setAutoAddPlayers(bool on);
bool tableDebug();                // "Debug…" button on the game tables (off by default)
void setTableDebug(bool on);

// Sound effects of one game; key = GameModule::soundSetting().
bool sound(const QString &key);
void setSound(const QString &key, bool on);

} // namespace GameSettings
