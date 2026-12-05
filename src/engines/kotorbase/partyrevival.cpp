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
 */

#include <cmath>

#include "external/glm/geometric.hpp"

#include "src/common/util.h"
#include "src/common/maths.h"

#include "src/engines/kotorbase/partyrevival.h"

namespace Engines {

namespace KotORBase {

bool PartyRevivalTimer::update(uint32_t elapsed, bool anyFallen, const std::function<bool()> &hostileSeesParty) {
	if (!anyFallen) {
		reset();
		return false;
	}

	_calm += elapsed;
	_scan += elapsed;

	if (_scan > kScanInterval) {
		_scan = 0;
		if (hostileSeesParty && hostileSeesParty())
			_calm = 0;
	}

	if (_calm > kReviveDelay) {
		_calm = 0;
		return true;
	}

	return false;
}

void PartyRevivalTimer::reset() {
	_calm = 0;
	_scan = 0;
}

bool needsRegroup(const glm::vec3 &leader, const glm::vec3 &member) {
	const glm::vec3 offset = member - leader;
	return glm::dot(offset, offset) > (kPartyRegroupDistance * kPartyRegroupDistance);
}

glm::vec2 getFormationPosition(const glm::vec2 &leader, float leaderAngle, size_t index) {
	// KotOR.js' formation 0: beside the leader, one a little behind and one a
	// little ahead, in the leader's frame (+Y ahead).
	static const glm::vec2 kOffsets[] = { { 0.0f, 0.0f }, { 1.5f, -0.7f }, { -1.5f, 0.8f } };

	const glm::vec2 &offset = kOffsets[MIN<size_t>(index, ARRAYSIZE(kOffsets) - 1)];

	const float angle = Common::deg2rad(leaderAngle);
	const float c = std::cos(angle);
	const float s = std::sin(angle);

	return leader + glm::vec2(offset.x * c - offset.y * s, offset.x * s + offset.y * c);
}

} // End of namespace KotORBase

} // End of namespace Engines
