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
 *  The end credits of Star Wars: Knights of the Old Republic.
 */

#include "src/common/util.h"
#include "src/common/error.h"

#include "src/aurora/talkman.h"
#include "src/aurora/2dareg.h"
#include "src/aurora/2dafile.h"

#include "src/graphics/windowman.h"
#include "src/graphics/font.h"

#include "src/graphics/aurora/fontman.h"
#include "src/graphics/aurora/text.h"
#include "src/graphics/aurora/guiquad.h"

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"

#include "src/engines/odyssey/widget.h"

#include "src/engines/kotor/gui/ingame/credits.h"

namespace Engines {

namespace KotOR {

static const char * const kCreditsMusic = "credits";
static const char * const kCreditsFont  = "fnt_d16x16";

CreditsMenu::CreditsMenu(bool transparentBackground, Console *console) : KotORBase::GUI(console) {
	try {
		load("credits");
	} catch (...) {
		Common::exceptionDispatcherWarning("No credits GUI");
	}

	const float screenWidth  = WindowMan.getWindowWidth();
	const float screenHeight = WindowMan.getWindowHeight();

	// The text goes where the GUI's list is, else in the middle of the screen
	_width  = MIN(640.0f, screenWidth);
	_height = MIN(480.0f, screenHeight);
	_x = -_width  / 2.0f;
	_y = -_height / 2.0f;

	if (Odyssey::Widget *list = dynamic_cast<Odyssey::Widget *>(getWidget("LB_CREDITS"))) {
		float z;
		list->getPosition(_x, _y, z);
		_width  = list->getWidth();
		_height = list->getHeight();

		list->setInvisible(true);
	}

	if (!transparentBackground) {
		_black = std::make_unique<Graphics::Aurora::GUIQuad>("", -screenWidth / 2.0f, -screenHeight / 2.0f,
		                                                     screenWidth / 2.0f, screenHeight / 2.0f);
		_black->setColor(0.0f, 0.0f, 0.0f, 1.0f);
		// Behind the GUI's own widgets
		_black->setPosition(-screenWidth / 2.0f, -screenHeight / 2.0f, 10000.0f);
	}

	std::vector<uint32_t> strRefs;
	try {
		strRefs = KotORBase::getCreditsSections(TwoDAReg.get2DA("credits"));
	} catch (...) {
		Common::exceptionDispatcherWarning("No credits.2da");
	}

	for (uint32_t strRef : strRefs)
		_sections.push_back(TalkMan.getString(strRef));

	_lines = KotORBase::getCreditsScrollLines(_sections);

	Graphics::Aurora::FontHandle font = FontMan.get(kCreditsFont);

	const float lineHeight = font.getFont().getHeight() + font.getFont().getLineSpacing();
	_visibleLines = MAX<size_t>(1, static_cast<size_t>(_height / MAX(lineHeight, 1.0f)));

	_text = std::make_unique<Graphics::Aurora::Text>(font, _width, _height, "",
	                                                 1.0f, 1.0f, 1.0f, 0.0f,
	                                                 Graphics::Aurora::kHAlignCenter, Graphics::Aurora::kVAlignMiddle);
	_text->disableColorTokens(true);
	_text->setPosition(_x, _y);

	_sequence.start(_sections.size(), _lines.size(), _visibleLines, _height);
}

CreditsMenu::~CreditsMenu() {
	hide();
}

void CreditsMenu::show() {
	if (_black)
		_black->show();

	KotORBase::GUI::show();

	if (!_musicStarted) {
		_musicStarted = true;
		_music = ::Engines::playSound(kCreditsMusic, Sound::kSoundTypeMusic);
	}

	_lastTime = EventMan.getTimestamp();

	updateText();
	_text->show();
}

void CreditsMenu::hide() {
	if (_text)
		_text->hide();

	KotORBase::GUI::hide();

	if (_black)
		_black->hide();

	SoundMan.stopChannel(_music);
}

void CreditsMenu::end() {
	_sequence.finish();
	_returnCode = 1;
}

void CreditsMenu::mouseUp() {
	KotORBase::GUI::mouseUp();
	end();
}

void CreditsMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if ((type == Events::kEventKeyDown) &&
	    ((key == Events::kKeyEscape) || (key == Events::kKeyReturn) || (key == Events::kKeySpace)))
		end();
}

void CreditsMenu::callbackRun() {
	const uint32_t now = EventMan.getTimestamp();
	const float delta = (now - _lastTime) / 1000.0f;
	_lastTime = now;

	_sequence.update(delta, SoundMan.isPlaying(_music));

	if (_sequence.isDone()) {
		end();
		return;
	}

	updateText();
}

void CreditsMenu::updateText() {
	if (!_text)
		return;

	if (_sequence.getMode() == KotORBase::CreditsSequence::kModeFade) {
		const size_t section = _sequence.getSection();
		const Common::UString &text = (section < _sections.size()) ? _sections[section] : "";

		if (_text->get() != text) {
			_text->setText(text);
			_text->setVerticalAlign(Graphics::Aurora::kVAlignMiddle);
		}

		_text->setColor(1.0f, 1.0f, 1.0f, CLIP(_sequence.getAlpha(), 0.0f, 1.0f));
		return;
	}

	// The scroll: the lines that fit, from the top
	Common::UString text;
	const size_t first = _sequence.getScroll();
	for (size_t i = first; (i < _lines.size()) && (i < first + _visibleLines); i++) {
		if (i > first)
			text += "\n";
		text += _lines[i];
	}

	if (_text->get() != text) {
		_text->setText(text);
		_text->setVerticalAlign(Graphics::Aurora::kVAlignTop);
	}

	_text->setColor(1.0f, 1.0f, 1.0f, 1.0f);
}

} // End of namespace KotOR

} // End of namespace Engines
