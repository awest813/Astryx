/* xoreos - A reimplementation of BioWare's Aurora engine
 *
 * xoreos is the legal property of its developers, whose names
 * can be found in the AUTHORS file distributed with this source
 * distribution.
 *
 * xoreos is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 3
 * of the License, or (at your option) any later version.
 *
 * xoreos is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with xoreos. If not, see <http://www.gnu.org/licenses/>.
 */

/** @file
 *  The context handling the gameplay in Star Wars: Knights of the Old Republic.
 */

#include <cassert>

#include <algorithm>

#include "src/common/filepath.h"
#include "src/common/filelist.h"
#include "src/common/configman.h"
#include "src/common/util.h"

#include "src/graphics/graphics.h"

#include "src/events/events.h"

#include "src/sound/sound.h"

#include "src/engines/aurora/util.h"

#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/levelup.h"
#include "src/engines/kotorbase/store.h"
#include "src/engines/kotorbase/objectcontainer.h"

#include "src/engines/kotor/game.h"
#include "src/engines/kotor/kotor.h"
#include "src/engines/kotor/console.h"
#include "src/engines/kotor/module.h"

#include <cstdlib>
#include <sstream>
#include <string>

#include "src/engines/kotor/gui/main/main.h"
#include "src/engines/kotor/gui/chargen/chargeninfo.h"
#include "src/engines/kotor/savedgame.h"

#include "src/engines/kotor/script/functions.h"
#include "src/engines/kotor/gui/ingame/levelup.h"
#include "src/engines/kotor/gui/ingame/store.h"

namespace Engines {

namespace KotOR {

Game::Game(KotOREngine &engine, Engines::Console &console, const Version &gameVersion) :
		KotORBase::Game(console),
		_engine(&engine),
		_gameVersion(&gameVersion) {

	_functions = std::make_unique<Functions>(*this);
	collectModules();
}

Game::~Game() {
}

KotORBase::Functions &Game::getFunctions() {
	return *_functions;
}

void Game::run() {
	_module = std::make_unique<Module>(*this, *_console);

	// Automated screenshot tour: ASTRYX_SCREENSHOT_TOUR="mod1=out1.bmp;mod2=out2.bmp"
	if (const char *tourEnv = std::getenv("ASTRYX_SCREENSHOT_TOUR")) {
		const std::string spec(tourEnv);
		if (spec.find('=') != std::string::npos) {
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);

			std::istringstream ss(spec);
			std::string item;
			while (std::getline(ss, item, ';') && !EventMan.quitRequested()) {
				const size_t eq = item.find('=');
				if (eq == std::string::npos || eq == 0 || eq + 1 >= item.size())
					continue;
				const Common::UString modName(item.substr(0, eq));
				const Common::UString outPath(item.substr(eq + 1));
				try {
					_module->load(modName);
					if (!_module->isLoaded())
						continue;
					_module->enter();
					for (int f = 0; f < 30 && !EventMan.quitRequested(); ++f) {
						Events::Event ev;
						while (EventMan.pollEvent(ev))
							_module->addEvent(ev);
						_module->processEventQueue();
						EventMan.delay(25);
					}
					GfxMan.takeScreenshotToFile(outPath);
					for (int f = 0; f < 10 && !EventMan.quitRequested(); ++f) {
						Events::Event ev;
						while (EventMan.pollEvent(ev)) {}
						EventMan.delay(30);
					}
					_module->leave();
					_module->clear();
				} catch (Common::Exception &e) {
					warning("Screenshot tour failed for \"%s\": %s", modName.c_str(), e.what());
					_module->clear();
				}
			}

			_module.reset();
			EventMan.requestQuit();
			return;
		}
	}

	while (!EventMan.quitRequested()) {
		mainMenu();
		runModule();
	}

	_module.reset();
}

void Game::loadGame(const Common::UString &slot) {
	try {
		std::unique_ptr<SavedGame> save = std::make_unique<SavedGame>(slot, true);
		_module->loadSavedGame(save.get());
	} catch (Common::Exception &e) {
		warning("Failed to load saved game \"%s\": %s", slot.c_str(), e.what());
	}
}

void Game::runModule() {
	if (EventMan.quitRequested() || !_module->isLoaded()) {
		_module->clear();
		return;
	}

	_module->enter();
	EventMan.enableKeyRepeat(true);

	while (!EventMan.quitRequested() && _module->isRunning()) {
		Events::Event event;
		while (EventMan.pollEvent(event))
			_module->addEvent(event);

		_module->processEventQueue();
		EventMan.delay(10);
	}

	// Credits started just before the game ended (EndGame) still roll.
	_module->processCreditSequence();

	EventMan.enableKeyRepeat(false);
	_module->leave();

	_module->clear();
}

void Game::mainMenu() {
	EventMan.flushEvents();

	MainMenu menu(*_gameVersion, *_module, _console);

	_console->disableCommand("loadmodule", "not available in the main menu");
	_console->disableCommand("exitmodule", "not available in the main menu");

	menu.show();
	int ret = menu.run();
	if (ret == 2)
		GfxMan.unlockFrame();
	menu.hide();

	_console->enableCommand("loadmodule");
	_console->enableCommand("exitmodule");
}

const Common::UString &Game::getDefaultMenuMusic() const {
	static Common::UString music("mus_theme_cult");
	return music;
}

void Game::collectModules() {
	_modules.clear();

	Common::UString moduleDir = ConfigMan.getString("KOTOR_moduleDir");
	if (moduleDir.empty())
		return;

	Common::FileList mods;
	mods.addDirectory(moduleDir);

	for (Common::FileList::const_iterator m = mods.begin(); m != mods.end(); ++m) {
		Common::UString file = m->toLower();
		if (!file.endsWith("_s.rim"))
			continue;

		file = Common::FilePath::getStem(file);
		file.truncate(file.size() - Common::UString("_s").size());

		_modules.push_back(file);
	}

	std::sort(_modules.begin(), _modules.end(), Common::UString::iless());
}

bool Game::hasModule(const Common::UString &module) const {
	auto found = std::find_if(_modules.begin(), _modules.end(), [&](const Common::UString &x) {
		return x.equalsIgnoreCase(module);
	});

	return found != _modules.end();
}

void Game::showLevelUpGUI(KotORBase::Creature *target) {
	KotORBase::Creature *creature = target ? target : static_cast<Module *>(_module.get())->getPC();
	if (!creature)
		return;

	Module *mod = static_cast<Module *>(_module.get());
	const bool forced = mod && mod->consumeForceNextLevelUp();
	if (!forced && !KotORBase::canLevelUp(*creature)) {
		status("ShowLevelUpGUI: insufficient XP (%d / %d required)",
		       creature->getCurrentXP(), KotORBase::levelUpThreshold(creature->getHitDice()));
		return;
	}

	if (ConfigMan.getBool("autolevelup")) {
		KotORBase::autoLevelUp(*creature);
		return;
	}

	LevelUpGUI gui(*_module, *creature, _console, forced);
	gui.show();
	gui.run();
	gui.hide();
}

void Game::openStoreGUI(const Common::UString &tag) {
	KotORBase::Area *area = _module->getCurrentArea();
	if (!area) {
		warning("Game::openStoreGUI(%s): Current area is null", tag.c_str());
		return;
	}

	KotORBase::Object *obj = area->getObjectByTag(tag);
	KotORBase::Store *store = KotORBase::ObjectContainer::toStore(obj);

	if (!store) {
		warning("Game::openStoreGUI(%s): Store not found", tag.c_str());
		return;
	}

	StoreGUI gui(*_module, *store, _console);
	gui.show();
	gui.run();
	gui.hide();
}

} // End of namespace KotOR

} // End of namespace Engines
