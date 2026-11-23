/*******************************************************************************
 * games/hearts/HeartsSound.cpp                                                *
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

#include "HeartsSound.h"

#include "gui/settings/rsharesettings.h"

#include <QSoundEffect>
#include <QUrl>

namespace hearts {

namespace {
const char *const kFiles[HeartsSound::EffectCount] = {
	"play", "select", "trick", "shuffle", "broken", "queen", "moon", "turn", "win", "lose"
};
const QString kGroup = QStringLiteral("RetroGames");
const QString kKey = QStringLiteral("HeartsSound");
}

HeartsSound *HeartsSound::instance()
{
	static HeartsSound *sound = new HeartsSound; // never deleted, see header
	return sound;
}

HeartsSound::HeartsSound() : QObject(nullptr)
{
	mEnabled = Settings->valueFromGroup(kGroup, kKey, true).toBool();
	for (int i = 0; i < EffectCount; ++i) {
		mEffects[i] = new QSoundEffect(this);
		mEffects[i]->setSource(QUrl(QStringLiteral("qrc:/games/hearts/sounds/%1.wav").arg(QLatin1String(kFiles[i]))));
		mEffects[i]->setVolume(0.6);
	}
}

void HeartsSound::setEnabled(bool enabled)
{
	mEnabled = enabled;
	Settings->setValueToGroup(kGroup, kKey, enabled);
}

void HeartsSound::play(Effect effect)
{
	if (mEnabled && effect >= 0 && effect < EffectCount) mEffects[effect]->play();
}

} // namespace hearts
