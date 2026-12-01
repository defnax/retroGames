/*******************************************************************************
 * games/poker/PokerSound.cpp                                                  *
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

#include "PokerSound.h"

#include "core/GameSettings.h"

#include <QSoundEffect>
#include <QUrl>

namespace poker {

namespace {
const char *const kFiles[PokerSound::EffectCount] = {
	"deal", "check", "chips", "raise", "fold", "allin", "card", "turn", "win", "lose"
};
const QString kKey = QStringLiteral("PokerSound");
}

PokerSound *PokerSound::instance()
{
	static PokerSound *sound = new PokerSound; // never deleted, see header
	return sound;
}

PokerSound::PokerSound() : QObject(nullptr)
{
	for (int i = 0; i < EffectCount; ++i) {
		mEffects[i] = new QSoundEffect(this);
		mEffects[i]->setSource(QUrl(QStringLiteral("qrc:/games/poker/sounds/%1.wav").arg(QLatin1String(kFiles[i]))));
		mEffects[i]->setVolume(0.6);
	}
}

bool PokerSound::enabled() const
{
	return GameSettings::sound(kKey);
}

void PokerSound::setEnabled(bool enabled)
{
	GameSettings::setSound(kKey, enabled);
}

void PokerSound::play(Effect effect)
{
	if (enabled() && effect >= 0 && effect < EffectCount) mEffects[effect]->play();
}

} // namespace poker
