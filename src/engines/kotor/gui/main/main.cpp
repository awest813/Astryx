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
 *  The KotOR main menu.
 */

#include "external/glm/gtc/matrix_transform.hpp"

#include "src/common/util.h"

#include "src/graphics/graphics.h"
#include "src/graphics/aurora/model.h"

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"
#include "src/engines/aurora/widget.h"
#include "src/engines/aurora/model.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/listbox.h"

#include "src/engines/kotorbase/module.h"

#include "src/engines/kotorbase/gui/guibackground.h"

#include "src/engines/kotor/version.h"

#include "src/engines/kotor/gui/saveload.h"

#include "src/engines/kotor/gui/loadscreen/loadscreen.h"

#include "src/engines/kotor/gui/main/main.h"
#include "src/engines/kotor/gui/main/movies.h"
#include "src/engines/kotor/gui/main/options.h"

#include "src/engines/kotor/gui/chargen/classselection.h"

namespace Engines {

namespace KotOR {

MainMenu::MainMenu(const Version &gameVersion, KotORBase::Module &module, ::Engines::Console *console) :
		KotORBase::GUI(console),
		_module(&module),
		_gameVersion(&gameVersion) {

	_module->loadTexturePack();

	load((_gameVersion->getPlatform() == Aurora::kPlatformXbox) ? "mainmenu" : "mainmenu16x12");

	if (Odyssey::WidgetListBox *lbModules = getListBox("LB_MODULES"))
		lbModules->setInvisible(true);

	addBackground(KotORBase::kBackgroundTypeMenu);

	startMainMusic();
	applyMenuLighting();

	_malakScene = std::make_unique<Graphics::Aurora::SubSceneQuad>();

	_malakModel.reset(loadModelObject("mainmenu"));

	if (_malakModel) {
		_malakModel->playAnimation("default", true, -1);
		_malakModel->setOrientation(1.0f, 0.0f, 0.0f, -90.0f);

		_malakScene->add(_malakModel.get());

		if (Odyssey::WidgetLabel *view = getLabel("LBL_3DVIEW"))
			view->setSubScene(_malakScene.get());
		// TODO: Possibly change this to perspective projection.
		glm::mat4 projection = glm::ortho(-2.0f, 2.0f, -0.2f, 2.6f, -3.0f, 3.0f);
		_malakScene->setProjectionMatrix(projection);

		_malakScene->setClearEnabled(false);
	}
}

MainMenu::~MainMenu() {
	stopMenuMusic();
	GfxMan.resetWorldLighting();
}

void MainMenu::applyMenuLighting() {
	// Dramatic Sith key/rim lighting for the 3D Darth Malak backdrop.
	GfxMan.setWorldLighting(true, 0.36f, 0.34f, 0.40f, 0.80f, 0.62f, 0.56f);
	GfxMan.setWorldLightDirection(-0.50f, -0.40f, 0.76f);
}

void MainMenu::updateButtonFocus(int index) {
	static const char * const kButtons[] = {
		"BTN_NEWGAME", "BTN_LOADGAME", "BTN_MOVIES", "BTN_OPTIONS", "BTN_EXIT"
	};
	static const int kCount = static_cast<int>(ARRAYSIZE(kButtons));

	_focusedButton = (index % kCount + kCount) % kCount;
	for (int i = 0; i < kCount; ++i) {
		if (Odyssey::WidgetButton *btn = getButton(kButtons[i]))
			btn->setHighlight(i == _focusedButton);
	}
}

void MainMenu::activateButtonByTag(const Common::UString &tag) {
	if (Widget *w = getWidget(tag))
		callbackActive(*w);
}

void MainMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	static const char * const kButtons[] = {
		"BTN_NEWGAME", "BTN_LOADGAME", "BTN_MOVIES", "BTN_OPTIONS", "BTN_EXIT"
	};

	switch (key) {
		case Events::kKeyUp:
		case Events::kKeyW:
			::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
			updateButtonFocus(_focusedButton - 1);
			break;
		case Events::kKeyDown:
		case Events::kKeyS:
			::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
			updateButtonFocus(_focusedButton + 1);
			break;
		case Events::kKeyReturn:
		case Events::kKeySpace:
			::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
			activateButtonByTag(kButtons[_focusedButton]);
			break;
		default:
			break;
	}
}

void MainMenu::createClassSelection() {
	hide();
	LoadScreen loadScreen("chargen", _console);
	loadScreen.show();
	loadScreen.setLoadingProgress(20);

	try {
		// Load the texture pack, needed for the character generator
		_module->loadTexturePack();
		loadScreen.setLoadingProgress(65);

		// Create the class selection menu
		_classSelection = std::make_unique<ClassSelectionMenu>(_module, _console);
		loadScreen.setLoadingProgress(100);
	} catch (...) {
		loadScreen.hide();
		show();
		throw;
	}

	loadScreen.hide();
	show();
}

void MainMenu::createMovies() {
	if (_movies)
		return;

	// Create the movies menu
	_movies = std::make_unique<MoviesMenu>(_console);
}

void MainMenu::createOptions() {
	if (_options)
		return;

	// Create the options menu
	_options = std::make_unique<OptionsMenu>(*_gameVersion, _console);

}

void MainMenu::createLoadGame() {
	if (_loadGame)
		return;

	// Create the load game menu
	_loadGame = std::make_unique<SaveLoadMenu>(*_module, _console);
}

void MainMenu::startMainMusic() {
	stopMenuMusic();
	_menuMusic = playSound("mus_theme_cult", Sound::kSoundTypeMusic, true);
}

void MainMenu::startCharGenMusic() {
	stopMenuMusic();
	_menuMusic = playSound("mus_theme_rep", Sound::kSoundTypeMusic, true);
}

void MainMenu::stopMenuMusic() {
	SoundMan.stopChannel(_menuMusic);
}

void MainMenu::initWidget(Widget &widget) {
	// BioWare logo, the original game doesn't display it.
	if (widget.getTag() == "LBL_BW") {
		widget.setInvisible(true);
		return;
	}

	// LucasArts logo, the original game doesn't display it.
	if (widget.getTag() == "LBL_LUCAS") {
		widget.setInvisible(true);
		return;
	}

	// Warp button? O_o
	if ((widget.getTag() == "BTN_WARP") || (widget.getTag() == "LBL_WARP")) {
		widget.setInvisible(true);
		return;
	}

	// "Y" label
	if (widget.getTag() == "LBL_Y") {
		widget.setInvisible(true);
		return;
	}

	// New downloadable content is available, bluhbluh.
	if (widget.getTag() == "LBL_NEWCONTENT") {
		widget.setInvisible(true);
		return;
	}

	// New game button. Forcibly move it to the front, for the Xbox version
	if (widget.getTag() == "BTN_NEWGAME") {
		float x, y, z;
		widget.getPosition(x, y, z);

		widget.setPosition(x, y, z - 10.0f);
	}
}

void MainMenu::callbackActive(Widget &widget) {

	if (widget.getTag() == "BTN_NEWGAME") {
		createClassSelection();

		// Stop the currently running main music
		stopMenuMusic();

		// Start the charGen music
		startCharGenMusic();
		if (sub(*_classSelection) == 2) {
			_returnCode = 2;
			stopMenuMusic();
			
			// Chargen locked the frame on exit (Game::mainMenu() unlocks it
			// once we return). Videos only advance while frames are rendered,
			// so release the lock while the opening movies play.
			GfxMan.unlockFrame();
			_module->signalEncounter("end_opening");
			GfxMan.lockFrame();
			return;
		}

		// If we return from the chargen we stop the music and play the main music
		stopMenuMusic();
		startMainMusic();

		return;
	}

	if (widget.getTag() == "BTN_LOADGAME") {
		createLoadGame();

		if (sub(*_loadGame) == 2) {
			_returnCode = 2;
			stopMenuMusic();
		}

		return;
	}

	if (widget.getTag() == "BTN_MOVIES") {
		createMovies();

		stopMenuMusic();
		sub(*_movies);
		startMainMusic();
		applyMenuLighting();
		return;
	}

	if (widget.getTag() == "BTN_OPTIONS") {
		createOptions();

		sub(*_options);
		applyMenuLighting();
		return;
	}

	if (widget.getTag() == "BTN_EXIT") {
		EventMan.requestQuit();

		_returnCode = 1;
		return;
	}
}

} // End of namespace KotOR

} // End of namespace Engines
