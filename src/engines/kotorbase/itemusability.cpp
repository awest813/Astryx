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
 */

#include "src/engines/kotorbase/types.h"
#include "src/engines/kotorbase/itemusability.h"

namespace Engines {

namespace KotORBase {

int getSimpleAlignment(int goodEvil) {
	if (goodEvil < 41)
		return 3;

	return (goodEvil > 59) ? 2 : 1;
}

static bool hasProperty(const ItemRequirements &item, int type) {
	for (const ItemUseProperty &prop : item.properties)
		if (prop.useable && (prop.type == type))
			return true;

	return false;
}

static bool checkProficiencies(const ItemRequirements &item, const ItemUser &user, bool all) {
	if (item.equipableSlots == 0)
		return false;
	if (all)
		return true;

	for (int feat : item.requiredFeats)
		if ((feat >= 0) && !(user.hasFeat && user.hasFeat(static_cast<uint32_t>(feat))))
			return false;

	return true;
}

static bool checkAlignment(const ItemRequirements &item, const ItemUser &user, bool all) {
	if (!hasProperty(item, kItemPropertyUseLimitAlign) || all)
		return true;

	const int alignment = getSimpleAlignment(user.goodEvil);
	for (const ItemUseProperty &prop : item.properties)
		if (prop.useable && (prop.type == kItemPropertyUseLimitAlign) && ((prop.subtype & 0xFF) != alignment))
			return false;

	return true;
}

static bool checkClass(const ItemRequirements &item, const ItemUser &user, bool all) {
	if (!hasProperty(item, kItemPropertyUseLimitClass) || all)
		return true;

	// Any of the creature's classes will do.
	for (const ItemUseProperty &prop : item.properties) {
		if (!prop.useable || (prop.type != kItemPropertyUseLimitClass))
			continue;

		for (int c : user.classes)
			if ((c & 0xFF) == (prop.subtype & 0xFF))
				return true;
	}

	return false;
}

static bool checkRace(const ItemRequirements &item, const ItemUser &user) {
	bool skipDroidOrHuman = false;
	for (const ItemUseProperty &prop : item.properties)
		if (prop.useable && (prop.type == kItemPropertyCastSpell) && ((prop.subtype & 0xFF) == kCastSpellSkipDroidOrHuman))
			skipDroidOrHuman = true;

	if (!skipDroidOrHuman) {
		if ((item.droidOrHuman == 1) && (user.race != kRaceHuman))
			return false;
		if ((item.droidOrHuman == 2) && (user.race != kRaceDroid))
			return false;
	}

	if ((item.denySubrace != 0) && ((item.denySubrace & (1 << (user.subrace & 31))) != 0))
		return false;

	if (!hasProperty(item, kItemPropertyUseLimitRace))
		return true;

	for (const ItemUseProperty &prop : item.properties)
		if (prop.useable && (prop.type == kItemPropertyUseLimitRace) && ((prop.subtype & 0xFF) == (user.race & 0xFF)))
			return true;

	return false;
}

static bool checkFeats(const ItemRequirements &item, const ItemUser &user, bool all) {
	if (!hasProperty(item, kItemPropertyUseLimitFeat) || all)
		return true;

	for (const ItemUseProperty &prop : item.properties)
		if (prop.useable && (prop.type == kItemPropertyUseLimitFeat) &&
		    !(user.hasFeat && user.hasFeat(static_cast<uint32_t>(prop.subtype))))
			return false;

	return true;
}

bool canEquipItem(const ItemRequirements &item, const ItemUser &user) {
	const bool all = user.hasFeat && user.hasFeat(kFeatProficiencyAll);

	return checkProficiencies(item, user, all) &&
	       checkAlignment(item, user, all) &&
	       checkClass(item, user, all) &&
	       checkRace(item, user) &&
	       checkFeats(item, user, all);
}

} // End of namespace KotORBase

} // End of namespace Engines
