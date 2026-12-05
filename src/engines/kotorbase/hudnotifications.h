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

#ifndef ENGINES_KOTORBASE_HUDNOTIFICATIONS_H
#define ENGINES_KOTORBASE_HUDNOTIFICATIONS_H

#include <vector>

#include "src/engines/kotorbase/statussummary.h"

namespace Engines {

namespace KotORBase {

enum HUDIcon {
	kHUDIconItemLost     = 0,
	kHUDIconItemReceived = 1,
	kHUDIconCredits      = 2,
	kHUDIconJournal      = 3,
	kHUDIconLightShift   = 4,
	kHUDIconDarkShift    = 5,
	kHUDIconPlotXP       = 6,
	kHUDIconStealthXP    = 7,
	kHUDIconCount,
	kHUDIconNone         = -1
};

/** The HUD label of an icon. */
const char *getHUDIconTag(HUDIcon icon);

/** The icon a status summary row lights, kHUDIconNone if none. */
HUDIcon getHUDIconOfStatusRow(StatusRow row);

/** As KotOR.js' UINotificationManager: a lit icon shows for 10 s, and
 *  lighting any plays the gui_quest sound once. */
class HUDNotifications {
public:
	static constexpr float kShowTime = 10.0f;

	void enable(HUDIcon icon);
	/** Light the icons of the status summary's rows. */
	void enableForRows(const std::vector<StatusSummaryRow> &rows);

	void update(float dt);
	void reset();

	bool isShown(HUDIcon icon) const;

	/** The lit icons' alpha: from 1 to 0.4 and back, 0.75 s each way, as
	 *  the original's pulsing GUI controls (KotOR.js). */
	float getPulseAlpha() const { return _pulseAlpha; }

	/** Is a sound due? Clears the request. */
	bool takeSound();

private:
	float _timers[kHUDIconCount] {};
	bool _soundQueued { false };

	float _pulse { kPulseHalfCycle };
	bool  _pulseUp { false };
	float _pulseAlpha { 1.0f };

	static constexpr float kPulseHalfCycle = 0.75f;
	static constexpr float kPulseLow       = 0.4f;
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_HUDNOTIFICATIONS_H
