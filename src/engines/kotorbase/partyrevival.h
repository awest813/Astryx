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
 *  Fallen party members getting back up in KotOR games.
 *
 *  As KotOR.js has it (engine/managers/GameOverManager.ts): once five
 *  seconds pass without a hostile creature seeing the party (checked once
 *  a second), the fallen get up. Members more than 40 m from the leader
 *  then rejoin it in formation.
 */

#ifndef ENGINES_KOTORBASE_PARTYREVIVAL_H
#define ENGINES_KOTORBASE_PARTYREVIVAL_H

#include <functional>

#include "external/glm/vec2.hpp"
#include "external/glm/vec3.hpp"

#include "src/common/types.h"

namespace Engines {

namespace KotORBase {

class PartyRevivalTimer {
public:
	static const uint32_t kReviveDelay  = 5000; ///< Calm needed before the fallen get up (ms).
	static const uint32_t kScanInterval = 1000; ///< How often to look for hostiles (ms).

	/** Advance by @p elapsed ms. @p hostileSeesParty is asked once a
	 *  second while a member is down. Return whether the fallen get up now. */
	bool update(uint32_t elapsed, bool anyFallen, const std::function<bool()> &hostileSeesParty);

	void reset();

private:
	uint32_t _calm { 0 };
	uint32_t _scan { 0 };
};

/** Members farther than this from the leader rejoin it after a revival (m). */
static const float kPartyRegroupDistance = 40.0f;

/** Does a member here need to rejoin a leader there? */
bool needsRegroup(const glm::vec3 &leader, const glm::vec3 &member);

/** Where the party member @p index (1 or 2; 0 is the leader) stands in
 *  formation around a leader facing @p leaderAngle degrees. */
glm::vec2 getFormationPosition(const glm::vec2 &leader, float leaderAngle, size_t index);

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_PARTYREVIVAL_H
