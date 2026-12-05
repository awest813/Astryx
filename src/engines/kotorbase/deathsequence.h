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

#ifndef ENGINES_KOTORBASE_DEATHSEQUENCE_H
#define ENGINES_KOTORBASE_DEATHSEQUENCE_H

namespace Engines {

namespace KotORBase {

/** The rate the world runs at @p elapsed seconds into the death sequence, as
 *  KotOR.js has it: from full speed down a log curve to 0.2 after 4 s.
 *  @p baseline comes from deathTimeScaleBaseline(). */
float deathTimeScale(float elapsed, float baseline);

/** The curve's baseline, from the time of the sequence's first update, so
 *  that it starts at full speed. */
float deathTimeScaleBaseline(float firstElapsed);

/** The fall of the party (KotOR.js GameOverManager): the world slows down
 *  while the screen waits 12 s, then fades to black in 1 s. Input hurries
 *  the fade (0.5 s, no wait). Times are real seconds. */
class DeathSequence {
public:
	static constexpr float kFadeWait        = 12.0f;
	static constexpr float kFadeLength      =  1.0f;
	static constexpr float kHurryFadeLength =  0.5f;

	void start();
	void stop();

	bool isActive() const { return _active; }

	/** Advance by @p dt real seconds; returns the world's time scale. */
	float update(float dt);

	/** The player pressed something: shorten the fade. False if the fade is
	 *  already nearly done (and keeps its course). */
	bool hurry();

	/** Has the screen faded to black? */
	bool isFadedOut() const;

	/** The current fade's wait and length, for the fade quad. */
	float getFadeWait() const { return _fadeWait; }
	float getFadeLength() const { return _fadeLength; }

private:
	bool  _active { false };
	bool  _baselineSet { false };
	float _baseline { 1.0f };
	float _elapsed { 0.0f };

	float _fadeElapsed { 0.0f };
	float _fadeWait { kFadeWait };
	float _fadeLength { kFadeLength };
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_DEATHSEQUENCE_H
