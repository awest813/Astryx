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
 *  Unit tests for fallen party members getting back up in KotOR.
 */

#include "gtest/gtest.h"

#include "src/engines/kotorbase/partyrevival.h"

using namespace Engines::KotORBase;

TEST(KotORPartyRevival, GetUpAfterFiveCalmSeconds) {
	PartyRevivalTimer timer;
	int scans = 0;
	auto unseen = [&scans]() { scans++; return false; };

	for (int i = 0; i < 50; i++)
		EXPECT_FALSE(timer.update(100, true, unseen)) << i;

	EXPECT_TRUE(timer.update(100, true, unseen));
	// Once more than a second has passed, not every frame
	EXPECT_EQ(scans, 4);

	// And again five seconds later, if someone's still down
	EXPECT_FALSE(timer.update(100, true, unseen));
}

TEST(KotORPartyRevival, SeenByAHostileStartsOver) {
	PartyRevivalTimer timer;
	bool seen = true;
	auto hostile = [&seen]() { return seen; };

	// Seen at each scan: never
	for (int i = 0; i < 200; i++)
		EXPECT_FALSE(timer.update(100, true, hostile)) << i;

	// Unseen from now on: five seconds after the last scan that saw them
	seen = false;
	int frames = 0;
	while (!timer.update(100, true, hostile) && (frames < 100))
		frames++;

	EXPECT_GE(frames, 40);
	EXPECT_LE(frames, 50);
}

TEST(KotORPartyRevival, NobodyDownResets) {
	PartyRevivalTimer timer;
	auto unseen = []() { return false; };

	for (int i = 0; i < 40; i++)
		timer.update(100, true, unseen);

	EXPECT_FALSE(timer.update(100, false, unseen));

	// The count starts over
	for (int i = 0; i < 50; i++)
		EXPECT_FALSE(timer.update(100, true, unseen)) << i;
	EXPECT_TRUE(timer.update(100, true, unseen));
}

TEST(KotORPartyRevival, RegroupBeyondFortyMetres) {
	EXPECT_FALSE(needsRegroup(glm::vec3(0.0f), glm::vec3(30.0f, 20.0f, 0.0f)));
	EXPECT_FALSE(needsRegroup(glm::vec3(0.0f), glm::vec3(40.0f, 0.0f, 0.0f)));
	EXPECT_TRUE(needsRegroup(glm::vec3(0.0f), glm::vec3(30.0f, 30.0f, 0.0f)));
	EXPECT_TRUE(needsRegroup(glm::vec3(10.0f, 0.0f, 0.0f), glm::vec3(10.0f, 0.0f, 41.0f)));
}

TEST(KotORPartyRevival, FormationAroundTheLeader) {
	const glm::vec2 leader(10.0f, 20.0f);

	const glm::vec2 first  = getFormationPosition(leader, 0.0f, 1);
	const glm::vec2 second = getFormationPosition(leader, 0.0f, 2);
	EXPECT_FLOAT_EQ(first.x, 11.5f);
	EXPECT_FLOAT_EQ(first.y, 19.3f);
	EXPECT_FLOAT_EQ(second.x, 8.5f);
	EXPECT_FLOAT_EQ(second.y, 20.8f);

	// Turned by the leader's facing
	const glm::vec2 turned = getFormationPosition(leader, 90.0f, 1);
	EXPECT_NEAR(turned.x, 10.7f, 1e-4f);
	EXPECT_NEAR(turned.y, 21.5f, 1e-4f);

	// The leader's own spot, and more members than places
	EXPECT_EQ(getFormationPosition(leader, 45.0f, 0), leader);
	EXPECT_EQ(getFormationPosition(leader, 0.0f, 5), second);
}
