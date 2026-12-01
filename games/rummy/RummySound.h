/*******************************************************************************
 * games/rummy/RummySound.h                                                    *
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

// Sound effects of the Rummy table. One shared instance that is never
// destroyed: destroying a QSoundEffect can hang on Windows.

#pragma once

#include <QObject>

class QSoundEffect;

namespace rummy {

class RummySound : public QObject
{
	Q_OBJECT
public:
	enum Effect { Draw, Select, Meld, LayOff, Discard, Shuffle, Turn, Rummy, Win, Lose, EffectCount };

	static RummySound *instance();
	void play(Effect effect);
	bool enabled() const;   // read live: the Settings dialog may change it
	void setEnabled(bool enabled);

private:
	RummySound();
	QSoundEffect *mEffects[EffectCount] = {};
};

} // namespace rummy
