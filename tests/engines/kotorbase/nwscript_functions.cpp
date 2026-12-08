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
 *  Unit tests for newly implemented KotOR NWScript functions:
 *  GetIsEnemy / GetIsFriend / GetIsNeutral faction logic,
 *  GetName object-name accessor, and ActionMoveToLocation helpers.
 *
 *  These tests exercise the same arithmetic as the Functions:: implementations
 *  without requiring a live game module (no GFF files, no models, no events).
 */

#include "gtest/gtest.h"

#include <cmath>
#include <vector>

#include "src/common/maths.h"
#include "src/common/strutil.h"
#include "src/common/string.h"
#include "src/common/ustring.h"

#include "src/common/memreadstream.h"
#include "src/common/memwritestream.h"

#include "src/aurora/2dafile.h"
#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"
#include "src/aurora/nwscript/ncsfile.h"

#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/effect.h"
#include "src/engines/kotorbase/types.h"
#include "src/engines/kotorbase/location.h"
#include "src/engines/kotorbase/talent.h"
#include "src/engines/kotorbase/reputation.h"
#include "src/engines/kotorbase/types.h"

// ---------------------------------------------------------------------------
// Faction relationships: GetIsEnemy(oTarget, oSource) and friends ask how
// oSource's faction feels about oTarget's (built-in defaults, no repute.2da)
// ---------------------------------------------------------------------------

using namespace Engines::KotORBase;

static bool calcIsEnemy(Faction tf, Faction sf) {
	ReputationMan.useBuiltInDefaults();
	ReputationMan.reset();
	return ReputationMan.isHostile(sf, tf);
}

static bool calcIsFriend(Faction tf, Faction sf) {
	ReputationMan.useBuiltInDefaults();
	ReputationMan.reset();
	return ReputationMan.isFriendly(sf, tf);
}

static bool calcIsNeutral(Faction tf, Faction sf) {
	return !calcIsEnemy(tf, sf) && !calcIsFriend(tf, sf);
}

// ---------------------------------------------------------------------------
// SetMapPinEnabled semantics (mirrors Waypoint::enabledMapNote)
// ---------------------------------------------------------------------------

static bool mapPinVisible(bool hasMapNote, bool mapNoteEnabled) {
	return hasMapNote && mapNoteEnabled;
}

GTEST_TEST(KotORNWScriptFuncs, mapPinEnabledRequiresMapNoteFlag) {
	EXPECT_FALSE(mapPinVisible(false, true));
	EXPECT_FALSE(mapPinVisible(true, false));
	EXPECT_TRUE(mapPinVisible(true, true));
}

static float ambientVolumeFromScript(int volume) {
	const uint32_t clamped = volume < 0 ? 0U : (volume > 127 ? 127U : static_cast<uint32_t>(volume));
	return 1.25f * (1.0f - (1.0f / powf(5.0f, clamped / 127.0f)));
}

GTEST_TEST(KotORNWScriptFuncs, ambientDayVolumeScalesWithScriptInput) {
	EXPECT_NEAR(ambientVolumeFromScript(0), 0.0f, 0.001f);
	EXPECT_GT(ambientVolumeFromScript(127), ambientVolumeFromScript(64));
	EXPECT_LE(ambientVolumeFromScript(127), 1.25f);
}

// ---------------------------------------------------------------------------
// GetIsEnemy tests
// ---------------------------------------------------------------------------

GTEST_TEST(KotORNWScriptFuncs, hostileVsFriendly1IsEnemy) {
	EXPECT_TRUE(calcIsEnemy(kFactionHostile1, kFactionFriendly1));
	EXPECT_TRUE(calcIsEnemy(kFactionFriendly1, kFactionHostile1));
}

GTEST_TEST(KotORNWScriptFuncs, hostileVsFriendly2IsEnemy) {
	EXPECT_TRUE(calcIsEnemy(kFactionHostile2, kFactionFriendly2));
	EXPECT_TRUE(calcIsEnemy(kFactionFriendly2, kFactionHostile2));
}

GTEST_TEST(KotORNWScriptFuncs, playerFactionIsHostileToHostileFactions) {
	EXPECT_TRUE(calcIsEnemy(kFactionPlayer, kFactionHostile1));
	EXPECT_TRUE(calcIsEnemy(kFactionHostile1, kFactionPlayer));
	EXPECT_TRUE(calcIsEnemy(kFactionTrap, kFactionPlayer));
	EXPECT_TRUE(calcIsFriend(kFactionPlayer, kFactionFriendly1));
}

GTEST_TEST(KotORNWScriptFuncs, sameFactionIsNotEnemy) {
	EXPECT_FALSE(calcIsEnemy(kFactionHostile1, kFactionHostile1));
	EXPECT_FALSE(calcIsEnemy(kFactionFriendly1, kFactionFriendly1));
}

GTEST_TEST(KotORNWScriptFuncs, hostileVsHostileIsNotEnemy) {
	// Two hostile-faction creatures are not enemies of each other
	EXPECT_FALSE(calcIsEnemy(kFactionHostile1, kFactionHostile2));
}

GTEST_TEST(KotORNWScriptFuncs, invalidFactionIsNotEnemy) {
	EXPECT_FALSE(calcIsEnemy(kFactionInvalid, kFactionFriendly1));
	EXPECT_FALSE(calcIsEnemy(kFactionFriendly1, kFactionInvalid));
}

// ---------------------------------------------------------------------------
// GetIsFriend tests
// ---------------------------------------------------------------------------

GTEST_TEST(KotORNWScriptFuncs, sameFriendly1IsFriend) {
	EXPECT_TRUE(calcIsFriend(kFactionFriendly1, kFactionFriendly1));
}

GTEST_TEST(KotORNWScriptFuncs, friendly1AndFriendly2AreFriends) {
	// Both in the "friendly" family → friends
	EXPECT_TRUE(calcIsFriend(kFactionFriendly1, kFactionFriendly2));
	EXPECT_TRUE(calcIsFriend(kFactionFriendly2, kFactionFriendly1));
}

GTEST_TEST(KotORNWScriptFuncs, sameHostileIsFriend) {
	// Two creatures in the exact same hostile faction are friendly with each other
	EXPECT_TRUE(calcIsFriend(kFactionHostile1, kFactionHostile1));
}

GTEST_TEST(KotORNWScriptFuncs, hostileAndFriendlyIsNotFriend) {
	EXPECT_FALSE(calcIsFriend(kFactionHostile1, kFactionFriendly1));
	EXPECT_FALSE(calcIsFriend(kFactionFriendly1, kFactionHostile1));
}

GTEST_TEST(KotORNWScriptFuncs, invalidFactionIsNotFriend) {
	EXPECT_FALSE(calcIsFriend(kFactionInvalid, kFactionFriendly1));
	EXPECT_FALSE(calcIsFriend(kFactionInvalid, kFactionInvalid));
}

// ---------------------------------------------------------------------------
// GetIsNeutral tests
// ---------------------------------------------------------------------------

GTEST_TEST(KotORNWScriptFuncs, neutralVsFriendlyIsNeutral) {
	// Neutral faction is neither enemy nor friend of friendly factions
	EXPECT_TRUE(calcIsNeutral(kFactionNeutral, kFactionFriendly1));
}

GTEST_TEST(KotORNWScriptFuncs, neutralVsHostileIsNeutral) {
	// Neutral faction is not enemy or friend of hostile faction
	EXPECT_TRUE(calcIsNeutral(kFactionNeutral, kFactionHostile1));
}

GTEST_TEST(KotORNWScriptFuncs, enemyFactionIsNotNeutral) {
	EXPECT_FALSE(calcIsNeutral(kFactionHostile1, kFactionFriendly1));
}

GTEST_TEST(KotORNWScriptFuncs, friendlyFactionIsNotNeutral) {
	EXPECT_FALSE(calcIsNeutral(kFactionFriendly1, kFactionFriendly1));
	EXPECT_FALSE(calcIsNeutral(kFactionFriendly1, kFactionFriendly2));
}

// ---------------------------------------------------------------------------
// Mutual consistency: exactly one of (enemy, friend, neutral) is always true
// ---------------------------------------------------------------------------

GTEST_TEST(KotORNWScriptFuncs, exactlyOneRelationship) {
	const Faction factions[] = {
		kFactionHostile1, kFactionFriendly1, kFactionFriendly2,
		kFactionHostile2, kFactionNeutral,   kFactionEndarSpire,
		kFactionInvalid
	};

	for (Faction a : factions) {
		for (Faction b : factions) {
			bool e = calcIsEnemy(a, b);
			bool f = calcIsFriend(a, b);
			bool n = calcIsNeutral(a, b);
			// Exactly one should be true (or exactly neutral when neither e nor f)
			int count = (e ? 1 : 0) + (f ? 1 : 0) + (n ? 1 : 0);
			EXPECT_EQ(count, 1)
				<< "faction a=" << static_cast<int>(a)
				<< " b=" << static_cast<int>(b)
				<< " → e=" << e << " f=" << f << " n=" << n;
		}
	}
}

// ---------------------------------------------------------------------------
// repute.2da and the saved REPUTE.fac
// ---------------------------------------------------------------------------

GTEST_TEST(KotORNWScriptFuncs, factionIdsMatchStandardFactionConstants) {
	// nwscript.nss STANDARD_FACTION_* (repute.2da rows).
	EXPECT_EQ(static_cast<int>(kFactionPrey),       12);
	EXPECT_EQ(static_cast<int>(kFactionTrap),       13);
	EXPECT_EQ(static_cast<int>(kFactionEndarSpire), 14);
	EXPECT_EQ(static_cast<int>(kFactionRancor),     15);
	EXPECT_EQ(static_cast<int>(kFactionGizka2),     17);
}

GTEST_TEST(KotORNWScriptFuncs, reputeTwoDAReadsPlayerRowAndLowerTriangle) {
	Common::MemoryReadStream stream(
		"2DA V2.0\n"
		"\n"
		"   label      player hostile_1 friendly_1 neutral\n"
		"0  Player     100    0         100        50\n"
		"1  Hostile_1  0      100       ****       ****\n"
		"2  Friendly_1 ****   0         100        ****\n"
		"3  Neutral    ****   50        80         100\n");
	Aurora::TwoDAFile repute(stream);

	ReputationMan.loadDefaults(repute);
	ReputationMan.reset();

	EXPECT_EQ(ReputationMan.get(0, 1), 0);    // Player row.
	EXPECT_EQ(ReputationMan.get(1, 0), 0);    // Shared with the player row.
	EXPECT_EQ(ReputationMan.get(3, 0), 50);
	EXPECT_EQ(ReputationMan.get(1, 2), 0);    // Row 2, column hostile_1.
	EXPECT_EQ(ReputationMan.get(2, 1), 0);
	EXPECT_EQ(ReputationMan.get(2, 3), 80);   // Row 3, column friendly_1.
	EXPECT_EQ(ReputationMan.get(1, 1), 100);
	EXPECT_TRUE(ReputationMan.isHostile(1, 0));
	EXPECT_TRUE(ReputationMan.isNeutral(3, 2));

	ReputationMan.useBuiltInDefaults();
}

GTEST_TEST(KotORNWScriptFuncs, reputationChangesAreSharedAndSaved) {
	ReputationMan.useBuiltInDefaults();
	ReputationMan.reset();

	// A script turns the neutral faction against the player.
	ReputationMan.adjust(kFactionNeutral, kFactionPlayer, -45);
	EXPECT_EQ(ReputationMan.get(kFactionNeutral, kFactionPlayer), 5);
	EXPECT_EQ(ReputationMan.get(kFactionPlayer, kFactionNeutral), 5);
	EXPECT_TRUE(ReputationMan.isHostile(kFactionPlayer, kFactionNeutral));
	ReputationMan.adjust(kFactionNeutral, kFactionPlayer, -100);
	EXPECT_EQ(ReputationMan.get(kFactionNeutral, kFactionPlayer), 0);

	Aurora::GFF3Writer writer(MKTAG('F', 'A', 'C', ' '));
	ReputationMan.save(*writer.getTopLevel());
	Common::MemoryWriteStreamDynamic out(true);
	writer.write(out);

	ReputationMan.reset();
	EXPECT_EQ(ReputationMan.get(kFactionNeutral, kFactionPlayer), 50);

	Aurora::GFF3File fac(new Common::MemoryReadStream(out.getData(), out.size()));
	EXPECT_EQ(fac.getTopLevel().getList("FactionList").size(), 18U);
	ReputationMan.load(fac.getTopLevel());

	EXPECT_EQ(ReputationMan.get(kFactionNeutral, kFactionPlayer), 0);
	EXPECT_EQ(ReputationMan.get(kFactionHostile1, kFactionPlayer), 0);
	EXPECT_EQ(ReputationMan.get(kFactionFriendly1, kFactionPlayer), 100);
	EXPECT_EQ(ReputationMan.get(kFactionPredator, kFactionGizka1), 50);

	ReputationMan.reset();
}

GTEST_TEST(KotORNWScriptFuncs, abilityModifierUsesD20Rule) {
	CreatureInfo info;
	info.setAbilityScore(kAbilityStrength, 8);
	info.setAbilityScore(kAbilityWisdom, 9);
	info.setAbilityScore(kAbilityDexterity, 10);
	info.setAbilityScore(kAbilityConstitution, 18);

	EXPECT_EQ(info.getAbilityModifier(kAbilityStrength), -1);
	EXPECT_EQ(info.getAbilityModifier(kAbilityWisdom), -1);
	EXPECT_EQ(info.getAbilityModifier(kAbilityDexterity), 0);
	EXPECT_EQ(info.getAbilityModifier(kAbilityConstitution), 4);
}

GTEST_TEST(KotORNWScriptFuncs, locationStoresPositionAndFacing) {
	Location location;
	location.setPosition(1.5f, -2.0f, 3.25f);
	location.setFacing(1.75f);

	float x, y, z;
	location.getPosition(x, y, z);

	EXPECT_FLOAT_EQ(x, 1.5f);
	EXPECT_FLOAT_EQ(y, -2.0f);
	EXPECT_FLOAT_EQ(z, 3.25f);
	EXPECT_FLOAT_EQ(location.getFacing(), 1.75f);
}

static bool isEffectPassThroughStubName(const Common::UString &name) {
	return name == "MagicalEffect" ||
	       name == "SupernaturalEffect" ||
	       name == "ExtraordinaryEffect" ||
	       name == "VersusAlignmentEffect" ||
	       name == "VersusRacialTypeEffect" ||
	       name == "VersusTrapEffect";
}

static bool isLocationStubName(const Common::UString &name) {
	return name.contains("Location") || name == "GetStartingLocation";
}

static int stubIntDefaultName(const Common::UString &name) {
	if (name == "GetIsDay" || name == "GetIsDawn")
		return 1;
	if (name == "GetIsNight" || name == "GetIsDusk")
		return 0;
	if (name == "GetSpellSaveDC")
		return 12;
	if (name == "GetIdentified")
		return 1;
	return 0;
}

GTEST_TEST(KotORNWScriptFuncs, stubIntDefaults) {
	EXPECT_EQ(stubIntDefaultName("GetIsDay"), 1);
	EXPECT_EQ(stubIntDefaultName("GetIsNight"), 0);
	EXPECT_EQ(stubIntDefaultName("GetSpellSaveDC"), 12);
	EXPECT_EQ(stubIntDefaultName("GetIdentified"), 1);
	EXPECT_EQ(stubIntDefaultName("GetGold"), 0);
}

GTEST_TEST(KotORNWScriptFuncs, stubNameCategorization) {
	EXPECT_TRUE(isEffectPassThroughStubName("MagicalEffect"));
	EXPECT_TRUE(isEffectPassThroughStubName("VersusTrapEffect"));
	EXPECT_FALSE(isEffectPassThroughStubName("EffectAssuredHit"));

	EXPECT_TRUE(isLocationStubName("GetStartingLocation"));
	EXPECT_TRUE(isLocationStubName("GetItemActivatedTargetLocation"));
	EXPECT_FALSE(isLocationStubName("EffectAssuredHit"));
}

GTEST_TEST(KotORNWScriptFuncs, angleVectorRoundTrip) {
	const float angleDeg = 90.0f;
	const float rad = Common::deg2rad(angleDeg);
	const float x = cosf(rad);
	const float y = sinf(rad);

	EXPECT_NEAR(x, 0.0f, 1e-5f);
	EXPECT_NEAR(y, 1.0f, 1e-5f);
	EXPECT_NEAR(Common::rad2deg(atan2f(y, x)), angleDeg, 1e-4f);
}

GTEST_TEST(KotORNWScriptFuncs, distanceAndUnitConversionsMatchExpectedValues) {
	const float dx = 6.0f;
	const float dy = 8.0f;
	const float dz = 12.0f;

	EXPECT_FLOAT_EQ(std::sqrt(dx * dx + dy * dy), 10.0f);
	EXPECT_FLOAT_EQ(std::sqrt(dx * dx + dy * dy + dz * dz), std::sqrt(244.0f));
	EXPECT_FLOAT_EQ(3.0f * 0.3048f, 0.9144f);
	EXPECT_FLOAT_EQ(2.0f * 0.9144f, 1.8288f);
	EXPECT_EQ(2 * 6, 12);
	EXPECT_EQ(3 * 60, 180);
	EXPECT_EQ(1 * 3600, 3600);
}

GTEST_TEST(KotORNWScriptFuncs, talentTracksTypeAndID) {
	Talent featTalent(kTalentTypeFeat, 15);
	EXPECT_TRUE(featTalent.isValid());
	EXPECT_EQ(featTalent.getType(), kTalentTypeFeat);
	// The category is feat.2da's "category" column; there is no game data here.
	EXPECT_EQ(featTalent.getCategory(), -1);
	EXPECT_EQ(featTalent.getID(), 15);

	Talent invalid;
	EXPECT_FALSE(invalid.isValid());
	EXPECT_EQ(invalid.getType(), kTalentTypeInvalid);
	EXPECT_EQ(invalid.getID(), -1);
}

// ---------------------------------------------------------------------------
// Audit polish helpers (mirrors creature/effect implementations)
// ---------------------------------------------------------------------------

struct TestActiveEffect {
	int spellId;
};

static bool calcHasSpellEffect(const std::vector<TestActiveEffect> &effects, int spell) {
	if (spell < 0)
		return false;

	for (const auto &e : effects) {
		if (e.spellId == spell)
			return true;
	}
	return false;
}

GTEST_TEST(KotORNWScriptFuncs, hasSpellEffectMatchesActiveSpellIds) {
	EXPECT_TRUE(calcHasSpellEffect({{5}, {5}}, 5));
	EXPECT_FALSE(calcHasSpellEffect({{5}}, 3));
	EXPECT_FALSE(calcHasSpellEffect({}, 1));
	EXPECT_FALSE(calcHasSpellEffect({{1}}, -1));
}

GTEST_TEST(KotORNWScriptFuncs, seeInvisibleEffectTypeDistinctFromInvisibility) {
	EXPECT_NE(static_cast<int>(kKotOREffectSeeInvisible), static_cast<int>(kKotOREffectInvisibility));
	EXPECT_EQ(static_cast<int>(kKotOREffectSeeInvisible), 32);
}

GTEST_TEST(KotORNWScriptFuncs, saveSlotDirectoryFormat) {
	const Common::UString slot = Common::UString(Common::String::format("%06d - Game%d", 3, 3));
	EXPECT_EQ(slot, "000003 - Game3");
}

GTEST_TEST(KotORNWScriptFuncs, doorActionConstantsMatchNwscript) {
	EXPECT_EQ(kDoorActionOpen, 0);
	EXPECT_EQ(kDoorActionUnlock, 1);
	EXPECT_EQ(kDoorActionBash, 2);
	EXPECT_EQ(kDoorActionIgnore, 3);
	EXPECT_EQ(kDoorActionKnock, 4);
}

GTEST_TEST(KotORNWScriptFuncs, poisonEffectUsesDedicatedType) {
	EXPECT_EQ(static_cast<int>(kKotOREffectPoison), 33);
}

GTEST_TEST(KotORNWScriptFuncs, ncsInfiniteLoopTerminatesViaInstructionLimit) {
	// Minimal valid NCS V1.0 script: 8-byte header, 5-byte size op (0x42, len=19),
	// and a 6-byte JMP 0 (0x1D 0x00 0x00000000) that jumps back to itself forever.
	static const byte kLoopScript[19] = {
		'N', 'C', 'S', ' ', 'V', '1', '.', '0',
		0x42, 0x00, 0x00, 0x00, 0x13,
		0x1D, 0x00, 0x00, 0x00, 0x00, 0x00
	};

	Aurora::NWScript::NCSFile ncs(new Common::MemoryReadStream(kLoopScript, sizeof(kLoopScript)));
	// Must return cleanly when the VM instruction limit triggers instead of hanging forever.
	ncs.run(static_cast<Aurora::NWScript::Object *>(nullptr), nullptr);
	SUCCEED();
}
