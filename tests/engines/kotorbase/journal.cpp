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
 *  Unit tests for the KotOR journal rules (quest states and quest XP).
 */

#include "gtest/gtest.h"

#include "src/engines/kotorbase/journal.h"

using namespace Engines::KotORBase;

TEST(KotORJournal, StatesOnlyMoveForward) {
	// A new quest takes any state above 0.
	EXPECT_TRUE (journalAcceptsState(false, 0, 10, false));
	EXPECT_FALSE(journalAcceptsState(false, 0,  0, false));

	EXPECT_TRUE (journalAcceptsState(true, 10, 20, false));
	EXPECT_FALSE(journalAcceptsState(true, 20, 20, false));
	EXPECT_FALSE(journalAcceptsState(true, 20, 10, false));
}

TEST(KotORJournal, OverrideHigherAllowsAnyState) {
	EXPECT_TRUE(journalAcceptsState(true, 20, 10, true));
	EXPECT_TRUE(journalAcceptsState(true, 20, 20, true));
	EXPECT_TRUE(journalAcceptsState(false, 0,  0, true));
}

TEST(KotORJournal, QuestEntryXP) {
	EXPECT_EQ(getQuestEntryXP(200, 0.5f), 100);
	EXPECT_EQ(getQuestEntryXP(200, 1.0f), 200);
	EXPECT_EQ(getQuestEntryXP(200, 0.0f),   0);
	// Rounded to the nearest point.
	EXPECT_EQ(getQuestEntryXP(25, 0.5f), 13);
	EXPECT_EQ(getQuestEntryXP(10, 0.33f), 3);
}

TEST(KotORJournal, DialogPlotXP) {
	EXPECT_EQ(getDialogPlotXP(200, 1.0f), 200);
	EXPECT_EQ(getDialogPlotXP(200, 0.5f), 100);
	// The percentage rounds up to a whole percent, the XP down.
	EXPECT_EQ(getDialogPlotXP(100, 0.333f), 34);
	EXPECT_EQ(getDialogPlotXP(15, 0.5f), 7);
	// 0.1 is not exact as a float: still 10 %.
	EXPECT_EQ(getDialogPlotXP(1000, 0.1f), 100);
	EXPECT_EQ(getDialogPlotXP(0, 1.0f), 0);
	EXPECT_EQ(getDialogPlotXP(-50, 1.0f), 0);
	EXPECT_EQ(getDialogPlotXP(200, 0.0f), 0);
}
