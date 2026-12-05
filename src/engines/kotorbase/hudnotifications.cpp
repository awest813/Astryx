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
 *  The HUD's notification icons in KotOR (credits, items, XP, journal, alignment).
 */

#include "src/engines/kotorbase/hudnotifications.h"

namespace Engines {

namespace KotORBase {

static const char * const kHUDIconTags[kHUDIconCount] = {
	"LBL_ITEMLOST", "LBL_ITEMRCVD", "LBL_CASH", "LBL_JOURNAL",
	"LBL_LIGHTSHIFT", "LBL_DARKSHIFT", "LBL_PLOTXP", "LBL_STEALTHXP"
};

const char *getHUDIconTag(HUDIcon icon) {
	if ((icon < 0) || (icon >= kHUDIconCount))
		return "";

	return kHUDIconTags[icon];
}

HUDIcon getHUDIconOfStatusRow(StatusRow row) {
	switch (row) {
		case kStatusRowJournal:      return kHUDIconJournal;
		case kStatusRowCredits:      return kHUDIconCredits;
		case kStatusRowXP:           return kHUDIconPlotXP;
		case kStatusRowStealthXP:    return kHUDIconStealthXP;
		case kStatusRowDarkSide:     return kHUDIconDarkShift;
		case kStatusRowLightSide:    return kHUDIconLightShift;
		case kStatusRowItemReceived: return kHUDIconItemReceived;
		case kStatusRowItemLost:     return kHUDIconItemLost;
		default:
			break;
	}

	return kHUDIconNone;
}

void HUDNotifications::enable(HUDIcon icon) {
	if ((icon < 0) || (icon >= kHUDIconCount))
		return;

	_timers[icon] = kShowTime;
	_soundQueued  = true;
}

void HUDNotifications::enableForRows(const std::vector<StatusSummaryRow> &rows) {
	for (const StatusSummaryRow &row : rows)
		enable(getHUDIconOfStatusRow(row.row));
}

void HUDNotifications::update(float dt) {
	if (dt <= 0.0f)
		return;

	for (int i = 0; i < kHUDIconCount; i++)
		_timers[i] = (_timers[i] > dt) ? (_timers[i] - dt) : 0.0f;

	_pulse -= dt;
	while (_pulse < 0.0f) {
		_pulseUp = !_pulseUp;
		_pulse  += kPulseHalfCycle;
	}

	const float from = _pulseUp ? kPulseLow : 1.0f;
	const float to   = _pulseUp ? 1.0f : kPulseLow;
	_pulseAlpha = from + (to - from) * ((kPulseHalfCycle - _pulse) / kPulseHalfCycle);
}

void HUDNotifications::reset() {
	for (int i = 0; i < kHUDIconCount; i++)
		_timers[i] = 0.0f;

	_soundQueued = false;

	_pulse      = kPulseHalfCycle;
	_pulseUp    = false;
	_pulseAlpha = 1.0f;
}

bool HUDNotifications::isShown(HUDIcon icon) const {
	if ((icon < 0) || (icon >= kHUDIconCount))
		return false;

	return _timers[icon] > 0.0f;
}

bool HUDNotifications::takeSound() {
	const bool sound = _soundQueued;
	_soundQueued = false;

	return sound;
}

} // End of namespace KotORBase

} // End of namespace Engines
