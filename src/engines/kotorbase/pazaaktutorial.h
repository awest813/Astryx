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
 *  The help PlayPazaak's bShowTutorial shows in KotOR.
 */

#ifndef ENGINES_KOTORBASE_PAZAAKTUTORIAL_H
#define ENGINES_KOTORBASE_PAZAAKTUTORIAL_H

#include <deque>
#include <vector>

#include "src/common/types.h"

namespace Engines {

namespace KotORBase {

/** TLK strings of the Pazaak tutorial (as KotOR.js has them). */
static const uint32_t kPazaakHelpDrawnCard     = 0x96E9;
static const uint32_t kPazaakHelpHandEnd       = 0x96EC;
static const uint32_t kPazaakHelpFlipEnd       = 0x96F4;
static const uint32_t kPazaakHelpStandLow      = 0x96F0;
static const uint32_t kPazaakHelpContinueHigh  = 0x96F1;
static const uint32_t kPazaakHelpPlaySideLow   = 0x96F2;
static const uint32_t kPazaakHelpEnemyTurn     = 0x96F5;
static const uint32_t kPazaakHelpTwenty        = 0x96F6;
static const uint32_t kPazaakHelpBust          = 0x96F7;
static const uint32_t kPazaakHelpNextSet       = 0x96F8;
static const uint32_t kPazaakHelpMatchOver     = 0x96F9;

/** The tutorial's warnings: below these the player is asked first. */
static const int kPazaakTutorialStandBelow    = 14;
static const int kPazaakTutorialContinueAbove = 15;
static const int kPazaakTutorialPlaySideBelow = 13;

/** KotOR.js' PazaakTutorialDriver: each begin*() returns the first help
 *  message to show (0 for none); closing one with helpClosed() may queue
 *  more and tells what the closed warning asked for. */
class PazaakTutorial {
public:
	enum Action {
		kActionNone,
		kActionStand,    ///< A stand/continue warning was read: the player stands.
		kActionPlaySide, ///< The low total warning was read: play the card.
		kActionEndGame   ///< The match over help was read.
	};

	void setEnabled(bool enabled);
	bool isEnabled() const { return _enabled; }

	uint32_t beginSetup();
	uint32_t beginGame();          ///< Once.
	uint32_t beginDrawnCard();     ///< After the player's first draw, once.
	uint32_t beginEnemyTurn();     ///< Once.
	/** After a later draw: a bust, or 20 (once). */
	uint32_t beginTotal(int total);
	uint32_t beginStandLow();
	uint32_t beginContinueHigh();
	uint32_t beginPlaySideLow();
	uint32_t beginNextSet();
	uint32_t beginMatchOver();

	/** The message @p strRef was closed: what it asks for, and the next one in @p next. */
	Action helpClosed(uint32_t strRef, uint32_t &next);

private:
	bool _enabled { false };

	bool _gameShown { false };
	bool _drawnCardShown { false };
	bool _enemyTurnShown { false };
	bool _twentyShown { false };
	bool _standHelpQueued { false };

	std::deque<uint32_t> _queue;

	uint32_t begin(const std::vector<uint32_t> &strRefs);
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_PAZAAKTUTORIAL_H
