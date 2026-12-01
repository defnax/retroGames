/*******************************************************************************
 * games/onecard/OneCardSound.h                                                *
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

// Sound effects of the One Card table (short WAVs in sounds/, played with
// QSoundEffect for low latency). On/off is remembered in the GUI settings.
//
// One shared instance that is never destroyed: on Windows, destroying a
// QSoundEffect can block forever inside the audio backend, which froze
// RetroShare whenever a table window was closed.

#pragma once

#include <QObject>

class QSoundEffect;

namespace onecard {

class OneCardSound : public QObject
{
	Q_OBJECT
public:
	enum Effect { Play, Action, Wild, Draw, Penalty, Turn, One, Caught, Shuffle, Win, Lose, EffectCount };

	static OneCardSound *instance();

	void play(Effect effect);
	bool enabled() const;   // read live: the Settings dialog may change it
	void setEnabled(bool enabled);

private:
	OneCardSound();
	QSoundEffect *mEffects[EffectCount] = {};
};

} // namespace onecard
