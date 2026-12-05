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
 *  Unit tests for the KotOR HUD's notification icons.
 */

#include "gtest/gtest.h"

#include "src/engines/kotorbase/hudnotifications.h"

using namespace Engines::KotORBase;

TEST(KotORHUDNotifications, IconsShowForTenSeconds) {
	HUDNotifications icons;
	EXPECT_FALSE(icons.isShown(kHUDIconCredits));
	EXPECT_FALSE(icons.takeSound());

	icons.enable(kHUDIconCredits);
	EXPECT_TRUE(icons.isShown(kHUDIconCredits));
	EXPECT_FALSE(icons.isShown(kHUDIconJournal));

	// One sound, however many icons light.
	icons.enable(kHUDIconJournal);
	EXPECT_TRUE(icons.takeSound());
	EXPECT_FALSE(icons.takeSound());

	icons.update(9.5f);
	EXPECT_TRUE(icons.isShown(kHUDIconCredits));
	icons.enable(kHUDIconJournal); // Lit again: ten more seconds
	icons.update(0.5f);
	EXPECT_FALSE(icons.isShown(kHUDIconCredits));
	EXPECT_TRUE(icons.isShown(kHUDIconJournal));

	icons.reset();
	EXPECT_FALSE(icons.isShown(kHUDIconJournal));
	EXPECT_FALSE(icons.takeSound());
}

TEST(KotORHUDNotifications, StatusRowsLightTheirIcons) {
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowJournal),      kHUDIconJournal);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowCredits),      kHUDIconCredits);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowXP),           kHUDIconPlotXP);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowStealthXP),    kHUDIconStealthXP);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowDarkSide),     kHUDIconDarkShift);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowLightSide),    kHUDIconLightShift);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowNetShift),     kHUDIconNone);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowItemReceived), kHUDIconItemReceived);
	EXPECT_EQ(getHUDIconOfStatusRow(kStatusRowItemLost),     kHUDIconItemLost);

	EXPECT_STREQ(getHUDIconTag(kHUDIconCredits), "LBL_CASH");
	EXPECT_STREQ(getHUDIconTag(kHUDIconItemReceived), "LBL_ITEMRCVD");
	EXPECT_STREQ(getHUDIconTag(kHUDIconNone), "");

	StatusSummary summary;
	summary.addCredits(50);
	summary.addItemLost();

	HUDNotifications icons;
	icons.enableForRows(summary.getRows([](uint32_t) { return Common::UString(); }));
	EXPECT_TRUE(icons.isShown(kHUDIconCredits));
	EXPECT_TRUE(icons.isShown(kHUDIconItemLost));
	EXPECT_FALSE(icons.isShown(kHUDIconJournal));
}

TEST(KotORHUDNotifications, IconsPulse) {
	HUDNotifications icons;
	EXPECT_FLOAT_EQ(icons.getPulseAlpha(), 1.0f);

	// Down to 0.4 in 0.75 s, then back up
	icons.update(0.375f);
	EXPECT_NEAR(icons.getPulseAlpha(), 0.7f, 1e-4f);
	icons.update(0.375f);
	EXPECT_NEAR(icons.getPulseAlpha(), 0.4f, 1e-4f);
	icons.update(0.375f);
	EXPECT_NEAR(icons.getPulseAlpha(), 0.7f, 1e-4f);
	icons.update(0.3749f);
	EXPECT_NEAR(icons.getPulseAlpha(), 1.0f, 1e-3f);

	// A long frame still lands inside the cycle
	icons.update(10.0f);
	EXPECT_GE(icons.getPulseAlpha(), 0.4f);
	EXPECT_LE(icons.getPulseAlpha(), 1.0f);

	icons.reset();
	EXPECT_FLOAT_EQ(icons.getPulseAlpha(), 1.0f);
}
