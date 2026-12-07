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
 *  Abstract creature information in KotOR games.
 */

#ifndef ENGINES_KOTORBASE_CREATUREINFO_H
#define ENGINES_KOTORBASE_CREATUREINFO_H

#include <vector>

#include "src/common/types.h"

#include "src/engines/kotorbase/types.h"
#include "src/engines/kotorbase/inventory.h"

namespace Aurora {
class GFF3Struct;
class GFF3WriterStruct;
}

namespace Engines {

namespace KotORBase {

/** True for base Jedi classes and prestige Force-using classes. */
bool isJediClass(Class charClass);

/** Map prestige Jedi classes to their base class for feats, skills, and saves. */
Class progressionClass(Class charClass);

class CharacterGenerationInfo;

class CreatureInfo {
public:
	CreatureInfo();
	CreatureInfo(const Aurora::GFF3Struct &gff);
	CreatureInfo(const CharacterGenerationInfo &info);
	CreatureInfo(const CreatureInfo &other);

	CreatureInfo &operator=(const CreatureInfo &other);

	void save(Aurora::GFF3WriterStruct &gff) const;
	void read(const Aurora::GFF3Struct &gff);

	// Class levels

	struct ClassLevel {
		Class characterClass;
		int level;

		ClassLevel();
		ClassLevel(const ClassLevel &other);

		ClassLevel &operator=(const ClassLevel &other);
	};

	int getClassLevel(Class charClass) const;
	Class getClassByPosition(int position) const;
	int getLevelByPosition(int position) const;
	int getNumClasses() const;
	/** Increment the level of the given class by 1 (adds a new ClassLevel entry if needed). */
	void incrementClassLevel(Class charClass);

	/** Return the class that was most recently added/leveled. */
	Class getLatestClass() const;

	/** Compute the total Base Attack Bonus from all class levels (KOTOR d20 rules). */
	int getBAB() const;

	/** Compute the total saving throw bonus for the given category (Class base + Ability mod). */
	int getSavingThrowBonus(SavingThrow type) const;

	/** Return true if the creature has any Jedi class levels. */
	bool isJedi() const;

	// Abilities

	struct Abilities {
		uint32_t strength { 0 };
		uint32_t dexterity { 0 };
		uint32_t constitution { 0 };
		uint32_t intelligence { 0 };
		uint32_t wisdom { 0 };
		uint32_t charisma { 0 };

		Abilities() = default;
		Abilities(const Abilities &other);

		Abilities &operator=(const Abilities &other);
	};

	int getAbilityScore(Ability ability) const;
	int getAbilityModifier(Ability ability) const;

	void setAbilityScore(Ability ability, uint32_t score);

	// Skills

	struct Skills {
		uint32_t computerUse { 0 };
		uint32_t demolitions { 0 };
		uint32_t stealth { 0 };
		uint32_t awareness { 0 };
		uint32_t persuade { 0 };
		uint32_t repair { 0 };
		uint32_t security { 0 };
		uint32_t treatInjury { 0 };

		Skills() = default;
		Skills(const Skills &other);

		Skills &operator=(const Skills &other);
	};

	int getSkillRank(Skill skill) const;

	void setSkillRank(Skill skill, uint32_t rank);

	// Force Points

	uint32_t getForcePoints() const;
	uint32_t getMaxForcePoints() const;
	void setForcePoints(uint32_t fp);
	void setMaxForcePoints(uint32_t fp);

	// Feats

	void addFeat(uint32_t feat);
	bool hasFeat(uint32_t feat) const;
	int  getFeatRank(uint32_t feat) const;
	const std::vector<uint32_t> &getFeats() const;

	// Force Powers

	void addForcePower(uint32_t power);
	bool hasForcePower(uint32_t power) const;
	const std::vector<uint32_t> &getForcePowers() const;

	// Inventory

	Inventory &getInventory();
	const Inventory &getInventory() const;

	void addInventoryItem(const Common::UString &tag, int count = 1);
	void removeInventoryItem(const Common::UString &tag, int count = 1);

	// Equipment

	const Common::UString &getEquippedItem(InventorySlot slot) const;

	bool isInventorySlotEquipped(InventorySlot slot) const;
	const std::map<InventorySlot, Common::UString> &getEquipment() const;

	void equipItem(const Common::UString &tag, InventorySlot slot);
	void unequipInventorySlot(InventorySlot slot);

	// Loot

	/** Whether items of template @p tag are left as loot when the creature dies:
	 *  the "Dropable" its item lists gave them, else the item template's. */
	bool isItemDroppable(const Common::UString &tag) const;
	void setItemDroppable(const Common::UString &tag, bool droppable);
	/** Take the "Dropable" flags of an ItemList / Equip_ItemList (@p tagField
	 *  names the template field); entries without one keep the template's. */
	void readDroppableFlags(const Aurora::GFF3List &list, const char *tagField);

	/** Save / restore what the creature carries: gold, items, equipment and
	 *  their loot flags (corpses keep what was taken from them). */
	void saveCarried(Aurora::GFF3WriterStruct &gff) const;
	void readCarried(const Aurora::GFF3Struct &gff);

	// Alignment
	int getAlignment() const;
	void setAlignment(int alignment);
	/** AdjustAlignment: shift by @p shift points towards @p alignment
	 *  (ALIGNMENT_LIGHT_SIDE, ALIGNMENT_DARK_SIDE, or ALIGNMENT_NEUTRAL:
	 *  towards 50, but not beyond). */
	void adjustAlignment(int alignment, int shift);

	// Hit Points (persisted in saves; optional for new characters)
	int getCurrentHitPoints() const;
	int getMaxHitPoints() const;
	bool hasHitPoints() const;
	void setHitPoints(int current, int max);

	// Experience (persisted in party/PC saves)
	int getExperience() const;
	void setExperience(int xp);

	// Active EffectDisguise appearance (persisted across module transitions & saves, e.g. Manaan envirosuit)
	int getDisguiseAppearance() const;
	void setDisguiseAppearance(int appearance);

private:
	std::vector<ClassLevel> _levels;
	Abilities _abilities;
	Skills _skills;
	Inventory _inventory;
	std::map<InventorySlot, Common::UString> _equipment;
	std::map<Common::UString, bool> _droppableItems; ///< Loot flags the item lists gave.
	std::vector<uint32_t> _feats;
	std::vector<uint32_t> _forcePowers;

	uint32_t _forcePointsCurrent { 0 };
	uint32_t _forcePointsMax     { 0 };
	int      _alignment          { 50 }; // Neutral by default
	int      _currentHitPoints   { 0 };
	int      _maxHitPoints       { 0 };
	bool     _hasHitPoints       { false };
	int      _experience         { 0 };
	int      _disguiseAppearance { -1 };

	void saveAbilities(Aurora::GFF3WriterStruct &gff) const;
	void loadAbilities(const Aurora::GFF3Struct &gff);

	void saveSkills(Aurora::GFF3WriterStruct &gff) const;
	void loadSkills(const Aurora::GFF3Struct &gff);

	void loadClassLevels(const Aurora::GFF3Struct &gff);
	void loadFeats(const Aurora::GFF3Struct &gff);
	void loadForcePowers(const Aurora::GFF3Struct &gff);
	/** Known Force powers from a blueprint's ClassList[].KnownList0[].Spell. */
	void loadKnownPowers(const Aurora::GFF3Struct &gff);
};

/** The nAlignment of AdjustAlignment (ALIGNMENT_* in nwscript.nss). */
enum AlignmentDirection {
	kAlignmentAll       = 0,
	kAlignmentNeutral   = 1,
	kAlignmentLightSide = 2,
	kAlignmentDarkSide  = 3
};

/** An alignment value (0 dark to 100 light) after AdjustAlignment's shift. */
int shiftAlignment(int value, int alignment, int shift);

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_CREATUREINFO_H
