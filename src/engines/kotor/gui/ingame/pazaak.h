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
 *  The Pazaak game table of Star Wars: Knights of the Old Republic.
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_PAZAAK_H
#define ENGINES_KOTOR_GUI_INGAME_PAZAAK_H

#include "src/engines/kotorbase/pazaak.h"
#include "src/engines/kotorbase/pazaaktutorial.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotOR {

/** Show the tutorial's help, starting with @p strRef (0: none), one message
 *  box after another. Returns what the last warning read asks for. */
KotORBase::PazaakTutorial::Action showPazaakHelp(KotORBase::PazaakTutorial &tutorial,
		uint32_t strRef, Console *console = nullptr);

/** The pazaakgame GUI. run() returns kReturnCodeSetOver when a set is over
 *  (the caller reports it and deals the next), kReturnCodeForfeit if the
 *  player gives up. */
class PazaakGUI : public KotORBase::GUI {
public:
	static const uint32_t kReturnCodeSetOver = 1;
	static const uint32_t kReturnCodeForfeit = 2;

	PazaakGUI(KotORBase::PazaakGame &game, const Common::UString &playerName,
	          const Common::UString &opponentName, Console *console = nullptr);

	/** With the tutorial's help and warnings. */
	void setTutorial(KotORBase::PazaakTutorial *tutorial);

	void show() override;

	/** Show the game's current state and play its sounds. */
	void update();

protected:
	void callbackRun() override;
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;

private:
	KotORBase::PazaakGame &_game;
	KotORBase::PazaakTutorial *_tutorial { nullptr };

	int _drawsSeen { 0 }; ///< The player's draws the tutorial has seen.

	uint32_t _lastTime { 0 }; ///< When the opponent's turn last moved on.

	/** Plus/minus hand cards the player turned to minus. */
	bool _negative[KotORBase::PazaakGame::kHandSize] {};

	void refresh();
	void setShown(const Common::UString &tag, bool shown);
	void setFill(const Common::UString &tag, const Common::UString &fill);
	void playSounds();
	/** A set over: hand back to the caller to report it. */
	void checkSetOver();

	/** Show the tutorial's help for what just happened. */
	void checkTutorial();
	/** Show help; play pauses while it's up. */
	KotORBase::PazaakTutorial::Action showHelp(uint32_t strRef);
	/** A tutorial warning before the player's choice: true if it was shown,
	 *  and what it asks for in @p action. */
	bool warn(uint32_t (KotORBase::PazaakTutorial::*begin)(), KotORBase::PazaakTutorial::Action &action);
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_PAZAAK_H
