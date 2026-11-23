/*******************************************************************************
 * core/GameRegistry.cpp                                                       *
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

#include "core/GameRegistry.h"
#include "core/GameModule.h"

#include <algorithm>

GameRegistry &GameRegistry::instance()
{
	// Constructed on first use: registrars run during static initialisation,
	// in no particular order relative to this file.
	static GameRegistry registry;
	return registry;
}

void GameRegistry::add(GameModule *module)
{
	if (!module || find(module->id())) { delete module; return; }
	mModules.push_back(module);
}

const GameModule *GameRegistry::find(const QString &id) const
{
	for (const GameModule *m : mModules)
		if (m->id() == id) return m;
	return nullptr;
}

std::vector<const GameModule *> GameRegistry::modules() const
{
	std::vector<const GameModule *> out(mModules.begin(), mModules.end());
	std::sort(out.begin(), out.end(), [](const GameModule *a, const GameModule *b) {
		return a->name().localeAwareCompare(b->name()) < 0;
	});
	return out;
}
