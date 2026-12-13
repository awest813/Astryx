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
 *  The menu for modifying the name of the character.
 */

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"
#include "src/engines/odyssey/label.h"

#include "src/engines/kotorbase/gui/chargeninfo.h"

#include "src/engines/kotor/gui/chargen/chargenname.h"

namespace Engines {

namespace KotOR {

CharacterGenerationNameMenu::CharacterGenerationNameMenu(KotORBase::CharacterGenerationInfo &info,
                                                         Console *console) :
		CharacterGenerationBaseMenu(info, console),
		_humanFirst((info.getGender() == KotORBase::kGenderMale) ? "humanm" : "humanf"),
		_humanLast("humanl"),
		_name(_info.getName()) {

	load("name");

	addBackground(KotORBase::kBackgroundTypeMenu);

	_nameLabel = getLabel("NAME_BOX_EDIT");
	setWidgetText("NAME_BOX_EDIT", _info.getName() + "_");

	EventMan.enableTextInput(true);
	EventMan.enableKeyRepeat(true);
}

void CharacterGenerationNameMenu::callbackActive(Widget &widget) {
	if (widget.getTag() == "BTN_RANDOM") {
		_name = _humanFirst.generateRandomName(8) + " " + _humanLast.generateRandomName(8);
		setWidgetText("NAME_BOX_EDIT", _name + "_");
		_info.setName(_name);
		::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
		return;
	}

	if (widget.getTag() == "BTN_BACK") {
		_returnCode = 1;
		EventMan.enableTextInput(false);
		EventMan.enableKeyRepeat(false);
		return;
	}

	if (widget.getTag() == "END_BTN") {
		Common::UString trimmed = _name;
		trimmed.trim();
		if (trimmed.empty()) {
			::Engines::playSound("gui_actusebad", Sound::kSoundTypeSFX);
			return;
		}
		_name = trimmed;
		_info.setName(_name);
		::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
		_returnCode = 1;
		accept();
		EventMan.enableTextInput(false);
		EventMan.enableKeyRepeat(false);
		return;
	}
}

void CharacterGenerationNameMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	if (key == Events::kKeyBackspace) {
		if (!_name.empty()) {
			_name.erase(--_name.end());
			setWidgetText("NAME_BOX_EDIT", _name + "_");
			_info.setName(_name);
		}
	} else if (key == Events::kKeyReturn) {
		if (Widget *w = getWidget("END_BTN", false))
			callbackActive(*w);
	} else if (key == Events::kKeyEscape) {
		if (Widget *w = getWidget("BTN_BACK", false))
			callbackActive(*w);
	}
}

void CharacterGenerationNameMenu::callbackTextInput(const Common::UString &text) {
	// The name should not be longer than 18 letters (according to the original game).
	if (_name.size() >= 18) {
		return;
	}

	_name += text;
	while (_name.size() > 18)
		_name.erase(--_name.end());
	_info.setName(_name);
	setWidgetText("NAME_BOX_EDIT", _name + "_");
}

} // End of namespace KotOR

} // End of namespace Engines
