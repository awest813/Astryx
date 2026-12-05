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
 *  Unit tests for the timing of KotOR's end credits.
 */

#include <memory>
#include <vector>

#include "gtest/gtest.h"

#include "src/common/ustring.h"
#include "src/common/memreadstream.h"

#include "src/aurora/2dafile.h"

#include "src/engines/kotorbase/creditssequence.h"

using namespace Engines::KotORBase;

static void advance(CreditsSequence &credits, float seconds, bool music = true) {
	// In frames of a tenth of a second
	for (int i = 0; i < static_cast<int>(seconds * 10.0f + 0.5f); i++)
		credits.update(0.1f, music);
}

TEST(KotORCredits, SectionsFromCredits2DA) {
	Common::MemoryReadStream stream(
		"2DA V2.0\n"
		"\n"
		"   label  name\n"
		"0  first  42000\n"
		"1  blank  ****\n"
		"2  second 42001\n");
	Aurora::TwoDAFile twoDA(stream);

	EXPECT_EQ(getCreditsSections(twoDA), (std::vector<uint32_t>{ 42000, 42001 }));
}

TEST(KotORCredits, ScrollLines) {
	const std::vector<Common::UString> lines = getCreditsScrollLines({ "A\r\nB", "", "C\n\nD" });

	ASSERT_EQ(lines.size(), 8u + 3u + 4u + 8u);
	EXPECT_EQ(lines[7], " ");
	EXPECT_EQ(lines[8], "A");
	EXPECT_EQ(lines[9], "B");
	EXPECT_EQ(lines[10], " ");
	EXPECT_EQ(lines[11], "C");
	EXPECT_EQ(lines[12], " ");
	EXPECT_EQ(lines[13], "D");
	EXPECT_EQ(lines[14], " ");
}

TEST(KotORCredits, SectionsFadeInHoldAndOut) {
	CreditsSequence credits;
	credits.start(3, 100, 20, 305.0f);

	EXPECT_EQ(credits.getMode(), CreditsSequence::kModeFade);
	EXPECT_EQ(credits.getSection(), 0u);
	EXPECT_FLOAT_EQ(credits.getAlpha(), 0.0f);

	// Fading in for a second
	advance(credits, 0.5f);
	EXPECT_NEAR(credits.getAlpha(), 0.5f, 0.01f);

	// Shown until three seconds
	advance(credits, 2.0f);
	EXPECT_FLOAT_EQ(credits.getAlpha(), 1.0f);

	// Then fading out for a second
	advance(credits, 1.0f);
	EXPECT_NEAR(credits.getAlpha(), 0.5f, 0.01f);
	EXPECT_EQ(credits.getSection(), 0u);

	// Dark until two seconds after the fade out began
	advance(credits, 1.0f);
	EXPECT_FLOAT_EQ(credits.getAlpha(), 0.0f);
	EXPECT_EQ(credits.getSection(), 0u);

	// The next section fades in
	advance(credits, 0.7f);
	EXPECT_EQ(credits.getSection(), 1u);
	EXPECT_EQ(credits.getMode(), CreditsSequence::kModeFade);

	// The last section scrolls instead
	advance(credits, 6.0f);
	EXPECT_EQ(credits.getMode(), CreditsSequence::kModeScroll);
	EXPECT_LE(credits.getScroll(), 1u);
}

TEST(KotORCredits, ScrollOneLineAnIntervalThenWaitForTheMusic) {
	CreditsSequence credits;
	// A list 305 high scrolls a line a second; 23 lines, 20 visible.
	credits.start(1, 23, 20, 305.0f);

	EXPECT_EQ(credits.getMode(), CreditsSequence::kModeScroll);
	EXPECT_FLOAT_EQ(credits.getScrollInterval(), 1.0f);
	EXPECT_EQ(credits.getMaxScroll(), 3u);

	advance(credits, 2.05f);
	EXPECT_EQ(credits.getScroll(), 2u);

	advance(credits, 5.0f);
	EXPECT_EQ(credits.getScroll(), 3u);
	EXPECT_FALSE(credits.isDone());

	credits.update(0.1f, false);
	EXPECT_TRUE(credits.isDone());
}

TEST(KotORCredits, NothingToShowOrClickedAway) {
	CreditsSequence empty;
	empty.start(0, 0, 10, 305.0f);
	EXPECT_TRUE(empty.isDone());

	CreditsSequence credits;
	credits.start(4, 100, 20, 305.0f);
	credits.finish();
	EXPECT_TRUE(credits.isDone());

	// Done stays done
	advance(credits, 10.0f, false);
	EXPECT_TRUE(credits.isDone());
}
