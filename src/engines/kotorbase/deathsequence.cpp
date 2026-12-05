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
 *  The slow-motion fade to black when the whole party has fallen in KotOR.
 */

#include <algorithm>
#include <cmath>

#include "src/engines/kotorbase/deathsequence.h"

namespace Engines {

namespace KotORBase {

static const float kMinElapsed     = 0.001f;
static const float kSlowestScale   = 0.2f;
static const float kSlowDownLength = 4.0f;

float deathTimeScaleBaseline(float firstElapsed) {
	const float t = std::max(firstElapsed, kMinElapsed);
	return -1.25f * std::log(t * 0.25f);
}

float deathTimeScale(float elapsed, float baseline) {
	if (elapsed >= kSlowDownLength)
		return kSlowestScale;

	const float t = std::max(elapsed, kMinElapsed);
	if (baseline == 0.0f)
		baseline = 1.0f;

	float scale = (-std::log(t * 0.25f) / baseline) + kSlowestScale;
	if (!std::isfinite(scale) || (scale < 0.05f))
		scale = kSlowestScale;

	return std::min(scale, 1.0f);
}

void DeathSequence::start() {
	_active      = true;
	_baselineSet = false;
	_baseline    = 1.0f;
	_elapsed     = 0.0f;
	_fadeElapsed = 0.0f;
	_fadeWait    = kFadeWait;
	_fadeLength  = kFadeLength;
}

void DeathSequence::stop() {
	_active = false;
}

float DeathSequence::update(float dt) {
	if (!_active)
		return 1.0f;

	dt = std::max(dt, 0.0f);
	_elapsed     += dt;
	_fadeElapsed += dt;

	if (!_baselineSet) {
		_baselineSet = true;
		_baseline    = deathTimeScaleBaseline(_elapsed);
	}

	return deathTimeScale(_elapsed, _baseline);
}

bool DeathSequence::hurry() {
	if (!_active || isFadedOut())
		return false;

	// Nearly done: don't restart it as a slower fade.
	const float total = _fadeWait + _fadeLength;
	if ((total > 0.0f) && (_fadeElapsed > _fadeWait) && ((_fadeElapsed / total) > 0.85f))
		return false;

	_fadeElapsed = 0.0f;
	_fadeWait    = 0.0f;
	_fadeLength  = kHurryFadeLength;
	return true;
}

bool DeathSequence::isFadedOut() const {
	return _active && (_fadeElapsed >= (_fadeWait + _fadeLength));
}

} // End of namespace KotORBase

} // End of namespace Engines
