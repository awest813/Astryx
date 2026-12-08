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
 *  The ingame options menu.
 */

#include "menu_opt.h"

#include "src/engines/aurora/widget.h"

#include "src/engines/kotor/gui/saveload.h"
#include "src/engines/kotor/gui/options/gameplay.h"
#include "src/engines/kotor/gui/options/feedback.h"
#include "src/engines/kotor/gui/options/autopause.h"
#include "src/engines/kotor/gui/options/graphics.h"
#include "src/engines/kotor/gui/options/sound.h"

namespace Engines {

namespace KotOR {

MenuOptions::MenuOptions(::Engines::Console *console) :
		KotORBase::GUI(console),
		_selectedItem(0) {

	load("optionsingame");

	_gameplay  = std::make_unique<OptionsGameplayMenu>(_console);
	_feedback  = std::make_unique<OptionsFeedbackMenu>(_console);
	_autopause = std::make_unique<OptionsAutoPauseMenu>(_console);
	_graphics  = std::make_unique<OptionsGraphicsMenu>(_console);
	_sound     = std::make_unique<OptionsSoundMenu>(_console);
}

MenuOptions::~MenuOptions() {
}

uint8_t MenuOptions::pollSelectedItem() {
	uint8_t result = _selectedItem;
	_selectedItem = 0;
	return result;
}

void MenuOptions::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_GAMEPLAY") {
		sub(*_gameplay);
		return;
	}

	if (tag == "BTN_FEEDBACK") {
		sub(*_feedback);
		return;
	}

	if (tag == "BTN_AUTOPAUSE") {
		sub(*_autopause);
		return;
	}

	if (tag == "BTN_GRAPHICS") {
		sub(*_graphics);
		return;
	}

	if (tag == "BTN_SOUND") {
		sub(*_sound);
		return;
	}

	if (tag == "BTN_LOADGAME") {
		_selectedItem = kOptionsItemLoadGame;
		return;
	}

	if (tag == "BTN_SAVEGAME") {
		_selectedItem = kOptionsItemSaveGame;
		return;
	}

	if (tag == "BTN_QUIT") {
		_selectedItem = kOptionsItemExitGame;
		return;
	}

	if (tag == "BTN_EXIT") {
		_returnCode = 1;
		return;
	}
}

} // End of namespace KotOR

} // End of namespace Engines
