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
 *  Can a creature equip an item? Its proficiency feats and use limits.
 *
 *  As KotOR.js (engine/menu/action-menu-usable-pure.ts, CanEquipItem):
 *  the base item's reqfeat0-4, then the item's use limitation properties
 *  (alignment, class, race, feat), and baseitems.2da's droidorhuman and
 *  denysubrace. The minimum level and weapon size checks aren't covered.
 */

#ifndef ENGINES_KOTORBASE_ITEMUSABILITY_H
#define ENGINES_KOTORBASE_ITEMUSABILITY_H

#include <functional>
#include <vector>

#include "src/common/types.h"

#include "src/engines/kotorbase/types.h"

namespace Engines {

namespace KotORBase {

/** The feat that lifts every proficiency and use limit. */
static const uint32_t kFeatProficiencyAll = 93;

/** A CastSpell subtype that lifts droidorhuman. */
static const int kCastSpellSkipDroidOrHuman  = 0x81;

struct ItemUseProperty {
	int type { 0 };
	int subtype { 0 };
	bool useable { true };
};

struct ItemRequirements {
	int equipableSlots { 0 };
	std::vector<int> requiredFeats;   ///< baseitems.2da reqfeat0-4; -1 for none.
	int droidOrHuman { 0 };           ///< 0 anyone, 1 humans, 2 droids.
	int denySubrace { 0 };            ///< A mask of subraces.
	std::vector<ItemUseProperty> properties;
};

struct ItemUser {
	std::function<bool(uint32_t)> hasFeat;
	std::vector<int> classes;
	int race { 0 };
	int subrace { 0 };
	int goodEvil { 50 };
};

/** 1 neutral, 2 light, 3 dark, as the use limitation's alignment subtypes. */
int getSimpleAlignment(int goodEvil);

bool canEquipItem(const ItemRequirements &item, const ItemUser &user);

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_ITEMUSABILITY_H
