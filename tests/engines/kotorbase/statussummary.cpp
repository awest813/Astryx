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
 *  Unit tests for KotOR's status summary and AdjustAlignment.
 */

#include <vector>

#include "gtest/gtest.h"

#include "src/common/ustring.h"
#include "src/common/strutil.h"

#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/statussummary.h"

using namespace Engines::KotORBase;

/** The talk table, as "<strref>:<CUSTOM0>". */
static Common::UString fakeString(uint32_t strRef) {
	return Common::composeString(strRef) + ":<CUSTOM0>";
}

static std::vector<StatusRow> rowsOf(const StatusSummary &summary) {
	std::vector<StatusRow> rows;
	for (const StatusSummaryRow &row : summary.getRows(fakeString))
		rows.push_back(row.row);

	return rows;
}

TEST(KotORStatusSummary, NothingPendingAtFirst) {
	StatusSummary summary;
	EXPECT_FALSE(summary.isPending());
	EXPECT_TRUE(summary.getRows(fakeString).empty());
	EXPECT_TRUE(summary.getPendingSounds().empty());
}

TEST(KotORStatusSummary, RowsInOrder) {
	StatusSummary summary;
	summary.addItemReceived("Blaster");
	summary.addXP(50);
	summary.addJournalEntry();
	summary.addCredits(100);
	summary.addItemLost();

	EXPECT_TRUE(summary.isPending());
	EXPECT_EQ(rowsOf(summary), (std::vector<StatusRow>{ kStatusRowJournal, kStatusRowCredits, kStatusRowXP,
	                                                   kStatusRowItemReceived, kStatusRowItemLost }));

	const std::vector<StatusSummaryRow> rows = summary.getRows(fakeString);
	EXPECT_TRUE(rows[0].text.empty()); // The GUI's own "journal updated"
	EXPECT_EQ(rows[1].text, "42437:100");
	EXPECT_EQ(rows[2].text, "42438:50");
	EXPECT_EQ(rows[3].text, "42442:Blaster\n");
}

TEST(KotORStatusSummary, CreditsAddUpAndNetChange) {
	StatusSummary summary;
	summary.addCredits(100);
	summary.addCredits(50);
	EXPECT_EQ(summary.getRows(fakeString)[0].text, "42437:150");

	// A loss after a gain is a net change
	summary.addCredits(-200);
	EXPECT_EQ(summary.getRows(fakeString)[0].text, "47933:42627:50");

	summary.reset();
	summary.addCredits(0);
	EXPECT_FALSE(summary.isPending());
}

TEST(KotORStatusSummary, ItemsAreListed) {
	StatusSummary summary;
	summary.addItemReceived("Medpac");
	summary.addItemReceived("");
	summary.addItemReceived("Grenade");

	EXPECT_EQ(summary.getRows(fakeString)[0].text, "42442:Medpac\nGrenade\n");
}

TEST(KotORStatusSummary, NamelessItemsStillShowTheRow) {
	StatusSummary summary;
	summary.addItemReceived("");

	const std::vector<StatusSummaryRow> rows = summary.getRows(fakeString);
	ASSERT_EQ(rows.size(), 1u);
	EXPECT_EQ(rows[0].row, kStatusRowItemReceived);
	EXPECT_TRUE(rows[0].text.empty()); // The GUI's own text

	summary.reset();
	EXPECT_TRUE(summary.getRows(fakeString).empty());
}

TEST(KotORStatusSummary, QuestSounds) {
	StatusSummary summary;
	summary.addQuestSound(false);
	EXPECT_TRUE(summary.isPending());
	EXPECT_TRUE(summary.getRows(fakeString).empty()); // Only a sound
	EXPECT_EQ(summary.getPendingSounds(), (std::vector<int>{ kGUISoundNewQuest }));

	summary.addQuestSound(true);
	summary.addAlignmentShift(-2);
	EXPECT_EQ(summary.getPendingSounds(),
	          (std::vector<int>{ kGUISoundNewQuest, kGUISoundQuestComplete, kGUISoundDarkSide }));

	summary.reset();
	EXPECT_TRUE(summary.getPendingSounds().empty());

	// A suppressed entry: the sound counts as one, as in KotOR.js
	summary.suppress(1);
	summary.addQuestSound(true);
	EXPECT_FALSE(summary.isPending());
}

TEST(KotORStatusSummary, AlignmentEffect) {
	StatusSummary summary;
	EXPECT_EQ(summary.getPendingAlignmentEffect(), -1);

	summary.addAlignmentShift(3);
	EXPECT_EQ(summary.getPendingAlignmentEffect(), kVisualEffectLightSide);
	summary.addAlignmentShift(-5);
	EXPECT_EQ(summary.getPendingAlignmentEffect(), kVisualEffectDarkSide);
	summary.addAlignmentShift(2);
	EXPECT_EQ(summary.getPendingAlignmentEffect(), -1); // Even

	summary.reset();
	EXPECT_EQ(summary.getPendingAlignmentEffect(), -1);
}

TEST(KotORStatusSummary, AlignmentShifts) {
	StatusSummary light;
	light.addAlignmentShift(3);
	EXPECT_EQ(rowsOf(light), (std::vector<StatusRow>{ kStatusRowLightSide }));
	EXPECT_EQ(light.getPendingSounds(), (std::vector<int>{ kGUISoundLightSide }));

	// Both ways: both rows, the net shift, the larger side's sound
	StatusSummary both;
	both.addAlignmentShift(2);
	both.addAlignmentShift(-5);
	EXPECT_EQ(rowsOf(both), (std::vector<StatusRow>{ kStatusRowDarkSide, kStatusRowLightSide, kStatusRowNetShift }));
	EXPECT_EQ(both.getRows(fakeString)[2].text, "47934:");
	EXPECT_EQ(both.getPendingSounds(), (std::vector<int>{ kGUISoundDarkSide }));

	// Even: no net shift, no sound
	StatusSummary even;
	even.addAlignmentShift(4);
	even.addAlignmentShift(-4);
	EXPECT_EQ(rowsOf(even), (std::vector<StatusRow>{ kStatusRowDarkSide, kStatusRowLightSide }));
	EXPECT_TRUE(even.getPendingSounds().empty());
}

TEST(KotORStatusSummary, SuppressedEntries) {
	StatusSummary summary;
	summary.suppress(2);
	summary.addCredits(10);
	summary.addItemReceived("Medpac");
	EXPECT_FALSE(summary.isPending());

	summary.addXP(5);
	EXPECT_EQ(rowsOf(summary), (std::vector<StatusRow>{ kStatusRowXP }));

	// Nothing to report (a game of Pazaak without a wager) uses up no suppression
	summary.reset();
	summary.suppress(1);
	summary.addCredits(0);
	summary.addAlignmentShift(0);
	summary.addCredits(20);
	EXPECT_FALSE(summary.isPending());
	summary.reset();

	// The count is replaced, and survives a reset
	summary.suppress(5);
	summary.suppress(1);
	summary.reset();
	summary.addJournalEntry();
	EXPECT_FALSE(summary.isPending());
	summary.addJournalEntry();
	EXPECT_TRUE(summary.isPending());
}

TEST(KotORStatusSummary, ResetClearsEverything) {
	StatusSummary summary;
	summary.addJournalEntry();
	summary.addCredits(5);
	summary.addStealthXP(10);
	summary.addAlignmentShift(-1);
	summary.addItemLost();

	summary.reset();
	EXPECT_FALSE(summary.isPending());
	EXPECT_TRUE(summary.getRows(fakeString).empty());
	EXPECT_TRUE(summary.getPendingSounds().empty());
}

TEST(KotORStatusSummary, FillToken) {
	EXPECT_EQ(StatusSummary::fillToken("You get <CUSTOM0> credits", "15"), "You get 15 credits");
	EXPECT_EQ(StatusSummary::fillToken("<CUSTOM0>/<CUSTOM0>", "<CUSTOM0>"), "<CUSTOM0>/<CUSTOM0>");
	EXPECT_EQ(StatusSummary::fillToken("No token", "15"), "No token");
}

TEST(KotORAdjustAlignment, TowardsTheGivenSide) {
	EXPECT_EQ(shiftAlignment(50, kAlignmentLightSide, 5), 55);
	EXPECT_EQ(shiftAlignment(50, kAlignmentDarkSide, 5), 45);

	// The sign of the shift doesn't matter, the side does
	EXPECT_EQ(shiftAlignment(50, kAlignmentDarkSide, -5), 45);

	EXPECT_EQ(shiftAlignment(98, kAlignmentLightSide, 5), 100);
	EXPECT_EQ(shiftAlignment(2, kAlignmentDarkSide, 5), 0);

	// Neutral: towards 50, not beyond
	EXPECT_EQ(shiftAlignment(80, kAlignmentNeutral, 15), 65);
	EXPECT_EQ(shiftAlignment(40, kAlignmentNeutral, 15), 50);
	EXPECT_EQ(shiftAlignment(55, kAlignmentNeutral, 15), 50);

	// ALIGNMENT_ALL isn't a direction
	EXPECT_EQ(shiftAlignment(60, kAlignmentAll, 15), 60);
}

TEST(KotORAdjustAlignment, CreatureInfo) {
	CreatureInfo info;
	info.setAlignment(50);

	info.adjustAlignment(kAlignmentDarkSide, 3);
	EXPECT_EQ(info.getAlignment(), 47);

	info.adjustAlignment(kAlignmentLightSide, 10);
	EXPECT_EQ(info.getAlignment(), 57);
}
