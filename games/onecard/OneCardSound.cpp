/*******************************************************************************
 * games/onecard/OneCardSound.cpp                                              *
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

#include "OneCardSound.h"

#include "gui/settings/rsharesettings.h"

#include <QSoundEffect>
#include <QUrl>

namespace onecard {

namespace {
const char *const kFiles[OneCardSound::EffectCount] = {
	"play", "action", "wild", "draw", "penalty", "turn", "one", "caught", "shuffle", "win", "lose"
};
const QString kGroup = QStringLiteral("RetroGames");
const QString kKey = QStringLiteral("OneCardSound");
}

OneCardSound *OneCardSound::instance()
{
	// Deliberately leaked, see header. Created on the GUI thread by the first table.
	static OneCardSound *sound = new OneCardSound;
	return sound;
}

OneCardSound::OneCardSound() : QObject(nullptr)
{
	mEnabled = Settings->valueFromGroup(kGroup, kKey, true).toBool();
	// Load everything up front: QSoundEffect decodes asynchronously.
	for (int i = 0; i < EffectCount; ++i) {
		mEffects[i] = new QSoundEffect(this);
		mEffects[i]->setSource(QUrl(QStringLiteral("qrc:/games/onecard/sounds/%1.wav").arg(QLatin1String(kFiles[i]))));
		mEffects[i]->setVolume(0.6);
	}
}

void OneCardSound::setEnabled(bool enabled)
{
	mEnabled = enabled;
	Settings->setValueToGroup(kGroup, kKey, enabled);
}

void OneCardSound::play(Effect effect)
{
	if (!mEnabled || effect < 0 || effect >= EffectCount) return;
	mEffects[effect]->play(); // restarts it if it is still playing
}

} // namespace onecard
