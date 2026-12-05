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

#ifndef ENGINES_KOTOR_GUI_INGAME_CREDITS_H
#define ENGINES_KOTOR_GUI_INGAME_CREDITS_H

#include <memory>
#include <vector>

#include "src/sound/types.h"

#include "src/engines/kotorbase/creditssequence.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Graphics {
	namespace Aurora {
		class Text;
		class GUIQuad;
	}
}

namespace Engines {

namespace KotOR {

/** The credits GUI: credits.2da's sections fade in and out, the last
 *  scrolls over the credits music. A click or a key ends it. */
class CreditsMenu : public KotORBase::GUI {
public:
	CreditsMenu(bool transparentBackground, Console *console = nullptr);
	~CreditsMenu();

	void show() override;
	void hide() override;

protected:
	void mouseUp() override;
	void callbackRun() override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;

private:
	KotORBase::CreditsSequence _sequence;

	std::vector<Common::UString> _sections; ///< The text of each section.
	std::vector<Common::UString> _lines;    ///< The scrolling text, a line each.
	size_t _visibleLines { 1 };

	float _x { 0.0f }, _y { 0.0f }, _width { 0.0f }, _height { 0.0f };

	std::unique_ptr<Graphics::Aurora::Text> _text;
	std::unique_ptr<Graphics::Aurora::GUIQuad> _black;

	Sound::ChannelHandle _music;
	bool _musicStarted { false };

	uint32_t _lastTime { 0 };

	void end();
	void updateText();
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_CREDITS_H
