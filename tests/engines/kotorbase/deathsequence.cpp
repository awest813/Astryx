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
 *  Unit tests for the slow-motion fade when the whole party has fallen.
 */

#include <cmath>

#include "gtest/gtest.h"

#include "src/engines/kotorbase/deathsequence.h"

using namespace Engines::KotORBase;

TEST(KotORDeathSequence, CurveSlowsFromFullSpeed) {
	const float baseline = deathTimeScaleBaseline(0.016f);

	EXPECT_NEAR(deathTimeScale(0.016f, baseline), 1.0f, 1e-4f);

	float last = 1.0f;
	for (float t = 0.1f; t < 4.0f; t += 0.1f) {
		const float scale = deathTimeScale(t, baseline);
		EXPECT_LE(scale, last) << t;
		EXPECT_GE(scale, 0.2f) << t;
		last = scale;
	}

	EXPECT_NEAR(deathTimeScale(1.0f, baseline), std::log(4.0f) / baseline + 0.2f, 1e-5f);
	EXPECT_FLOAT_EQ(deathTimeScale(4.0f,  baseline), 0.2f);
	EXPECT_FLOAT_EQ(deathTimeScale(30.0f, baseline), 0.2f);
}

TEST(KotORDeathSequence, FadesAfterTwelveSeconds) {
	DeathSequence death;
	EXPECT_FALSE(death.isActive());
	EXPECT_FLOAT_EQ(death.update(0.1f), 1.0f);

	death.start();
	EXPECT_TRUE(death.isActive());
	EXPECT_FLOAT_EQ(death.getFadeWait(), 12.0f);
	EXPECT_FLOAT_EQ(death.getFadeLength(), 1.0f);

	EXPECT_NEAR(death.update(0.02f), 1.0f, 1e-4f);
	for (int i = 0; i < 640; i++)
		death.update(0.02f);
	EXPECT_FALSE(death.isFadedOut()); // 12.82 s

	for (int i = 0; i < 10; i++)
		death.update(0.02f);
	EXPECT_TRUE(death.isFadedOut());   // 13.02 s

	death.stop();
	EXPECT_FALSE(death.isActive());
	EXPECT_FALSE(death.isFadedOut());
}

TEST(KotORDeathSequence, InputHurriesTheFade) {
	DeathSequence death;
	death.start();
	death.update(1.0f);

	EXPECT_TRUE(death.hurry());
	EXPECT_FLOAT_EQ(death.getFadeWait(), 0.0f);
	EXPECT_FLOAT_EQ(death.getFadeLength(), 0.5f);

	death.update(0.25f);
	EXPECT_FALSE(death.isFadedOut());
	EXPECT_TRUE(death.hurry()); // Halfway through: starts over
	death.update(0.45f);
	// 90 % done: keeps its course
	EXPECT_FALSE(death.hurry());
	death.update(0.05f);
	EXPECT_TRUE(death.isFadedOut());
	EXPECT_FALSE(death.hurry());
}

TEST(KotORDeathSequence, HurryDuringTheWait) {
	DeathSequence death;
	death.start();
	death.update(11.0f); // Still waiting: a hurry starts the short fade
	EXPECT_TRUE(death.hurry());
	death.update(0.5f);
	EXPECT_TRUE(death.isFadedOut());
}
