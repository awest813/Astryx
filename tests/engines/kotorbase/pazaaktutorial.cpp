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
 *  Unit tests for the Pazaak tutorial's help sequences.
 */

#include <vector>

#include "gtest/gtest.h"

#include "src/engines/kotorbase/pazaaktutorial.h"

using Engines::KotORBase::PazaakTutorial;
namespace K = Engines::KotORBase;

/** Read every message from @p first on; the last action in @p action. */
static std::vector<uint32_t> readAll(PazaakTutorial &tutorial, uint32_t first,
                                     PazaakTutorial::Action *action = nullptr) {
	std::vector<uint32_t> read;
	for (uint32_t strRef = first; strRef != 0; ) {
		read.push_back(strRef);
		const PazaakTutorial::Action a = tutorial.helpClosed(strRef, strRef);
		if (action && (a != PazaakTutorial::kActionNone))
			*action = a;
	}
	return read;
}

TEST(KotORPazaakTutorial, DisabledShowsNothing) {
	PazaakTutorial tutorial;

	EXPECT_EQ(tutorial.beginSetup(), 0u);
	EXPECT_EQ(tutorial.beginGame(), 0u);
	EXPECT_EQ(tutorial.beginDrawnCard(), 0u);
	EXPECT_EQ(tutorial.beginTotal(25), 0u);
	EXPECT_EQ(tutorial.beginStandLow(), 0u);
	EXPECT_EQ(tutorial.beginMatchOver(), 0u);
}

TEST(KotORPazaakTutorial, SetupAndGameStart) {
	PazaakTutorial tutorial;
	tutorial.setEnabled(true);

	EXPECT_EQ(readAll(tutorial, tutorial.beginSetup()), (std::vector<uint32_t>{ 0x96E3, 0x96E4, 0x96E5 }));
	EXPECT_EQ(readAll(tutorial, tutorial.beginGame()), (std::vector<uint32_t>{ 0x96E7, 0x96E8 }));

	// Once.
	EXPECT_EQ(tutorial.beginGame(), 0u);
}

TEST(KotORPazaakTutorial, FirstDrawExplainsTheHandThenStanding) {
	PazaakTutorial tutorial;
	tutorial.setEnabled(true);

	// The stand help follows the hand help once, though both of its ends queue it.
	EXPECT_EQ(readAll(tutorial, tutorial.beginDrawnCard()),
	          (std::vector<uint32_t>{ K::kPazaakHelpDrawnCard, 0x96EA, 0x96EB, K::kPazaakHelpHandEnd,
	                                  0x96F3, K::kPazaakHelpFlipEnd, 0x96ED, 0x96EE, 0x96EF }));

	EXPECT_EQ(tutorial.beginDrawnCard(), 0u);
}

TEST(KotORPazaakTutorial, Totals) {
	PazaakTutorial tutorial;
	tutorial.setEnabled(true);

	EXPECT_EQ(tutorial.beginTotal(12), 0u);
	EXPECT_EQ(tutorial.beginTotal(20), K::kPazaakHelpTwenty);
	EXPECT_EQ(tutorial.beginTotal(20), 0u); // Once.
	EXPECT_EQ(tutorial.beginTotal(23), K::kPazaakHelpBust);
	EXPECT_EQ(tutorial.beginTotal(23), K::kPazaakHelpBust); // Every bust.
}

TEST(KotORPazaakTutorial, EnemyTurnOnce) {
	PazaakTutorial tutorial;
	tutorial.setEnabled(true);

	EXPECT_EQ(tutorial.beginEnemyTurn(), K::kPazaakHelpEnemyTurn);
	EXPECT_EQ(tutorial.beginEnemyTurn(), 0u);
}

TEST(KotORPazaakTutorial, WarningsAskForAnAction) {
	PazaakTutorial tutorial;
	tutorial.setEnabled(true);

	PazaakTutorial::Action action = PazaakTutorial::kActionNone;
	EXPECT_EQ(readAll(tutorial, tutorial.beginStandLow(), &action).size(), 1u);
	EXPECT_EQ(action, PazaakTutorial::kActionStand);

	action = PazaakTutorial::kActionNone;
	readAll(tutorial, tutorial.beginContinueHigh(), &action);
	EXPECT_EQ(action, PazaakTutorial::kActionStand);

	action = PazaakTutorial::kActionNone;
	readAll(tutorial, tutorial.beginPlaySideLow(), &action);
	EXPECT_EQ(action, PazaakTutorial::kActionPlaySide);

	action = PazaakTutorial::kActionNone;
	readAll(tutorial, tutorial.beginNextSet(), &action);
	EXPECT_EQ(action, PazaakTutorial::kActionNone);

	readAll(tutorial, tutorial.beginMatchOver(), &action);
	EXPECT_EQ(action, PazaakTutorial::kActionEndGame);
}

TEST(KotORPazaakTutorial, NewHelpReplacesWhatWasQueued) {
	PazaakTutorial tutorial;
	tutorial.setEnabled(true);

	uint32_t next = 0;
	tutorial.helpClosed(tutorial.beginSetup(), next);
	EXPECT_EQ(next, 0x96E4u);

	EXPECT_EQ(readAll(tutorial, tutorial.beginNextSet()), (std::vector<uint32_t>{ K::kPazaakHelpNextSet }));
}
