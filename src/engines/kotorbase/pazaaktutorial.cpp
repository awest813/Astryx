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

#include "src/engines/kotorbase/pazaaktutorial.h"

namespace Engines {

namespace KotORBase {

static const std::vector<uint32_t> kHelpSetup     = { 0x96E3, 0x96E4, 0x96E5 };
static const std::vector<uint32_t> kHelpGameStart = { 0x96E7, 0x96E8 };
static const std::vector<uint32_t> kHelpHand      = { 0x96EA, 0x96EB, kPazaakHelpHandEnd, 0x96F3, kPazaakHelpFlipEnd };
static const std::vector<uint32_t> kHelpStand     = { 0x96ED, 0x96EE, 0x96EF };

void PazaakTutorial::setEnabled(bool enabled) {
	_enabled = enabled;
}

uint32_t PazaakTutorial::begin(const std::vector<uint32_t> &strRefs) {
	_queue.clear();
	if (!_enabled || strRefs.empty())
		return 0;

	_queue.assign(strRefs.begin() + 1, strRefs.end());
	return strRefs.front();
}

uint32_t PazaakTutorial::beginSetup() {
	return begin(kHelpSetup);
}

uint32_t PazaakTutorial::beginGame() {
	if (!_enabled || _gameShown)
		return 0;

	_gameShown = true;
	return begin(kHelpGameStart);
}

uint32_t PazaakTutorial::beginDrawnCard() {
	if (!_enabled || _drawnCardShown)
		return 0;

	_drawnCardShown = true;
	return begin({ kPazaakHelpDrawnCard });
}

uint32_t PazaakTutorial::beginEnemyTurn() {
	if (!_enabled || _enemyTurnShown)
		return 0;

	_enemyTurnShown = true;
	return begin({ kPazaakHelpEnemyTurn });
}

uint32_t PazaakTutorial::beginTotal(int total) {
	if (!_enabled)
		return 0;

	if (total > 20)
		return begin({ kPazaakHelpBust });

	if ((total == 20) && !_twentyShown) {
		_twentyShown = true;
		return begin({ kPazaakHelpTwenty });
	}

	return 0;
}

uint32_t PazaakTutorial::beginStandLow() {
	return begin({ kPazaakHelpStandLow });
}

uint32_t PazaakTutorial::beginContinueHigh() {
	return begin({ kPazaakHelpContinueHigh });
}

uint32_t PazaakTutorial::beginPlaySideLow() {
	return begin({ kPazaakHelpPlaySideLow });
}

uint32_t PazaakTutorial::beginNextSet() {
	return begin({ kPazaakHelpNextSet });
}

uint32_t PazaakTutorial::beginMatchOver() {
	return begin({ kPazaakHelpMatchOver });
}

PazaakTutorial::Action PazaakTutorial::helpClosed(uint32_t strRef, uint32_t &next) {
	Action action = kActionNone;

	switch (strRef) {
		case kPazaakHelpDrawnCard:
			_queue.insert(_queue.end(), kHelpHand.begin(), kHelpHand.end());
			break;

		case kPazaakHelpHandEnd:
		case kPazaakHelpFlipEnd:
			// Both end the hand help, which shows both: the stand help follows once.
			if (!_standHelpQueued) {
				_standHelpQueued = true;
				_queue.insert(_queue.end(), kHelpStand.begin(), kHelpStand.end());
			}
			break;

		case kPazaakHelpStandLow:
		case kPazaakHelpContinueHigh:
			action = kActionStand;
			break;

		case kPazaakHelpPlaySideLow:
			action = kActionPlaySide;
			break;

		case kPazaakHelpMatchOver:
			action = kActionEndGame;
			break;

		default:
			break;
	}

	next = 0;
	if (!_queue.empty()) {
		next = _queue.front();
		_queue.pop_front();
	}

	return action;
}

} // End of namespace KotORBase

} // End of namespace Engines
