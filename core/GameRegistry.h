/*******************************************************************************
 * core/GameRegistry.h                                                         *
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

// List of the games built into the plugin. Games register themselves with
// RETROGAMES_REGISTER_GAME(ModuleClass) in one of their .cpp files, so the
// core never has to know which games exist.

#pragma once

#include <QString>
#include <vector>

class GameModule;

class GameRegistry
{
public:
	static GameRegistry &instance();

	void add(GameModule *module);           // takes ownership
	const GameModule *find(const QString &id) const;
	std::vector<const GameModule *> modules() const; // sorted by name

private:
	GameRegistry() = default;
	std::vector<GameModule *> mModules;
};

template <class Module>
struct GameRegistrar
{
	GameRegistrar() { GameRegistry::instance().add(new Module); }
};

#define RETROGAMES_REGISTER_GAME(Module) \
	static GameRegistrar<Module> retroGamesRegistrar_##Module;
