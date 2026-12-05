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
 *  The pazaak side deck setup and wager menus.
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_PAZAAKSETUP_H
#define ENGINES_KOTOR_GUI_INGAME_PAZAAKSETUP_H

#include "src/engines/kotorbase/pazaakcollection.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotOR {

/** The pazaaksetup GUI: the cards owned in three rows of six, the side deck
 *  below. A click on a card moves it into the side deck, a click on a side
 *  deck card puts it back. run() returns kReturnCodeStart once the full side
 *  deck is confirmed, kReturnCodeQuit if the player quits. */
class PazaakSetupMenu : public KotORBase::GUI {
public:
	static const uint32_t kReturnCodeStart = 1;
	static const uint32_t kReturnCodeQuit  = 2;

	PazaakSetupMenu(KotORBase::PazaakCollection &cards, Console *console = nullptr);

	void show() override;

protected:
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;

private:
	KotORBase::PazaakCollection &_cards;

	/** Cards shown even when none are left: those owned when the menu opened. */
	bool _known[KotORBase::kPazaakCardCount] {};

	void refresh();
	void setShown(const Common::UString &tag, bool shown);
	bool confirm(uint32_t strRef);
};

/** The pazaakwager GUI. run() returns kReturnCodeWager with getWager() set,
 *  or kReturnCodeQuit. */
class PazaakWagerMenu : public KotORBase::GUI {
public:
	static const uint32_t kReturnCodeWager = 1;
	static const uint32_t kReturnCodeQuit  = 2;

	PazaakWagerMenu(uint32_t maxWager, uint32_t gold, Console *console = nullptr);

	uint32_t getWager() const { return _wager; }

protected:
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;

private:
	uint32_t _maxWager;
	uint32_t _wager;

	void step(int step);
	void quit();
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_PAZAAKSETUP_H
