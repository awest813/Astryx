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
 *  Star Wars: Knights of the Old Republic engine functions messing with objects.
 */

// TODO: check what happens on using invalid objects.

#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "src/common/maths.h"

#include "src/common/util.h"

#include "src/aurora/nwscript/functioncontext.h"
#include "src/aurora/nwscript/objectman.h"

#include "src/engines/kotorbase/types.h"
#include "src/engines/kotorbase/object.h"
#include "src/engines/kotorbase/placeable.h"
#include "src/engines/kotorbase/store.h"
#include "src/engines/kotorbase/situated.h"
#include "src/engines/kotorbase/trigger.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/objectcontainer.h"
#include "src/engines/kotorbase/location.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/game.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/creaturesearch.h"
#include "src/engines/kotorbase/effect.h"

#include "src/engines/kotorbase/reputation.h"

#include "src/engines/kotorbase/script/functions.h"

namespace Engines {

namespace KotORBase {

namespace {

float distanceSquared(float x1, float y1, float z1, float x2, float y2, float z2) {
	const float dx = x1 - x2;
	const float dy = y1 - y2;
	const float dz = z1 - z2;
	return dx * dx + dy * dy + dz * dz;
}

using ObjectDistance = std::pair<float, Object *>;

void collectObjectsByType(uint32_t typeFilter, float tx, float ty, float tz,
                          Object *exclude, Module &module,
                          std::vector<ObjectDistance> &matches) {
	for (int bit = 1; bit < static_cast<int>(kObjectTypeMAX); bit <<= 1) {
		if (!(typeFilter & bit))
			continue;

		std::unique_ptr<Aurora::NWScript::ObjectSearch> search(
			module.findObjectsByType(static_cast<ObjectType>(bit)));

		Aurora::NWScript::Object *raw = nullptr;
		while ((raw = search->next())) {
			Object *obj = ObjectContainer::toObject(raw);
			if (!obj || obj == exclude)
				continue;

			float x, y, z;
			obj->getPosition(x, y, z);
			matches.emplace_back(distanceSquared(tx, ty, tz, x, y, z), obj);
		}
	}
}

void collectObjectsByTag(const Common::UString &tag, float tx, float ty, float tz,
                         Object *exclude, Module &module,
                         std::vector<ObjectDistance> &matches) {
	if (tag.empty())
		return;

	std::unique_ptr<Aurora::NWScript::ObjectSearch> search(module.findObjectsByTag(tag));

	Aurora::NWScript::Object *raw = nullptr;
	while ((raw = search->next())) {
		Object *obj = ObjectContainer::toObject(raw);
		if (!obj || obj == exclude)
			continue;

		float x, y, z;
		obj->getPosition(x, y, z);
		matches.emplace_back(distanceSquared(tx, ty, tz, x, y, z), obj);
	}
}

Object *nthNearest(std::vector<ObjectDistance> &matches, size_t nth) {
	if (matches.empty() || nth >= matches.size())
		return nullptr;

	std::sort(matches.begin(), matches.end(),
	          [](const ObjectDistance &a, const ObjectDistance &b) {
		          return a.first < b.first;
	          });

	return matches[nth].second;
}

} // anonymous namespace

void Functions::getClickingObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = ctx.getTriggerer();
}

/** A trigger remembers who last entered/left it, also for scripts it runs
 *  later (ExecuteScript, its heartbeat); elsewhere it's the triggerer. */
static Aurora::NWScript::Object *getLastTriggerOccupant(Aurora::NWScript::FunctionContext &ctx, bool entered) {
	Trigger *trigger = dynamic_cast<Trigger *>(ctx.getCaller());
	if (trigger) {
		const uint32_t id = entered ? trigger->getLastEnteredID() : trigger->getLastExitedID();
		Aurora::NWScript::Object *object = (id != 0) ? ObjectMan.findObject(id) : nullptr;
		if (object)
			return object;
	}

	return ctx.getTriggerer();
}

void Functions::getEnteringObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getLastTriggerOccupant(ctx, true);
}

void Functions::getExitingObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getLastTriggerOccupant(ctx, false);
}

void Functions::getIsObjectValid(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getParamObject(ctx, 0) != 0;
}

void Functions::getIsPC(Aurora::NWScript::FunctionContext &ctx) {
	// The player character, or the party member the player controls instead.
	Aurora::NWScript::Object *object = getParamObject(ctx, 0);
	const Creature *leader = _game->getModule().getPartyLeader();

	ctx.getReturn() = (KotORBase::ObjectContainer::toPC(object) != 0) ||
	                  (object && (object == static_cast<const Aurora::NWScript::Object *>(leader)));
}

void Functions::getObjectByTag(Aurora::NWScript::FunctionContext &ctx) {
	Common::UString name = ctx.getParams()[0].getString();
	int nth = ctx.getParams()[1].getInt();

	std::unique_ptr<Aurora::NWScript::ObjectSearch> search(_game->getModule().findObjectsByTag(name));
	for (int i = 0; i < nth; ++i) {
		search->next();
	}

	ctx.getReturn() = search->get();
}

void Functions::getMinOneHP(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();

	Object *kotorObject = ObjectContainer::toObject(object);

	if (!kotorObject) {
		warning("Functions::getMinOneHP(): invalid object");
		ctx.getReturn() = 0;
		return;
	}

	ctx.getReturn() = kotorObject->getMinOneHitPoints();
}

void Functions::setMinOneHP(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();
	bool enabled = ctx.getParams()[1].getInt();

	Object *kotorObject = ObjectContainer::toObject(object);

	if (!kotorObject) {
		warning("Functions::setMinOneHP(): invalid object");
		return;
	}

	kotorObject->setMinOneHitPoints(enabled);
}

void Functions::getCurrentHitPoints(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();

	Object *kotorObject = ObjectContainer::toObject(object);

	ctx.getReturn() = kotorObject ? kotorObject->getCurrentHitPoints() : 0;
}

void Functions::getMaxHitPoints(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();

	Object *kotorObject = ObjectContainer::toObject(object);

	ctx.getReturn() = kotorObject ? kotorObject->getMaxHitPoints() : 0;
}

void Functions::setMaxHitPoints(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();
	int maxHitPoints = ctx.getParams()[1].getInt();

	if (maxHitPoints == 0)
		maxHitPoints = 1;

	Object *kotorObject = ObjectContainer::toObject(object);
	if (!kotorObject) {
		warning("Functions::setMaxHitPoints(): invalid object");
		return;
	}

	kotorObject->setCurrentHitPoints(maxHitPoints);
	kotorObject->setMaxHitPoints(maxHitPoints);
}

void Functions::getStandardFaction(Aurora::NWScript::FunctionContext &ctx) {
	const Object *object = ObjectContainer::toObject(ctx.getParams()[0].getObject());

	if (!object)
		ctx.getReturn() = kFactionInvalid;
	else
		ctx.getReturn() = object->getFaction();
}

void Functions::changeToStandardFaction(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	int faction = ctx.getParams()[1].getInt();

	if (!object) {
		warning("Functions::changeToStandardFaction(): invalid object");
		return;
	}

	object->setFaction(Faction(faction));
}

void Functions::createItemOnObject(Aurora::NWScript::FunctionContext &ctx) {
	const Common::UString &itemTag = ctx.getParams()[0].getString();
	Aurora::NWScript::Object *object = ctx.getParams()[1].getObject();
	// A stack of at least one (Inventory asserts a positive count).
	const int32_t count = MAX<int32_t>(ctx.getParams()[2].getInt(), 1);

	Creature *creature = ObjectContainer::toCreature(object);
	if (creature) {
		_game->getModule().getInventoryOf(*creature).addItem(itemTag, count);
		Item *item = creature->addScriptItem(itemTag);
		if (item)
			ctx.getReturn() = item;

		if (_game->getModule().isObjectPartyMember(creature))
			_game->getModule().getStatusSummary().addItemReceived(item ? item->getName() : Common::UString());
		return;
	}

	Placeable *placeable = ObjectContainer::toPlaceable(object);
	if (placeable) {
		placeable->getInventory().addItem(itemTag, count);
		if (Item *item = placeable->addScriptItem(itemTag)) {
			item->setStackSize(count);
			ctx.getReturn() = item;
		}
		return;
	}

	warning("Functions::createItemOnObject(): invalid object");
}

void Functions::getArea(Aurora::NWScript::FunctionContext &ctx) {
	// A KotOR module has one area, so every object is in the current one.
	ctx.getReturn() = _game->getModule().getCurrentArea();
}

void Functions::getLocation(Aurora::NWScript::FunctionContext &ctx) {
	const Object *object = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	if (!object)
		return;

	ctx.getReturn() = object->getLocation();
}

void Functions::getPositionFromLocation(Aurora::NWScript::FunctionContext &ctx) {
	Location *location = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());
	ctx.getReturn().setType(Aurora::NWScript::kTypeVector);

	if (!location) {
		ctx.getReturn().setVector(0.0f, 0.0f, 0.0f);
		return;
	}

	float x, y, z;
	location->getPosition(x, y, z);
	ctx.getReturn().setVector(x, y, z);
}

void Functions::getFacingFromLocation(Aurora::NWScript::FunctionContext &ctx) {
	Location *location = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());
	ctx.getReturn() = location ? orientationToScriptFacing(location->getFacing()) : 0.0f;
}

void Functions::jumpToLocation(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(ctx.getCaller());
	Location *moveTo = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());

	if (!object || !moveTo)
		return;

	float x, y, z;
	moveTo->getPosition(x, y, z);
	object->setPosition(x, y, z);
	object->setOrientation(0.0f, 0.0f, 1.0f, moveTo->getFacing());

	_game->getModule().notifyObjectTeleported(*object);
}

void Functions::jumpToObject(Aurora::NWScript::FunctionContext &ctx) {
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));

	if (!caller || !target)
		return;

	// Cutscenes place actors on waypoints this way: take their facing too.
	float x, y, z, ox, oy, oz, angle;
	target->getPosition(x, y, z);
	target->getOrientation(ox, oy, oz, angle);
	caller->setPosition(x, y, z);
	caller->setOrientation(0.0f, 0.0f, 1.0f, angle);

	_game->getModule().notifyObjectTeleported(*caller);
}

void Functions::locationCreate(Aurora::NWScript::FunctionContext &ctx) {
	// Location(vector position, float facing) -> location engine type
	float x, y, z;
	ctx.getParams()[0].getVector(x, y, z);
	float facing = ctx.getParams()[1].getFloat();

	Location loc;
	loc.setPosition(x, y, z);
	loc.setFacing(scriptFacingToOrientation(facing));

	ctx.getReturn() = loc;
}

void Functions::getWaypointByTag(Aurora::NWScript::FunctionContext &ctx) {
	const Common::UString &tag = ctx.getParams()[0].getString();

	std::unique_ptr<Aurora::NWScript::ObjectSearch> search(
		_game->getModule().findObjectsByTag(tag));

	// Iterate until we find a waypoint
	Aurora::NWScript::Object *found = nullptr;
	while (Aurora::NWScript::Object *o = search->next()) {
		if (ObjectContainer::toWaypoint(o)) {
			found = o;
			break;
		}
	}

	ctx.getReturn() = found;
}

void Functions::getItemInSlot(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 1));
	if (!creature)
		return;

	int slot = ctx.getParams()[0].getInt();
	Item *item = creature->getEquipedItem(static_cast<InventorySlot>(slot));
	if (item)
		ctx.getReturn() = item;
}

void Functions::getNearestCreature(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	CreatureSearchCriteria criteria;
	criteria.firstCriteriaType = static_cast<CreatureType>(ctx.getParams()[0].getInt());
	criteria.firstCriteriaValue = ctx.getParams()[1].getInt();

	// oTarget defaults to OBJECT_SELF and may be any object (e.g. a placeable).
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 2));
	int nth = ctx.getParams()[3].getInt();

	criteria.secondCriteriaType = static_cast<CreatureType>(ctx.getParams()[4].getInt());
	criteria.secondCriteriaValue = ctx.getParams()[5].getInt();
	criteria.thirdCriteriaType = static_cast<CreatureType>(ctx.getParams()[6].getInt());
	criteria.thirdCriteriaValue = ctx.getParams()[7].getInt();

	Area *area = _game->getModule().getCurrentArea();
	if (!area || !target)
		return;

	ctx.getReturn() = area->getNearestCreature(target, nth, criteria);
}

void Functions::getNearestObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = (Aurora::NWScript::Object *) nullptr;

	const uint32_t typeFilter = ctx.getParams()[0].getInt();
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!target)
		return;

	const size_t nth = static_cast<size_t>(MAX<int32_t>(ctx.getParams()[2].getInt() - 1, 0));

	float tx, ty, tz;
	target->getPosition(tx, ty, tz);

	std::vector<ObjectDistance> matches;
	collectObjectsByType(typeFilter, tx, ty, tz, target, _game->getModule(), matches);
	ctx.getReturn() = nthNearest(matches, nth);
}

void Functions::getNearestObjectToLocation(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = (Aurora::NWScript::Object *) nullptr;

	const uint32_t typeFilter = ctx.getParams()[0].getInt();
	const size_t nth = static_cast<size_t>(MAX<int32_t>(ctx.getParams()[2].getInt() - 1, 0));

	float tx, ty, tz;
	if (Location *loc = ObjectContainer::toLocation(ctx.getParams()[1].getEngineType()))
		loc->getPosition(tx, ty, tz);
	else
		ctx.getParams()[1].getVector(tx, ty, tz);

	std::vector<ObjectDistance> matches;
	collectObjectsByType(typeFilter, tx, ty, tz, nullptr, _game->getModule(), matches);
	ctx.getReturn() = nthNearest(matches, nth);
}

void Functions::getNearestObjectByTag(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = (Aurora::NWScript::Object *) nullptr;

	const Common::UString &tag = ctx.getParams()[0].getString();
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!target || tag.empty())
		return;

	const size_t nth = static_cast<size_t>(MAX<int32_t>(ctx.getParams()[2].getInt() - 1, 0));

	float tx, ty, tz;
	target->getPosition(tx, ty, tz);

	std::vector<ObjectDistance> matches;
	collectObjectsByTag(tag, tx, ty, tz, target, _game->getModule(), matches);
	ctx.getReturn() = nthNearest(matches, nth);
}

void Functions::getSpellTargetObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(_game->getModule().getSpellScriptTarget());
}

void Functions::getTag(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	if (!object) {
		warning("Functions::getTag(): invalid object");
		ctx.getReturn() = Common::UString();
		return;
	}

	ctx.getReturn() = object->getTag();
}

void Functions::destroyObject(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Area *area = _game->getModule().getCurrentArea();
	if (!object || !area)
		return;

	// Like the original, destruction is deferred: the caller (often the object
	// itself) and any loop over the area's objects keep running safely.
	const float delay = (ctx.getParams().size() > 1) ? ctx.getParams()[1].getFloat() : 0.0f;
	area->destroyObjectDeferred(object, delay);
}

void Functions::getPosition(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn().setVector(0.0f, 0.0f, 0.0f);

	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (!object)
		return;

	float x, y, z;
	object->getPosition(x, y, z);
	ctx.getReturn().setVector(x, y, z);
}

void Functions::getFacing(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = 0.0f;

	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (!object)
		return;

	float x, y, z, angle;
	object->getOrientation(x, y, z, angle);
	ctx.getReturn() = orientationToScriptFacing(angle);
}

void Functions::getItemPossessor(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	Aurora::NWScript::Object *rawObj = ctx.getParams()[0].getObject();
	if (!rawObj)
		return;

	Area *area = _game->getModule().getCurrentArea();
	if (!area)
		return;

	// Search all creatures in the current area for one that has this item equipped or in script items
	const std::vector<Creature *> &creatures = area->getCreatures();
	for (Creature *creature : creatures) {
		if (!creature)
			continue;
		// Check equipped items
		for (int slot = 0; slot < kInventorySlotMAX; ++slot) {
			Item *equipped = creature->getEquipedItem(static_cast<InventorySlot>(slot));
			if (equipped && equipped == static_cast<Object *>(rawObj)) {
				ctx.getReturn() = creature;
				return;
			}
		}
		// Check script items
		Item *found = creature->findInventoryItemByTag(
		    static_cast<Object *>(rawObj)->getTag());
		if (found && found == static_cast<Object *>(rawObj)) {
			ctx.getReturn() = creature;
			return;
		}
	}
}

void Functions::getItemPossessedBy(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	Object *owner = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (!owner)
		return;

	const Common::UString &tag = ctx.getParams()[1].getString();
	if (tag.empty())
		return;

	if (Creature *creature = ObjectContainer::toCreature(owner)) {
		// Equipped items first
		for (int slot = 0; slot < kInventorySlotMAX; ++slot) {
			Item *equipped = creature->getEquipedItem(static_cast<InventorySlot>(slot));
			if (equipped && (equipped->getTag().equalsIgnoreCase(tag) ||
			                 equipped->getTemplateResRef().equalsIgnoreCase(tag))) {
				ctx.getReturn() = equipped;
				return;
			}
		}

		// Then the inventory, which is keyed by template, not tag. Hand out a live
		// Item object for scripting, but only while its template is still carried:
		// the live object of an item since used up (HealingDone's medpack) must not
		// make it look possessed. Its tag may differ from the template.
		const Inventory &inventory = _game->getModule().getInventoryOf(*creature);
		if (Item *live = creature->findInventoryItemByTag(tag)) {
			if (inventory.countItems(live->getTemplateResRef()) > 0) {
				ctx.getReturn() = live;
				return;
			}
		}

		if (inventory.countItems(tag) > 0) {
			if (Item *item = creature->addScriptItem(tag)) {
				ctx.getReturn() = item;
				return;
			}
		}

		// Case-insensitive fallback over carried templates (and UTI Tag != ResRef).
		for (const auto &entry : inventory.getItems()) {
			if (entry.second.count <= 0)
				continue;
			if (entry.second.tag.equalsIgnoreCase(tag)) {
				if (Item *item = creature->addScriptItem(entry.second.tag)) {
					ctx.getReturn() = item;
					return;
				}
			} else if (Item *item = creature->addScriptItem(entry.second.tag)) {
				if (item->getTag().equalsIgnoreCase(tag)) {
					ctx.getReturn() = item;
					return;
				}
			}
		}
		return;
	}

	// Placeables (containers) can also possess items — e.g. Taris Upper Sewers
	// Rancor corpse pile (tar05_corpsepile: GetItemPossessedBy(OBJECT_SELF, "tar05_synthodor")).
	if (Placeable *placeable = ObjectContainer::toPlaceable(owner)) {
		const Inventory &inventory = placeable->getInventory();
		if (Item *live = placeable->findInventoryItemByTag(tag)) {
			if (inventory.countItems(live->getTemplateResRef()) > 0) {
				ctx.getReturn() = live;
				return;
			}
		}

		if (inventory.countItems(tag) > 0) {
			if (Item *item = placeable->addScriptItem(tag)) {
				ctx.getReturn() = item;
				return;
			}
		}

		for (const auto &entry : inventory.getItems()) {
			if (entry.second.count <= 0)
				continue;
			if (entry.second.tag.equalsIgnoreCase(tag)) {
				if (Item *item = placeable->addScriptItem(entry.second.tag)) {
					ctx.getReturn() = item;
					return;
				}
			} else if (Item *item = placeable->addScriptItem(entry.second.tag)) {
				if (item->getTag().equalsIgnoreCase(tag)) {
					ctx.getReturn() = item;
					return;
				}
			}
		}
	}
}

void Functions::getObjectType(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<int32_t>(kObjectTypeInvalid);

	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (!object || (static_cast<uint32_t>(object->getType()) >= kObjectTypeMAX))
		return;

	ctx.getReturn() = static_cast<int32_t>(object->getType());
}

void Functions::getDistanceToObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = -1.0f;

	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	if (!target || !caller)
		return;

	float x1, y1, z1;
	target->getPosition(x1, y1, z1);

	float x2, y2, z2;
	caller->getPosition(x2, y2, z2);

	float dx = x1 - x2;
	float dy = y1 - y2;
	float dz = z1 - z2;
	ctx.getReturn() = std::sqrt(dx * dx + dy * dy + dz * dz);
}

void Functions::getDistanceToObject2D(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = -1.0f;

	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	if (!target || !caller)
		return;

	float x1, y1, z1;
	float x2, y2, z2;
	target->getPosition(x1, y1, z1);
	caller->getPosition(x2, y2, z2);

	const float dx = x1 - x2;
	const float dy = y1 - y2;
	ctx.getReturn() = std::sqrt(dx * dx + dy * dy);
}

void Functions::getDistanceBetween(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = -1.0f;

	Object *first = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *second = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!first || !second)
		return;

	float x1, y1, z1;
	float x2, y2, z2;
	first->getPosition(x1, y1, z1);
	second->getPosition(x2, y2, z2);

	const float dx = x1 - x2;
	const float dy = y1 - y2;
	const float dz = z1 - z2;
	ctx.getReturn() = std::sqrt(dx * dx + dy * dy + dz * dz);
}

void Functions::getDistanceBetween2D(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = -1.0f;

	Object *first = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *second = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!first || !second)
		return;

	float x1, y1, z1;
	float x2, y2, z2;
	first->getPosition(x1, y1, z1);
	second->getPosition(x2, y2, z2);

	const float dx = x1 - x2;
	const float dy = y1 - y2;
	ctx.getReturn() = std::sqrt(dx * dx + dy * dy);
}

void Functions::getDistanceBetweenLocations(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = -1.0f;

	Location *first = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());
	Location *second = ObjectContainer::toLocation(ctx.getParams()[1].getEngineType());
	if (!first || !second)
		return;

	float x1, y1, z1;
	float x2, y2, z2;
	first->getPosition(x1, y1, z1);
	second->getPosition(x2, y2, z2);

	const float dx = x1 - x2;
	const float dy = y1 - y2;
	const float dz = z1 - z2;
	ctx.getReturn() = std::sqrt(dx * dx + dy * dy + dz * dz);
}

void Functions::getDistanceBetweenLocations2D(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = -1.0f;

	Location *first = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());
	Location *second = ObjectContainer::toLocation(ctx.getParams()[1].getEngineType());
	if (!first || !second)
		return;

	float x1, y1, z1;
	float x2, y2, z2;
	first->getPosition(x1, y1, z1);
	second->getPosition(x2, y2, z2);

	const float dx = x1 - x2;
	const float dy = y1 - y2;
	ctx.getReturn() = std::sqrt(dx * dx + dy * dy);
}

void Functions::exploreAreaForPlayer(Aurora::NWScript::FunctionContext &ctx) {
	Object *areaObj = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Object *player = ObjectContainer::toObject(getParamObject(ctx, 1));

	(void)player;

	Area *area = nullptr;
	if (areaObj && areaObj->getType() == kObjectTypeArea)
		area = static_cast<Area *>(areaObj);
	else
		area = _game->getModule().getCurrentArea();

	if (!area)
		return;

	_game->getModule().exploreAreaFully(area);
}

void Functions::getFirstItemInInventory(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	_inventoryIterObject = object;
	_inventoryIterTags.clear();
	_inventoryIterIndex = 0;

	if (!object)
		return;

	Creature *creature = ObjectContainer::toCreature(object);
	if (creature) {
		for (const auto &kv : _game->getModule().getInventoryOf(*creature).getItems())
			_inventoryIterTags.push_back(kv.first);
	} else {
		Placeable *placeable = ObjectContainer::toPlaceable(object);
		if (placeable)
			for (const auto &kv : placeable->getInventory().getItems())
				_inventoryIterTags.push_back(kv.first);
	}

	if (_inventoryIterTags.empty())
		return;

	const Common::UString &tag = _inventoryIterTags[_inventoryIterIndex++];
	creature = ObjectContainer::toCreature(object);
	if (creature) {
		Item *item = creature->addScriptItem(tag);
		if (item)
			ctx.getReturn() = item;
	} else {
		Placeable *placeable = ObjectContainer::toPlaceable(object);
		if (placeable) {
			Item *item = placeable->addScriptItem(tag);
			if (item)
				ctx.getReturn() = item;
		}
	}
}

void Functions::getNextItemInInventory(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	if (_inventoryIterIndex >= _inventoryIterTags.size())
		return;

	const Common::UString &tag = _inventoryIterTags[_inventoryIterIndex++];
	Object *object = _inventoryIterObject;
	if (!object)
		return;

	Creature *creature = ObjectContainer::toCreature(object);
	if (creature) {
		Item *item = creature->addScriptItem(tag);
		if (item)
			ctx.getReturn() = item;
	} else {
		Placeable *placeable = ObjectContainer::toPlaceable(object);
		if (placeable) {
			Item *item = placeable->addScriptItem(tag);
			if (item)
				ctx.getReturn() = item;
		}
	}
}

// ---------------------------------------------------------------------------
// Faction relationships: how oSource's faction feels about oTarget's
// ---------------------------------------------------------------------------

void Functions::getIsEnemy(Aurora::NWScript::FunctionContext &ctx) {
	// GetIsEnemy(object oTarget, object oSource=OBJECT_SELF)
	const Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	const Object *source = ObjectContainer::toObject(getParamObject(ctx, 1));

	ctx.getReturn() = (target && source &&
	                   ReputationMan.isHostile(source->getFaction(), target->getFaction())) ? 1 : 0;
}

void Functions::getIsFriend(Aurora::NWScript::FunctionContext &ctx) {
	// GetIsFriend(object oTarget, object oSource=OBJECT_SELF)
	const Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	const Object *source = ObjectContainer::toObject(getParamObject(ctx, 1));

	ctx.getReturn() = (target && source &&
	                   ReputationMan.isFriendly(source->getFaction(), target->getFaction())) ? 1 : 0;
}

void Functions::getIsNeutral(Aurora::NWScript::FunctionContext &ctx) {
	// GetIsNeutral(object oTarget, object oSource=OBJECT_SELF)
	const Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	const Object *source = ObjectContainer::toObject(getParamObject(ctx, 1));

	ctx.getReturn() = (target && source &&
	                   ReputationMan.isNeutral(source->getFaction(), target->getFaction())) ? 1 : 0;
}

void Functions::getName(Aurora::NWScript::FunctionContext &ctx) {
	// GetName(object oObject) -> string
	const Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	ctx.getReturn() = object ? object->getName() : Common::UString();
}

void Functions::setIsDestroyable(Aurora::NWScript::FunctionContext &ctx) {
	// SetIsDestroyable(int bDestroyable, int bRaiseDeadPossible=TRUE, int bSelectableWhenDead=FALSE)
	// Sets the caller's flags; scripts reach other creatures with AssignCommand.
	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (!creature)
		return;

	creature->setDestroyable(ctx.getParams()[0].getInt() != 0,
	                         ctx.getParams()[1].getInt() != 0,
	                         ctx.getParams()[2].getInt() != 0);
}

void Functions::getIsInConversation(Aurora::NWScript::FunctionContext &ctx) {
	if (!_game->getModule().isConversationActive()) {
		ctx.getReturn() = 0;
		return;
	}

	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (!object) {
		ctx.getReturn() = 1;
		return;
	}

	ctx.getReturn() = _game->getModule().isObjectInConversation(object) ? 1 : 0;
}

// ---------------------------------------------------------------------------
// Area object iteration
// ---------------------------------------------------------------------------

void Functions::getFirstObjectInArea(Aurora::NWScript::FunctionContext &ctx) {
	// GetFirstObjectInArea(object oArea=OBJECT_INVALID, int nObjectFilter=OBJECT_TYPE_CREATURE)
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	int filter = ctx.getParams()[1].getInt();

	_areaIterObjects.clear();
	_areaIterIndex = 0;

	// Collect all matching objects from the module's object container.
	// Each set bit in `filter` corresponds to a KotOR ObjectType value.
	for (int bit = 1; bit < static_cast<int>(kObjectTypeMAX); bit <<= 1) {
		if (!(filter & bit))
			continue;

		std::unique_ptr<Aurora::NWScript::ObjectSearch> search(
			_game->getModule().findObjectsByType(static_cast<ObjectType>(bit)));

		Aurora::NWScript::Object *raw = nullptr;
		while ((raw = search->next())) {
			Object *obj = ObjectContainer::toObject(raw);
			if (obj)
				_areaIterObjects.push_back(obj);
		}
	}

	if (_areaIterObjects.empty())
		return;

	ctx.getReturn() = _areaIterObjects[_areaIterIndex++];
}

void Functions::getNextObjectInArea(Aurora::NWScript::FunctionContext &ctx) {
	// GetNextObjectInArea(object oArea=OBJECT_INVALID, int nObjectFilter=OBJECT_TYPE_CREATURE)
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	if (_areaIterIndex >= _areaIterObjects.size())
		return;

	ctx.getReturn() = _areaIterObjects[_areaIterIndex++];
}

void Functions::getFirstInPersistentObject(Aurora::NWScript::FunctionContext &ctx) {
	// Iterate residents of an AoE / area. Without full AoE objects yet, fall back to
	// creatures in the current area (same practical filter most scripts use).
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	_persistentIterObjects.clear();
	_persistentIterIndex = 0;

	int filter = kObjectTypeCreature;
	if (ctx.getParams().size() > 1 && ctx.getParams()[1].getType() == Aurora::NWScript::kTypeInt)
		filter = ctx.getParams()[1].getInt();
	if (filter == 0)
		filter = kObjectTypeCreature;

	Area *area = _game->getModule().getCurrentArea();
	if (!area)
		return;

	if (filter & kObjectTypeCreature) {
		const std::vector<Creature *> &creatures = area->getCreatures();
		for (size_t i = 0; i < creatures.size(); ++i) {
			if (creatures[i] && !creatures[i]->isDead())
				_persistentIterObjects.push_back(creatures[i]);
		}
	}

	if (_persistentIterObjects.empty())
		return;
	ctx.getReturn() = _persistentIterObjects[_persistentIterIndex++];
}

void Functions::getNextInPersistentObject(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	if (_persistentIterIndex >= _persistentIterObjects.size())
		return;
	ctx.getReturn() = _persistentIterObjects[_persistentIterIndex++];
}

void Functions::getAreaOfEffectCreator(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(_game->getModule().getLastAoECreator());
}

void Functions::applyEffectAtLocation(Aurora::NWScript::FunctionContext &ctx) {
	const Effect *effect = dynamic_cast<const Effect *>(ctx.getParams()[1].getEngineType());
	const Location *loc = dynamic_cast<const Location *>(ctx.getParams()[2].getEngineType());
	if (!effect || !loc)
		return;

	if (effect->getType() == kKotOREffectAreaOfEffect)
		_game->getModule().setLastAoECreator(ObjectContainer::toObject(ctx.getCaller()));

	Area *area = _game->getModule().getCurrentArea();
	if (!area)
		return;

	float lx, ly, lz;
	loc->getPosition(lx, ly, lz);

	// A visual effect (an explosion, a Force wave) plays at the place itself.
	if ((effect->getType() == kKotOREffectVisual) && effect->getLinkedEffects().empty()) {
		const int durationType = ctx.getParams()[0].getInt();
		const float duration = (ctx.getParams().size() > 3) ? ctx.getParams()[3].getFloat() : 0.0f;
		area->playVisualEffectAt(effect->getAmount(), lx, ly, lz, (durationType == 1) ? duration : 0.0f);
		shakeForVisualEffects(*effect);
		return;
	}

	shakeForVisualEffects(*effect);

	const float radius = 5.0f;

	const std::vector<Creature *> &creatures = area->getCreatures();
	for (size_t i = 0; i < creatures.size(); ++i) {
		Creature *c = creatures[i];
		if (!c || c->isDead())
			continue;
		float x, y, z;
		c->getPosition(x, y, z);
		float dx = x - lx, dy = y - ly, dz = z - lz;
		if ((dx * dx + dy * dy + dz * dz) <= radius * radius)
			c->applyEffect(*effect);
	}
}

void Functions::revealMap(Aurora::NWScript::FunctionContext &ctx) {
	(void)ctx;
	Area *area = _game->getModule().getCurrentArea();
	if (area)
		_game->getModule().exploreAreaFully(area);
}

void Functions::setAILevel(Aurora::NWScript::FunctionContext &ctx) {
	// KotOR II: SetCreatureAILevel(object oTarget, int nPriority) (834) and
	// ResetCreatureAILevel(object oTarget) (835). Both are void natives.
	Creature *creature = nullptr;
	int level = 0;
	if (!ctx.getParams().empty() && ctx.getParams()[0].getType() == Aurora::NWScript::kTypeObject) {
		creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
		if (ctx.getParams().size() > 1)
			level = ctx.getParams()[1].getInt();
	}
	if (creature)
		creature->setAILevel(level);
}

void Functions::getLastConversation(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = _game->getModule().getLastConversation();
}

void Functions::getLockUnlockDC(Aurora::NWScript::FunctionContext &ctx) {
	Situated *situated = ObjectContainer::toSituated(getParamObject(ctx, 0));
	if (!situated) {
		ctx.getReturn() = 0;
		return;
	}

	if (!situated->isLocked()) {
		ctx.getReturn() = 0;
		return;
	}

	ctx.getReturn() = situated->isKeyRequired() ? 100 : 10;
}

void Functions::getReputation(Aurora::NWScript::FunctionContext &ctx) {
	// GetReputation(object oSource, object oTarget) → int [0–100]
	Object *source = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 1));

	if (!source || !target) {
		ctx.getReturn() = 50;
		return;
	}

	int srcFaction = static_cast<int>(source->getFaction());
	int tgtFaction = static_cast<int>(target->getFaction());
	ctx.getReturn() = _game->getModule().getReputation(srcFaction, tgtFaction);
}

void Functions::adjustReputation(Aurora::NWScript::FunctionContext &ctx) {
	// AdjustReputation(object oTarget, object oSourceFactionMember, int nAdjustment)
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *source = ObjectContainer::toObject(getParamObject(ctx, 1));
	int delta = ctx.getParams()[2].getInt();

	if (!target || !source)
		return;

	int srcFaction = static_cast<int>(source->getFaction());
	int tgtFaction = static_cast<int>(target->getFaction());
	_game->getModule().adjustReputation(tgtFaction, srcFaction, delta);
}

// ---------------------------------------------------------------------------
// ChangeFaction — switch a creature's faction to match another creature's
// ---------------------------------------------------------------------------

void Functions::changeFaction(Aurora::NWScript::FunctionContext &ctx) {
	// ChangeFaction(object oObjectToChangeFaction, object oMemberOfFactionToJoin)
	Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Object *source = ObjectContainer::toObject(ctx.getParams()[1].getObject());
	if (!target || !source)
		return;

	target->setFaction(source->getFaction());
}

// ---------------------------------------------------------------------------
// GetFirstObjectInShape / GetNextObjectInShape — AoE radius iteration
// ---------------------------------------------------------------------------

void Functions::getFirstObjectInShape(Aurora::NWScript::FunctionContext &ctx) {
	// GetFirstObjectInShape(int nShape, float fSize, location lTarget,
	//                       int bLineOfSight=FALSE, int nObjectFilter=OBJECT_TYPE_CREATURE,
	//                       vector vOrigin=...)
	// nShape: 0=SHAPE_SPHERE, 1=SHAPE_CUBE, etc.  We treat all as a sphere (radius fSize).
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	_shapeIterObjects.clear();
	_shapeIterIndex = 0;

	float radius    = ctx.getParams()[1].getFloat();
	int   objFilter = ctx.getParams()[4].getInt();

	// Determine the centre from the location parameter.
	Location *loc = ObjectContainer::toLocation(ctx.getParams()[2].getEngineType());
	float cx = 0.0f, cy = 0.0f, cz = 0.0f;
	if (loc)
		loc->getPosition(cx, cy, cz);

	// Gather all objects of the requested type(s) within the radius.
	for (int bit = 1; bit < static_cast<int>(kObjectTypeMAX); bit <<= 1) {
		if (!(objFilter & bit))
			continue;

		std::unique_ptr<Aurora::NWScript::ObjectSearch> search(
			_game->getModule().findObjectsByType(static_cast<ObjectType>(bit)));

		Aurora::NWScript::Object *raw = nullptr;
		while ((raw = search->next())) {
			Object *obj = ObjectContainer::toObject(raw);
			if (!obj)
				continue;
			float ox, oy, oz;
			obj->getPosition(ox, oy, oz);
			float dx = ox - cx, dy = oy - cy, dz = oz - cz;
			float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
			if (dist <= radius)
				_shapeIterObjects.push_back(obj);
		}
	}

	if (!_shapeIterObjects.empty())
		ctx.getReturn() = _shapeIterObjects[_shapeIterIndex++];
}

void Functions::getNextObjectInShape(Aurora::NWScript::FunctionContext &ctx) {
	// GetNextObjectInShape(...) — same signature as GetFirstObjectInShape, ignored.
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	if (_shapeIterIndex < _shapeIterObjects.size())
		ctx.getReturn() = _shapeIterObjects[_shapeIterIndex++];
}

// ---------------------------------------------------------------------------
// CreateObject — spawn a creature or item in the world
// ---------------------------------------------------------------------------

void Functions::createObject(Aurora::NWScript::FunctionContext &ctx) {
	// CreateObject(int nObjectType, string sTemplate, location lLocation, int bUseAppearAnimation=FALSE)
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	int objectType = ctx.getParams()[0].getInt();
	const Common::UString &tmpl = ctx.getParams()[1].getString();
	Location *loc = ObjectContainer::toLocation(ctx.getParams()[2].getEngineType());

	if (tmpl.empty() || !loc)
		return;

	float x, y, z;
	loc->getPosition(x, y, z);
	const float facing = loc->getFacing();

	Area *area = _game->getModule().getCurrentArea();
	if (!area)
		return;

	if (objectType & kObjectTypePlaceable) {
		ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(area->spawnPlaceable(tmpl, x, y, z, facing));
		return;
	}

	if (objectType & kObjectTypeStore) {
		ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(area->spawnStore(tmpl, x, y, z));
		return;
	}

	if (objectType & kObjectTypeItem) {
		ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(area->spawnDroppedItem(tmpl, x, y, z));
		return;
	}

	if (objectType & kObjectTypeCreature) {
		// Create a creature from its blueprint template.
		Creature *creature = nullptr;
		try {
			creature = _game->getModule().createCreatureByTemplate(tmpl);
		} catch (...) {
			warning("Functions::createObject(): failed to create creature \"%s\"", tmpl.c_str());
			return;
		}
		if (!creature)
			return;

		creature->setPosition(x, y, z);
		creature->setOrientation(0.0f, 0.0f, 1.0f, facing);
		area->addCreature(creature);
		ctx.getReturn() = creature;
	}
}

// ---------------------------------------------------------------------------
// GetModuleItemAcquired / GetModuleItemAcquiredFrom
// ---------------------------------------------------------------------------

void Functions::getModuleItemAcquired(Aurora::NWScript::FunctionContext &ctx) {
	// Returns the item last acquired (set by the module's OnAcquireItem event).
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(
	    _game->getModule().getLastAcquiredItem());
}


void Functions::getModuleItemAcquiredFrom(Aurora::NWScript::FunctionContext &ctx) {
	// Returns the object from which the item was acquired.
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
}

void Functions::getLastPerceived(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (caller)
		ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(caller->getLastPerceived());
}

void Functions::getLastPerceptionHeard(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	ctx.getReturn() = (caller && caller->getLastPerceptionHeard()) ? 1 : 0;
}

void Functions::getLastPerceptionInaudible(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	ctx.getReturn() = (caller && caller->getLastPerceptionInaudible()) ? 1 : 0;
}

void Functions::getLastPerceptionSeen(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	ctx.getReturn() = (caller && caller->getLastPerceptionSeen()) ? 1 : 0;
}

void Functions::getLastPerceptionVanished(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	ctx.getReturn() = (caller && caller->getLastPerceptionVanished()) ? 1 : 0;
}

// ---------------------------------------------------------------------------
// GetObjectSeen / GetObjectHeard — perception membership queries
// ---------------------------------------------------------------------------

void Functions::getObjectSeen(Aurora::NWScript::FunctionContext &ctx) {
	// GetObjectSeen(object oTarget, object oSource=OBJECT_SELF) → int
	const Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	const Creature *source = ObjectContainer::toCreature(ctx.getParams()[1].getObject()
	                             ? ctx.getParams()[1].getObject() : ctx.getCaller());
	if (!target || !source) {
		ctx.getReturn() = 0;
		return;
	}
	ctx.getReturn() = source->hasSeenObject(target) ? 1 : 0;
}

void Functions::getObjectHeard(Aurora::NWScript::FunctionContext &ctx) {
	// GetObjectHeard(object oTarget, object oSource=OBJECT_SELF) → int
	const Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	const Creature *source = ObjectContainer::toCreature(ctx.getParams()[1].getObject()
	                             ? ctx.getParams()[1].getObject() : ctx.getCaller());
	if (!target || !source) {
		ctx.getReturn() = 0;
		return;
	}
	ctx.getReturn() = source->hasHeardObject(target) ? 1 : 0;
}

// ---------------------------------------------------------------------------
// GetNearestCreatureToLocation
// ---------------------------------------------------------------------------

void Functions::getNearestCreatureToLocation(Aurora::NWScript::FunctionContext &ctx) {
	// GetNearestCreatureToLocation(int nFirstCriteriaType, int nFirstCriteriaValue,
	//   location lLocation, int nNth=1, ...) → object
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	Location *loc = ObjectContainer::toLocation(ctx.getParams()[2].getEngineType());
	if (!loc)
		return;

	float lx, ly, lz;
	loc->getPosition(lx, ly, lz);

	int nth = ctx.getParams()[3].getInt();
	if (nth < 1) nth = 1;

	CreatureSearchCriteria criteria;
	criteria.firstCriteriaType  = static_cast<CreatureType>(ctx.getParams()[0].getInt());
	criteria.firstCriteriaValue = ctx.getParams()[1].getInt();
	criteria.secondCriteriaType  = static_cast<CreatureType>(ctx.getParams()[4].getInt());
	criteria.secondCriteriaValue = ctx.getParams()[5].getInt();
	criteria.thirdCriteriaType   = static_cast<CreatureType>(ctx.getParams()[6].getInt());
	criteria.thirdCriteriaValue  = ctx.getParams()[7].getInt();

	// Use a temporary location object as the reference point.
	Location refLoc;
	refLoc.setPosition(lx, ly, lz);

	Area *area = _game->getModule().getCurrentArea();
	if (!area)
		return;

	// Walk through all creatures sorted by distance to lLocation.
	const std::vector<Creature *> &creatures = area->getCreatures();

	// Sort a copy by distance to the target location.
	std::vector<std::pair<float, Creature *>> sorted;
	for (Creature *c : creatures) {
		if (!c || c->isDead())
			continue;
		float cx, cy, cz;
		c->getPosition(cx, cy, cz);
		float dx = cx - lx, dy = cy - ly, dz = cz - lz;
		float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
		sorted.push_back({dist, c});
	}
	std::sort(sorted.begin(), sorted.end(),
	          [](const std::pair<float, Creature *> &a, const std::pair<float, Creature *> &b) {
	              return a.first < b.first;
	          });

	int count = 0;
	for (auto &p : sorted) {
		Creature *c = p.second;
		if (c->matchSearchCriteria(nullptr, criteria)) {
			++count;
			if (count == nth) {
				ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(c);
				return;
			}
		}
	}
}

// ---------------------------------------------------------------------------
// BeginConversation — start a conversation from a script
// ---------------------------------------------------------------------------

void Functions::getFactionEqual(Aurora::NWScript::FunctionContext &ctx) {
	// GetFactionEqual(object oCreatureToTest, object oCreature=OBJECT_SELF) → int
	// Returns TRUE if both objects belong to the same faction.
	ctx.getReturn() = 0;
	const Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	const Object *source = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!target || !source)
		return;
	Faction tf = target->getFaction();
	Faction sf = source->getFaction();
	ctx.getReturn() = (tf != kFactionInvalid && tf == sf) ? 1 : 0;
}

void Functions::getPlotFlag(Aurora::NWScript::FunctionContext &ctx) {
	// GetPlotFlag(object oTarget=OBJECT_SELF) → int
	// Returns TRUE if the target has the plot flag set (immune to permanent death).
	ctx.getReturn() = 0;
	const Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (target)
		ctx.getReturn() = target->getPlotFlag() ? 1 : 0;
}

void Functions::setPlotFlag(Aurora::NWScript::FunctionContext &ctx) {
	// SetPlotFlag(object oTarget, int nPlotFlag)
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool plot = ctx.getParams()[1].getInt() != 0;
	if (target)
		target->setPlotFlag(plot);
}

void Functions::getEffectType(Aurora::NWScript::FunctionContext &ctx) {
	// GetEffectType(effect eEffect) → int
	// Returns the integer EffectType of the given effect engine type.
	ctx.getReturn() = -1;
	Aurora::NWScript::EngineType *raw = ctx.getParams()[0].getEngineType();
	const Effect *e = dynamic_cast<const Effect *>(raw);
	if (e)
		ctx.getReturn() = static_cast<int>(e->getType());
}

void Functions::getLastDamager(Aurora::NWScript::FunctionContext &ctx) {
	// GetLastDamager() → object (no parameters in KotOR I/II)
	// Returns the last creature that inflicted damage on the caller.
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Creature *c = ObjectContainer::toCreature(ctx.getCaller());
	if (c)
		ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(c->getLastHostileActor());
	else if (Situated *situated = ObjectContainer::toSituated(ctx.getCaller()))
		ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(situated->getLastHostileActor());
}

void Functions::beginConversation(Aurora::NWScript::FunctionContext &ctx) {
	// BeginConversation(string sResRef="", object oObjectToDialog=OBJECT_SELF) → int
	const Common::UString &resRef = ctx.getParams()[0].getString();
	Aurora::NWScript::Object *raw = ctx.getParams()[1].getObject()
	                                ? ctx.getParams()[1].getObject() : ctx.getCaller();
	Creature *target = ObjectContainer::toCreature(raw);

	Common::UString convName = resRef;
	if (convName.empty() && target)
		convName = target->getConversation();

	ctx.getReturn() = 0;
	if (convName.empty())
		return;

	_game->getModule().delayConversation(convName, target);
	ctx.getReturn() = 1;
}

void Functions::getLockKeyTag(Aurora::NWScript::FunctionContext &ctx) {
	const Situated *situated = ObjectContainer::toSituated(getParamObject(ctx, 0));
	ctx.getReturn() = situated ? situated->getKeyTag() : Common::UString();
}

void Functions::getLockRequiredSkill(Aurora::NWScript::FunctionContext &ctx) {
	const Situated *situated = ObjectContainer::toSituated(getParamObject(ctx, 0));
	ctx.getReturn() = situated ? situated->getLockRequiredSkill() : 0;
}


void Functions::clearAllEffects(Aurora::NWScript::FunctionContext &ctx) {
	// ClearAllEffects() — no parameters; operates on OBJECT_SELF.
	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (creature)
		creature->clearActiveEffects();
}

void Functions::getLastHostileTarget(Aurora::NWScript::FunctionContext &ctx) {
	// GetLastHostileTarget(object oAttacker=OBJECT_SELF) → object
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!creature)
		creature = ObjectContainer::toCreature(ctx.getCaller());

	Object *target = nullptr;
	if (creature) {
		target = creature->getAttemptedAttackTarget();
		if (!target)
			target = creature->getLastHostileActor();
	}

	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(target);
}

void Functions::getLastAttackAction(Aurora::NWScript::FunctionContext &ctx) {
	// GetLastAttackAction(object oAttacker=OBJECT_SELF): ACTION_ATTACKOBJECT,
	// ACTION_CASTSPELL or ACTION_INVALID (k_inc_generic's GN_SetLastRoundData).
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	ctx.getReturn() = static_cast<int32_t>(creature ? creature->getLastAttackAction() : kActionInvalid);
}

void Functions::getWasForcePowerSuccessful(Aurora::NWScript::FunctionContext &ctx) {
	// SetForcePowerUnsuccessful stores a non-zero flag in module globals.
	ctx.getReturn() = _game->getModule().getGlobalNumber("__force_unsuccessful") == 0 ? 1 : 0;
}

namespace {

KotOREffectType activeEffectToKotOR(EffectType type) {
	switch (type) {
		case kEffectPoison:     return kKotOREffectPoison;
		case kEffectStun:       return kKotOREffectStunned;
		case kEffectSpeed:      return kKotOREffectHaste;
		case kEffectShield:     return kKotOREffectForceShield;
		case kEffectHeal:       return kKotOREffectHeal;
		case kEffectVFX:        return kKotOREffectVisual;
		case kEffectKnockdown:  return kKotOREffectKnockdown;
		case kEffectDamage:     return kKotOREffectDamage;
		case kEffectConfusion:  return kKotOREffectStunned;
		case kEffectDazed:      return kKotOREffectStunned;
		case kEffectDisguise:   return kKotOREffectDisguise;
		default:                return kKotOREffectVisual;
	}
}

Effect wrapActiveEffect(const Creature::ActiveEffect &active) {
	if (active.type == kEffectModifier)
		return Effect(static_cast<KotOREffectType>(active.kotorType), active.value, active.subType,
		              active.spellId, active.limit);

	return Effect(activeEffectToKotOR(active.type), active.value, 0, active.spellId);
}

} // End of anonymous namespace

void Functions::getFirstEffect(Aurora::NWScript::FunctionContext &ctx) {
	_effectIterCreature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!_effectIterCreature)
		_effectIterCreature = ObjectContainer::toCreature(ctx.getCaller());
	_effectIterIndex = 0;

	ctx.getReturn() = static_cast<Aurora::NWScript::EngineType *>(nullptr);
	if (!_effectIterCreature || _effectIterCreature->getActiveEffects().empty())
		return;

	ctx.getReturn() = wrapActiveEffect(_effectIterCreature->getActiveEffects()[0]);
}

void Functions::getNextEffect(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::EngineType *>(nullptr);

	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!creature)
		creature = ObjectContainer::toCreature(ctx.getCaller());
	if (!_effectIterCreature || creature != _effectIterCreature)
		return;

	++_effectIterIndex;
	if (_effectIterIndex >= _effectIterCreature->getActiveEffects().size())
		return;

	ctx.getReturn() = wrapActiveEffect(_effectIterCreature->getActiveEffects()[_effectIterIndex]);
}

void Functions::removeEffect(Aurora::NWScript::FunctionContext &ctx) {
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!creature)
		creature = ObjectContainer::toCreature(ctx.getCaller());
	const Effect *effect = dynamic_cast<const Effect *>(ctx.getParams()[1].getEngineType());
	if (!creature || !effect)
		return;

	const auto &effects = creature->getActiveEffects();
	for (size_t i = 0; i < effects.size(); ++i) {
		const Effect wrapped = wrapActiveEffect(effects[i]);
		if (wrapped.getType() == effect->getType() &&
		    wrapped.getAmount() == effect->getAmount() &&
		    wrapped.getSpellId() == effect->getSpellId()) {

			// Inside a GetFirstEffect/GetNextEffect loop over this creature,
			// keep the loop on the entry after the current one: removing an
			// effect removes its whole link, possibly before the current one.
			if (creature == _effectIterCreature && _effectIterIndex < effects.size()) {
				const int linkId = effects[i].linkId;
				size_t removedUpToCurrent = 0;
				for (size_t j = 0; j <= _effectIterIndex; ++j)
					if ((j == i) || ((linkId != 0) && (effects[j].linkId == linkId)))
						++removedUpToCurrent;

				// GetNextEffect() steps forward first (unsigned wrap-around is intended).
				_effectIterIndex -= removedUpToCurrent;
			}

			creature->removeActiveEffectAt(i);
			return;
		}
	}
}

void Functions::getIsEffectValid(Aurora::NWScript::FunctionContext &ctx) {
	const Effect *effect = dynamic_cast<const Effect *>(ctx.getParams()[0].getEngineType());
	ctx.getReturn() = effect ? 1 : 0;
}
void Functions::getEffectDurationType(Aurora::NWScript::FunctionContext &ctx) {
	(void)ctx;
	// 0 instant / 1 temporary / 2 permanent — ActiveEffects are temporary by default.
	ctx.getReturn() = 1;
}
void Functions::getEffectSubType(Aurora::NWScript::FunctionContext &ctx) {
	(void)ctx;
	ctx.getReturn() = 0;
}
void Functions::getEffectCreator(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(_game->getModule().getSpellScriptCaster());
}

void Functions::getFirstFactionMember(Aurora::NWScript::FunctionContext &ctx) {
	// GetFirstFactionMember(object oMemberOfFaction, int bPCOnly=TRUE) → object
	// Reset the iteration so getNextFactionMember() rebuilds the member list
	// for this reference object, then return its first entry.
	_factionIterRef = nullptr;
	_factionIterObjects.clear();
	_factionIterIndex = 0;

	getNextFactionMember(ctx);
}

void Functions::getNextFactionMember(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	Aurora::NWScript::Object *ref = getParamObject(ctx, 0);
	int bPCOnly = ctx.getParams()[1].getInt();

	if (ref != _factionIterRef) {
		_factionIterRef = ref;
		_factionIterObjects.clear();
		_factionIterIndex = 0;

		Object *refObj = ObjectContainer::toObject(ref);
		if (!refObj)
			return;

		int faction = static_cast<int>(refObj->getFaction());

		std::unique_ptr<Aurora::NWScript::ObjectSearch> search(
			_game->getModule().findObjectsByType(kObjectTypeCreature));

		Aurora::NWScript::Object *raw = nullptr;
		while ((raw = search->next())) {
			Object *obj = ObjectContainer::toObject(raw);
			if (!obj)
				continue;
			if (static_cast<int>(obj->getFaction()) != faction)
				continue;
			if (bPCOnly && !ObjectContainer::toPC(raw))
				continue;
			_factionIterObjects.push_back(obj);
		}
	}

	if (_factionIterIndex >= _factionIterObjects.size())
		return;

	ctx.getReturn() = _factionIterObjects[_factionIterIndex++];
}

void Functions::faceObjectAwayFromObject(Aurora::NWScript::FunctionContext &ctx) {
	Object *facer  = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *source = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!facer || !source)
		return;

	float fx, fy, fz, sx, sy, sz;
	facer ->getPosition(fx, fy, fz);
	source->getPosition(sx, sy, sz);

	// Look at the point mirrored through the facer, away from the source.
	facer->makeLookAt(2.0f * fx - sx, 2.0f * fy - sy);
}

void Functions::getInventoryDisturbType(Aurora::NWScript::FunctionContext &ctx) {
	// The caller's OnInventoryDisturbed: INVENTORY_DISTURB_TYPE_*.
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	ctx.getReturn() = static_cast<int32_t>(caller ? caller->getInventoryDisturbType() : 0);
}

void Functions::getInventoryDisturbItem(Aurora::NWScript::FunctionContext &ctx) {
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(caller ? caller->getInventoryDisturbItem() : nullptr);
}

void Functions::getItemActivated(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = _itemActivatedEvent ? _itemActivatedEvent->getItem() : nullptr;
}

void Functions::getItemActivator(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = _itemActivatedEvent ? _itemActivatedEvent->getActivator() : nullptr;
}

namespace {

std::vector<Creature *> collectFactionCreatures(Module &module, Object *ref, bool includePC) {
	std::vector<Creature *> members;
	if (!ref)
		return members;

	const int faction = static_cast<int>(ref->getFaction());
	Area *area = module.getCurrentArea();
	if (!area)
		return members;

	const std::vector<Creature *> &creatures = area->getCreatures();
	for (size_t i = 0; i < creatures.size(); ++i) {
		Creature *c = creatures[i];
		if (!c || c->isDead())
			continue;
		if (static_cast<int>(c->getFaction()) != faction)
			continue;
		if (!includePC && c->isPC())
			continue;
		members.push_back(c);
	}
	return members;
}

bool matchGlob(const Common::UString &pattern, const Common::UString &text,
               std::vector<Common::UString> &captures) {
	captures.clear();
	const std::string pat = pattern.toString();
	const std::string str = text.toString();

	// Split pattern on '*' while keeping wildcards as tokens.
	std::vector<std::string> parts;
	std::string cur;
	for (size_t i = 0; i < pat.size(); ++i) {
		if (pat[i] == '*') {
			parts.push_back(cur);
			cur.clear();
			parts.push_back("*");
		} else {
			cur.push_back(pat[i]);
		}
	}
	parts.push_back(cur);

	size_t pos = 0;
	for (size_t i = 0; i < parts.size(); ++i) {
		if (parts[i] == "*") {
			// Consume consecutive wildcards.
			while (i + 1 < parts.size() && parts[i + 1] == "*")
				++i;

			if (i + 1 >= parts.size() || parts[i + 1].empty()) {
				// Trailing wildcard: capture the remainder.
				captures.push_back(Common::UString(str.substr(pos)));
				return true;
			}

			const std::string &next = parts[i + 1];
			size_t found = str.find(next, pos);
			if (found == std::string::npos)
				return false;
			captures.push_back(Common::UString(str.substr(pos, found - pos)));
			pos = found;
		} else if (!parts[i].empty()) {
			if (str.compare(pos, parts[i].size(), parts[i]) != 0)
				return false;
			pos += parts[i].size();
		}
	}
	return pos == str.size();
}

} // End of anonymous namespace

void Functions::getIsListening(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	ctx.getReturn() = (object && object->getIsListening()) ? 1 : 0;
}

void Functions::setListening(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool listening = ctx.getParams()[1].getInt() != 0;
	if (object)
		object->setListening(listening);
}

void Functions::setListenPattern(Aurora::NWScript::FunctionContext &ctx) {
	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	const Common::UString &pattern = ctx.getParams()[1].getString();
	int number = ctx.getParams()[2].getInt();
	if (object)
		object->setListenPattern(pattern, number);
}

void Functions::testStringAgainstPattern(Aurora::NWScript::FunctionContext &ctx) {
	const Common::UString &pattern = ctx.getParams()[0].getString();
	const Common::UString &text = ctx.getParams()[1].getString();
	_matchedSubstrings.clear();
	ctx.getReturn() = matchGlob(pattern, text, _matchedSubstrings) ? 1 : 0;
}

void Functions::getMatchedSubstring(Aurora::NWScript::FunctionContext &ctx) {
	int index = ctx.getParams()[0].getInt();
	if (index < 0 || static_cast<size_t>(index) >= _matchedSubstrings.size()) {
		ctx.getReturn() = Common::UString("");
		return;
	}
	ctx.getReturn() = _matchedSubstrings[static_cast<size_t>(index)];
}

void Functions::getMatchedSubstringsCount(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<int>(_matchedSubstrings.size());
}

void Functions::setAssociateListenPatterns(Aurora::NWScript::FunctionContext &ctx) {
	// SetAssociateListenPatterns(object oTarget=OBJECT_SELF) -- void
	Object *object = ObjectContainer::toObject(getParamObject(ctx, 0));
	if (object) {
		object->setListening(true);
		object->setListenPattern(Common::UString("**"), 0);
	}
}

void Functions::getFactionWeakestMember(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool includePC = ctx.getParams().size() < 2 || ctx.getParams()[1].getInt() != 0;
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, includePC);
	Creature *best = nullptr;
	int bestHP = 0;
	for (size_t i = 0; i < members.size(); ++i) {
		int hp = members[i]->getCurrentHitPoints();
		if (!best || hp < bestHP) {
			best = members[i];
			bestHP = hp;
		}
	}
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(best);
}

void Functions::getFactionStrongestMember(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool includePC = ctx.getParams().size() < 2 || ctx.getParams()[1].getInt() != 0;
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, includePC);
	Creature *best = nullptr;
	int bestHP = 0;
	for (size_t i = 0; i < members.size(); ++i) {
		int hp = members[i]->getCurrentHitPoints();
		if (!best || hp > bestHP) {
			best = members[i];
			bestHP = hp;
		}
	}
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(best);
}

void Functions::getFactionMostDamagedMember(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool includePC = ctx.getParams().size() < 2 || ctx.getParams()[1].getInt() != 0;
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, includePC);
	Creature *best = nullptr;
	int bestMissing = -1;
	for (size_t i = 0; i < members.size(); ++i) {
		int missing = members[i]->getMaxHitPoints() - members[i]->getCurrentHitPoints();
		if (!best || missing > bestMissing) {
			best = members[i];
			bestMissing = missing;
		}
	}
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(best);
}

void Functions::getFactionLeastDamagedMember(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool includePC = ctx.getParams().size() < 2 || ctx.getParams()[1].getInt() != 0;
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, includePC);
	Creature *best = nullptr;
	int bestMissing = 0;
	for (size_t i = 0; i < members.size(); ++i) {
		int missing = members[i]->getMaxHitPoints() - members[i]->getCurrentHitPoints();
		if (!best || missing < bestMissing) {
			best = members[i];
			bestMissing = missing;
		}
	}
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(best);
}

void Functions::getFactionGold(Aurora::NWScript::FunctionContext &ctx) {
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, true);
	int gold = 0;
	for (size_t i = 0; i < members.size(); ++i)
		gold += static_cast<int>(members[i]->getInventory().getGold());
	ctx.getReturn() = gold;
}

void Functions::getFactionAverageReputation(Aurora::NWScript::FunctionContext &ctx) {
	Object *source = ObjectContainer::toObject(getParamObject(ctx, 0));
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!source || !target) {
		ctx.getReturn() = 50;
		return;
	}
	ctx.getReturn() = _game->getModule().getReputation(
		static_cast<int>(source->getFaction()), static_cast<int>(target->getFaction()));
}

void Functions::getFactionAverageGoodEvilAlignment(Aurora::NWScript::FunctionContext &ctx) {
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, true);
	if (members.empty()) {
		ctx.getReturn() = 50;
		return;
	}
	int sum = 0;
	for (size_t i = 0; i < members.size(); ++i)
		sum += members[i]->getGoodEvilValue();
	ctx.getReturn() = sum / static_cast<int>(members.size());
}

void Functions::getFactionAverageLevel(Aurora::NWScript::FunctionContext &ctx) {
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, true);
	if (members.empty()) {
		ctx.getReturn() = 0;
		return;
	}
	int sum = 0;
	for (size_t i = 0; i < members.size(); ++i)
		sum += members[i]->getHitDice();
	ctx.getReturn() = sum / static_cast<int>(members.size());
}

void Functions::getFactionAverageXP(Aurora::NWScript::FunctionContext &ctx) {
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, true);
	if (members.empty()) {
		ctx.getReturn() = 0;
		return;
	}
	int sum = 0;
	for (size_t i = 0; i < members.size(); ++i)
		sum += members[i]->getCurrentXP();
	ctx.getReturn() = sum / static_cast<int>(members.size());
}

void Functions::getFactionMostFrequentClass(Aurora::NWScript::FunctionContext &ctx) {
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, true);
	std::map<int, int> counts;
	for (size_t i = 0; i < members.size(); ++i) {
		int cls = static_cast<int>(members[i]->getClassByPosition(0));
		counts[cls]++;
	}
	int bestClass = 0;
	int bestCount = -1;
	for (std::map<int, int>::const_iterator it = counts.begin(); it != counts.end(); ++it) {
		if (it->second > bestCount) {
			bestCount = it->second;
			bestClass = it->first;
		}
	}
	ctx.getReturn() = bestClass;
}

void Functions::getFactionWorstAC(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool includePC = ctx.getParams().size() < 2 || ctx.getParams()[1].getInt() != 0;
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, includePC);
	Creature *best = nullptr;
	int bestAC = 0;
	for (size_t i = 0; i < members.size(); ++i) {
		int ac = members[i]->getAC();
		if (!best || ac < bestAC) {
			best = members[i];
			bestAC = ac;
		}
	}
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(best);
}

void Functions::getFactionBestAC(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	Object *ref = ObjectContainer::toObject(getParamObject(ctx, 0));
	bool includePC = ctx.getParams().size() < 2 || ctx.getParams()[1].getInt() != 0;
	std::vector<Creature *> members = collectFactionCreatures(_game->getModule(), ref, includePC);
	Creature *best = nullptr;
	int bestAC = 0;
	for (size_t i = 0; i < members.size(); ++i) {
		int ac = members[i]->getAC();
		if (!best || ac > bestAC) {
			best = members[i];
			bestAC = ac;
		}
	}
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(best);
}

void Functions::changeFactionByFaction(Aurora::NWScript::FunctionContext &ctx) {
	int sourceFaction = ctx.getParams()[0].getInt();
	int targetFaction = ctx.getParams()[1].getInt();
	Area *area = _game->getModule().getCurrentArea();
	if (!area)
		return;
	const std::vector<Creature *> &creatures = area->getCreatures();
	for (size_t i = 0; i < creatures.size(); ++i) {
		Creature *c = creatures[i];
		if (c && static_cast<int>(c->getFaction()) == sourceFaction)
			c->setFaction(static_cast<Faction>(targetFaction));
	}
}

void Functions::getModuleFileName(Aurora::NWScript::FunctionContext &ctx) {
	const Common::UString &resRef = _game->getModule().getResRef();
	ctx.getReturn() = resRef.empty() ? _game->getModule().getName() : resRef;
}

void Functions::getReflexAdjustedDamage(Aurora::NWScript::FunctionContext &ctx) {
	// GetReflexAdjustedDamage(int nDamage, object oTarget, int nDC, ...)
	int damage = ctx.getParams()[0].getInt();
	Creature *target = ObjectContainer::toCreature(getParamObject(ctx, 1));
	int dc = ctx.getParams().size() > 2 ? ctx.getParams()[2].getInt() : 10;
	if (!target) {
		ctx.getReturn() = damage;
		return;
	}
	if (target->rollSavingThrow(kSavingThrowReflex, dc))
		ctx.getReturn() = damage / 2;
	else
		ctx.getReturn() = damage;
}

void Functions::getIsPlayableRacialType(Aurora::NWScript::FunctionContext &ctx) {
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!creature) {
		ctx.getReturn() = 0;
		return;
	}
	// KotOR playable racial types — return TRUE for any valid creature (scripts use this as a soft gate).
	ctx.getReturn() = 1;
}

void Functions::effectLinkEffects(Aurora::NWScript::FunctionContext &ctx) {
	// EffectLinkEffects(effect eChildEffect, effect eParentEffect) → effect
	// The parent with the child (and whatever is linked to it) linked to it:
	// applied together with one duration, removed together.
	const Effect *child  = dynamic_cast<const Effect *>(ctx.getParams()[0].getEngineType());
	const Effect *parent = dynamic_cast<const Effect *>(ctx.getParams()[1].getEngineType());

	if (child && parent) {
		ctx.getReturn() = linkEffects(*child, *parent);
		return;
	}

	ctx.getReturn() = static_cast<const Aurora::NWScript::EngineType *>(child ? child : parent);
}

void Functions::getTargetLocation(Aurora::NWScript::FunctionContext &ctx) {
	Location loc;
	Object *target = _game->getModule().getSpellScriptTarget();
	if (target) {
		float x, y, z;
		target->getPosition(x, y, z);
		loc.setPosition(x, y, z);
	}
	ctx.getReturn() = loc;
}

namespace {

/** Immunity type that blocks a given effect, or kImmunityTypeNone. */
int immunityForEffect(KotOREffectType type) {
	switch (type) {
		case kKotOREffectPoison:                return kImmunityTypePoison;
		case kKotOREffectKnockdown:             return kImmunityTypeKnockdown;
		case kKotOREffectParalyze:              return kImmunityTypeParalysis;
		case kKotOREffectStunned:
		case kKotOREffectDroidStun:             return kImmunityTypeStun;
		case kKotOREffectDeath:                 return kImmunityTypeDeath;
		case kKotOREffectSleep:                 return kImmunityTypeSleep;
		case kKotOREffectAbilityDecrease:       return kImmunityTypeAbilityDecrease;
		case kKotOREffectMovementSpeedDecrease: return kImmunityTypeMovementSpeedDecrease;
		default:                                return kImmunityTypeNone;
	}
}

} // End of anonymous namespace

void Functions::getIsLinkImmune(Aurora::NWScript::FunctionContext &ctx) {
	// GetIsLinkImmune(object oTarget, effect eEffect) → int
	// TRUE if the target is immune to the effect or to any effect linked to it.
	ctx.getReturn() = 0;
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	const Effect *effect = dynamic_cast<const Effect *>(ctx.getParams()[1].getEngineType());
	if (!creature || !effect)
		return;

	std::vector<KotOREffectType> types(1, effect->getType());
	for (const Effect &linked : effect->getLinkedEffects())
		types.push_back(linked.getType());

	for (KotOREffectType type : types) {
		const int immunityType = immunityForEffect(type);
		if ((immunityType != kImmunityTypeNone) && creature->isImmune(immunityType)) {
			ctx.getReturn() = 1;
			return;
		}
	}
}

} // End of namespace KotORBase

} // End of namespace Engines
