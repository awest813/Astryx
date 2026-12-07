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
 *  Shared population logic for KotOR character profile menus.
 */

#include <limits>

#include "src/common/util.h"
#include "src/common/strutil.h"

#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/levelup.h"

#include "src/engines/kotorbase/gui/gui.h"
#include "src/engines/kotorbase/gui/guiskilltags.h"

namespace Engines {

namespace KotORBase {

void GUI::setStatPair(const char *primaryTag, const char *legacyTag, const Common::UString &text) {
	setWidgetText(primaryTag, text);
	if (legacyTag)
		setWidgetText(legacyTag, text);
}

void GUI::setStatPairMany(const char *const *tags, size_t count, const Common::UString &text) {
	for (size_t i = 0; i < count; ++i) {
		if (tags[i])
			setWidgetText(tags[i], text);
	}
}

void GUI::populateCharacterSheet(Creature &creature) {
	const CreatureInfo &info = creature.getCreatureInfo();
	const Common::UString levelText = Common::composeString(creature.getHitDice());

	setWidgetText("LBL_NAME", creature.getName());
	setWidgetText("LBL_LEVEL_VAL", levelText);

	const int numClasses = info.getNumClasses();
	for (int i = 0; i < 2; ++i) {
		const Common::UString index = Common::composeString(i + 1);
		if (i < numClasses) {
			setWidgetText("LBL_CLASS" + index, getClassDisplayName(info.getClassByPosition(i)));
			setWidgetText("LBL_LEVEL" + index, Common::composeString(info.getLevelByPosition(i)));
		} else {
			setWidgetText("LBL_CLASS" + index, "");
			setWidgetText("LBL_LEVEL" + index, "");
		}
	}

	const Common::UString vitality = Common::composeString(creature.getCurrentHitPoints())
	                               + "/" + Common::composeString(creature.getMaxHitPoints());
	static const char *const kVitLabels[] = { "LBL_VITALITY_STAT", "LBL_VIT_VAL", "VIT_VAL_LBL" };
	setStatPairMany(kVitLabels, 3, vitality);

	static const char *const kDefLabels[] = { "LBL_DEFENSE_STAT", "LBL_DEF_VAL", "DEF_VAL_LBL" };
	setStatPairMany(kDefLabels, 3, Common::composeString(creature.getAC()));

	const int fort = creature.getSavingThrowBonus(kSavingThrowFortitude);
	const int refl = creature.getSavingThrowBonus(kSavingThrowReflex);
	const int will = creature.getSavingThrowBonus(kSavingThrowWill);

	static const char *const kFortLabels[] = { "LBL_FORTITUDE_STAT", "LBL_FORT_VAL", "FORT_VAL_LBL" };
	static const char *const kReflLabels[] = { "LBL_REFLEX_STAT",    "LBL_REFL_VAL", "REFL_VAL_LBL" };
	static const char *const kWillLabels[] = { "LBL_WILL_STAT",      "LBL_WILL_VAL", "WILL_VAL_LBL" };
	setStatPairMany(kFortLabels, 3, Common::composeString(fort));
	setStatPairMany(kReflLabels, 3, Common::composeString(refl));
	setStatPairMany(kWillLabels, 3, Common::composeString(will));

	static const struct {
		Ability ability;
		const char *valTag;
		const char *modTag;
	} kCharAbilityTags[] = {
		{ kAbilityStrength,     "LBL_STR", "LBL_STR_MOD" },
		{ kAbilityDexterity,    "LBL_DEX", "LBL_DEX_MOD" },
		{ kAbilityConstitution, "LBL_CON", "LBL_CON_MOD" },
		{ kAbilityIntelligence, "LBL_INT", "LBL_INT_MOD" },
		{ kAbilityWisdom,       "LBL_WIS", "LBL_WIS_MOD" },
		{ kAbilityCharisma,     "LBL_CHA", "LBL_CHA_MOD" },
	};
	for (size_t i = 0; i < ARRAYSIZE(kCharAbilityTags); ++i) {
		setWidgetText(kCharAbilityTags[i].valTag, Common::composeString(info.getAbilityScore(kCharAbilityTags[i].ability)));
		setWidgetText(kCharAbilityTags[i].modTag, formatAbilityModifier(info.getAbilityModifier(kCharAbilityTags[i].ability)));
	}

	const Common::UString xp = Common::composeString(creature.getCurrentXP());
	static const char *const kXPLabels[] = { "LBL_EXPERIENCE_STAT", "LBL_XP_VAL", "XP_VAL_LBL", "LBL_XP" };
	setStatPairMany(kXPLabels, 4, xp);

	// XP for the next level (exptable.2da); blank at the level cap.
	const int neededXP = levelUpThreshold(creature.getHitDice());
	setWidgetText("LBL_NEEDED_XP", (neededXP < std::numeric_limits<int>::max()) ?
	                               Common::composeString(neededXP) : Common::UString());

	if (info.isJedi()) {
		const Common::UString forcePoints = Common::composeString(creature.getForcePoints())
		                                  + "/" + Common::composeString(creature.getMaxForcePoints());
		static const char *const kForceLabels[] = { "LBL_FORCE_STAT", "LBL_FORCE_VAL", "FORCE_VAL_LBL", "FP_VAL_LBL" };
		setStatPairMany(kForceLabels, 4, forcePoints);
	} else {
		setWidgetText("LBL_FORCE_STAT", "0/0");
	}

	setWidgetText("LBL_BAB_VAL", Common::composeString(creature.getBAB()));
	setWidgetText("BAB_VAL_LBL", Common::composeString(creature.getBAB()));
}

void GUI::populateAbilitiesSheet(Creature &creature) {
	const CreatureInfo &info = creature.getCreatureInfo();

	static const struct {
		Ability ability;
		const char *pointTag;
		const char *valTag;
		const char *modTag;
		const char *legacyPointTag;
	} kAbilityTags[] = {
		{ kAbilityStrength,     "STR_POINTS_BTN", "STR_VAL_BTN", "STR_MOD_BTN", "BTN_STR_PLUS"  },
		{ kAbilityDexterity,    "DEX_POINTS_BTN", "DEX_VAL_BTN", "DEX_MOD_BTN", "BTN_DEX_PLUS"  },
		{ kAbilityConstitution, "CON_POINTS_BTN", "CON_VAL_BTN", "CON_MOD_BTN", "BTN_CON_PLUS"  },
		{ kAbilityIntelligence, "INT_POINTS_BTN", "INT_VAL_BTN", "INT_MOD_BTN", "BTN_INT_PLUS"  },
		{ kAbilityWisdom,       "WIS_POINTS_BTN", "WIS_VAL_BTN", "WIS_MOD_BTN", "BTN_WIS_PLUS"  },
		{ kAbilityCharisma,     "CHA_POINTS_BTN", "CHA_VAL_BTN", "CHA_MOD_BTN", "BTN_CHA_PLUS"  },
	};

	for (size_t i = 0; i < ARRAYSIZE(kAbilityTags); ++i) {
		const Common::UString score = Common::composeString(info.getAbilityScore(kAbilityTags[i].ability));
		const Common::UString mod = formatAbilityModifier(info.getAbilityModifier(kAbilityTags[i].ability));

		const char *const scoreTags[] = {
			kAbilityTags[i].pointTag, kAbilityTags[i].valTag, kAbilityTags[i].legacyPointTag
		};
		setStatPairMany(scoreTags, 3, score);
		setWidgetText(kAbilityTags[i].modTag, mod);
	}

	for (size_t i = 0; i < kSkillWidgetTagCount; ++i) {
		const Common::UString rank = Common::composeString(info.getSkillRank(kSkillWidgetTags[i].skill));
		setStatPair(kSkillWidgetTags[i].pointTag, kSkillWidgetTags[i].legacyPointTag, rank);
	}
}

} // End of namespace KotORBase

} // End of namespace Engines
