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
 *  Unit tests for who can equip an item.
 */

#include <set>

#include "gtest/gtest.h"

#include "src/engines/kotorbase/types.h"
#include "src/engines/kotorbase/itemusability.h"

using namespace Engines::KotORBase;

static ItemUser userWith(std::set<uint32_t> feats, std::vector<int> classes = { kClassSoldier },
                         int race = kRaceHuman, int goodEvil = 50) {
	ItemUser user;
	user.hasFeat  = [feats](uint32_t feat) { return feats.count(feat) > 0; };
	user.classes  = classes;
	user.race     = race;
	user.goodEvil = goodEvil;
	return user;
}

static ItemRequirements blaster() {
	ItemRequirements item;
	item.equipableSlots = 0x10;
	item.requiredFeats  = { 42, -1, -1, -1, -1 };
	return item;
}

TEST(KotORItemUsability, Proficiencies) {
	EXPECT_TRUE(canEquipItem(blaster(), userWith({ 42 })));
	EXPECT_FALSE(canEquipItem(blaster(), userWith({})));
	EXPECT_TRUE(canEquipItem(blaster(), userWith({ kFeatProficiencyAll })));

	ItemRequirements unequippable = blaster();
	unequippable.equipableSlots = 0;
	EXPECT_FALSE(canEquipItem(unequippable, userWith({ 42, kFeatProficiencyAll })));
}

TEST(KotORItemUsability, DroidOrHuman) {
	ItemRequirements droidPart = blaster();
	droidPart.requiredFeats.clear();
	droidPart.droidOrHuman = 2;

	EXPECT_TRUE(canEquipItem(droidPart, userWith({}, { kClassCombatDroid }, kRaceDroid)));
	EXPECT_FALSE(canEquipItem(droidPart, userWith({})));
	// Not even with every proficiency.
	EXPECT_FALSE(canEquipItem(droidPart, userWith({ kFeatProficiencyAll })));

	// A CastSpell 0x81 lifts it.
	droidPart.properties.push_back({ kItemPropertyCastSpell, kCastSpellSkipDroidOrHuman, true });
	EXPECT_TRUE(canEquipItem(droidPart, userWith({})));
}

TEST(KotORItemUsability, UseLimits) {
	ItemRequirements item = blaster();
	item.requiredFeats.clear();

	// Jedi only: any of the classes will do.
	item.properties = { { kItemPropertyUseLimitClass, kClassJediGuardian, true },
	                    { kItemPropertyUseLimitClass, kClassJediSentinel, true } };
	EXPECT_FALSE(canEquipItem(item, userWith({})));
	EXPECT_TRUE(canEquipItem(item, userWith({}, { kClassScout, kClassJediSentinel })));

	// An unusable property doesn't limit.
	item.properties = { { kItemPropertyUseLimitClass, kClassJediGuardian, false } };
	EXPECT_TRUE(canEquipItem(item, userWith({})));

	// Dark side only.
	item.properties = { { kItemPropertyUseLimitAlign, 3, true } };
	EXPECT_TRUE(canEquipItem(item, userWith({}, { kClassSoldier }, kRaceHuman, 20)));
	EXPECT_FALSE(canEquipItem(item, userWith({}, { kClassSoldier }, kRaceHuman, 50)));

	item.properties = { { kItemPropertyUseLimitFeat, 7, true } };
	EXPECT_FALSE(canEquipItem(item, userWith({})));
	EXPECT_TRUE(canEquipItem(item, userWith({ 7 })));

	item.properties = { { kItemPropertyUseLimitRace, kRaceDroid, true } };
	EXPECT_FALSE(canEquipItem(item, userWith({})));
	EXPECT_TRUE(canEquipItem(item, userWith({}, { kClassExpertDroid }, kRaceDroid)));
}

TEST(KotORItemUsability, SimpleAlignment) {
	EXPECT_EQ(getSimpleAlignment(40), 3);
	EXPECT_EQ(getSimpleAlignment(41), 1);
	EXPECT_EQ(getSimpleAlignment(59), 1);
	EXPECT_EQ(getSimpleAlignment(60), 2);
}

TEST(KotORItemUsability, PropertyTypesOfKotORI) {
	// itempropdef.2da rows, as KotOR.js and nwscript.nss have them.
	EXPECT_EQ(kItemPropertyEnhancementBonus, 5);
	EXPECT_EQ(kItemPropertyCastSpell, 10);
	EXPECT_EQ(kItemPropertyDamageBonus, 11);
	EXPECT_EQ(kItemPropertyAttackBonus, 38);
	EXPECT_EQ(kItemPropertyUseLimitAlign, 43);
	EXPECT_EQ(kItemPropertyUseLimitFeat, 57);
}
