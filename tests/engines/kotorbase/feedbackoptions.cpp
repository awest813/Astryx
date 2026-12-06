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
 *  Unit tests for KotOR's Feedback options.
 */

#include <set>
#include <string>

#include "gtest/gtest.h"

#include "src/common/configman.h"

#include "src/engines/kotorbase/feedbackoptions.h"

using namespace Engines::KotORBase;

TEST(KotORFeedbackOptions, AsKotORJS) {
	const std::vector<FeedbackOption> &options = getFeedbackOptions();
	ASSERT_EQ(options.size(), static_cast<size_t>(kFeedbackOptionCount));

	std::set<std::string> keys;
	for (size_t i = 0; i < options.size(); i++) {
		EXPECT_EQ(options[i].id, static_cast<FeedbackOptionID>(i));
		EXPECT_TRUE(keys.insert(options[i].configKey).second) << options[i].configKey;
	}

	EXPECT_EQ(options[kFeedbackStatusSummary].label, 42450u);
	EXPECT_EQ(options[kFeedbackStatusSummary].description, 42451u);
	EXPECT_EQ(options[kFeedbackToolTips].label, 49115u);
	EXPECT_EQ(options[kFeedbackToolTips].description, 49114u);

	EXPECT_FALSE(options[kFeedbackHideUnequippable].defaultOn);
	EXPECT_TRUE(options[kFeedbackTutorialPopups].defaultOn);
	EXPECT_TRUE(options[kFeedbackStatusSummary].defaultOn);
	EXPECT_FALSE(options[kFeedbackSmallFonts].defaultOn);
}

TEST(KotORFeedbackOptions, SubtitlesHideOnlyHeardLines) {
	EXPECT_TRUE(showsSpeakerLine(true, true));
	EXPECT_TRUE(showsSpeakerLine(true, false));
	EXPECT_FALSE(showsSpeakerLine(false, true));
	EXPECT_TRUE(showsSpeakerLine(false, false));
}

TEST(KotORFeedbackOptions, DefaultsThenConfig) {
	EXPECT_TRUE(isFeedbackEnabled(kFeedbackStatusSummary));
	EXPECT_FALSE(isFeedbackEnabled(kFeedbackHideInGameGUI));
	EXPECT_FALSE(isFeedbackEnabled(kFeedbackOptionCount));

	registerFeedbackDefaults();
	EXPECT_TRUE(isFeedbackEnabled(kFeedbackStatusSummary));

	ConfigMan.setBool(Common::kConfigRealmDefault, "statussummary", false);
	EXPECT_FALSE(isFeedbackEnabled(kFeedbackStatusSummary));
	EXPECT_TRUE(isFeedbackEnabled(kFeedbackTutorialPopups));
}
