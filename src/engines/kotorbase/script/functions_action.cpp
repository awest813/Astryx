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
 *  Star Wars: Knights of the Old Republic engine functions assigning actions to objects.
 */

#include "external/glm/geometric.hpp"
#include "external/glm/vec3.hpp"

#include "src/common/error.h"
#include "src/common/debug.h"
#include "src/common/util.h"
#include "src/common/string.h"
#include "src/common/maths.h"

#include "src/aurora/nwscript/functioncontext.h"
#include "src/aurora/talkman.h"

#include "src/engines/kotorbase/types.h"
#include "src/engines/kotorbase/door.h"
#include "src/engines/kotorbase/placeable.h"
#include "src/engines/kotorbase/item.h"
#include "src/engines/kotorbase/location.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/objectcontainer.h"
#include "src/engines/kotorbase/game.h"
#include "src/engines/kotorbase/action.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/effect.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/talent.h"
#include "src/engines/kotorbase/animationnames.h"
#include "src/engines/kotorbase/script/functions.h"

namespace Engines {

namespace KotORBase {

void Functions::getCurrentAction(Aurora::NWScript::FunctionContext &ctx) {
	Creature *object = ObjectContainer::toCreature(ctx.getParams()[0].getObject());
	if (!object) {
		warning("Functions::getCurrentAction(): invalid object");
		ctx.getReturn() = kActionQueueEmpty;
		return;
	}
	const Action *action = object->getCurrentAction();
	if (!action)
		ctx.getReturn() = kActionQueueEmpty;
	else
		ctx.getReturn() = action->type;
}

void Functions::assignCommand(Aurora::NWScript::FunctionContext &ctx) {
	Common::UString script = ctx.getScriptName();
	if (script.empty()) {
		warning("Functions::assignCommand(): missing script name");
		return;
	}
	const Aurora::NWScript::ScriptState &state = ctx.getParams()[1].getScriptState();
	_game->getModule().delayScript(script, state, getParamObject(ctx, 0), ctx.getTriggerer(), 0);
}

void Functions::delayCommand(Aurora::NWScript::FunctionContext &ctx) {
	Common::UString script = ctx.getScriptName();
	if (script.empty()) {
		warning("Functions::delayCommand(): missing script name");
		return;
	}
	uint32_t delay = ctx.getParams()[0].getFloat() * 1000;
	const Aurora::NWScript::ScriptState &state = ctx.getParams()[1].getScriptState();
	_game->getModule().delayScript(script, state, ctx.getCaller(), ctx.getTriggerer(), delay);
}

void Functions::actionStartConversation(Aurora::NWScript::FunctionContext &ctx) {
	const Common::UString &convName = ctx.getParams()[1].getString();
	// The NPC owns the conversation (its dialog when sDialog is empty, OBJECT_SELF
	// of the dialog's scripts), even when the PC is told to start it (as KotOR.js).
	Aurora::NWScript::Object *owner = ctx.getCaller();
	Creature *caller = ObjectContainer::toCreature(owner);
	Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	if (caller && caller->isPC() && target && (target != caller) &&
	    !(ObjectContainer::toCreature(target) && ObjectContainer::toCreature(target)->isPC()))
		owner = target;
	_game->getModule().startConversation(convName, owner);
}

void Functions::actionOpenDoor(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();
	Door *door = ObjectContainer::toDoor(object);
	if (!door) {
		warning("Functions::actionOpenDoor(): object is not a door");
		return;
	}
	door->open(ObjectContainer::toObject(ctx.getCaller()));
}

void Functions::actionCloseDoor(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();
	Door *door = ObjectContainer::toDoor(object);
	if (!door) {
		warning("Functions::actionCloseDoor(): object is not a door");
		return;
	}
	door->close(ObjectContainer::toObject(ctx.getCaller()));
}

void Functions::actionMoveToObject(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller) {
		warning("Functions::actionMoveToObject(): invalid caller");
		return;
	}
	Object *object = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	if (!object)
		object = _game->getModule().getPartyLeader();
	if (!object) {
		warning("Functions::actionMoveToObject(): no target object or party leader");
		return;
	}
	// ActionMoveToObject(object oMoveTo, int bRun=FALSE, float fRange=1.0)
	const bool  run   = ctx.getParams()[1].getInt() != 0;
	const float range = ctx.getParams()[2].getFloat();

	float x, y, z;
	object->getPosition(x, y, z);

	Action action(kActionMoveToPoint);
	action.range = range;
	action.location = glm::vec3(x, y, z);
	action.choreographyFlags = run ? kMoveRun : kMoveWalk;

	// ActionForceMoveToObject(..., float fTimeout=30.0): jump there after that.
	if (ctx.getParams().size() > 3)
		action.timeout = ctx.getParams()[3].getFloat();

	caller->setAttemptedMovementTarget(object);
	caller->addAction(action);
}

void Functions::actionMoveToLocation(Aurora::NWScript::FunctionContext &ctx) {
	// ActionMoveToLocation(location lDestination, int bRun=FALSE)
	// Queue a move-to-point action targeting the given Location engine type.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller)
		return;
	Location *dest = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());
	if (!dest)
		return;
	float x, y, z;
	dest->getPosition(x, y, z);

	Action action(kActionMoveToPoint);
	action.range = 0.1f; // arrive within 0.1 units of the target location
	action.location = glm::vec3(x, y, z);
	action.choreographyFlags = (ctx.getParams()[1].getInt() != 0) ? kMoveRun : kMoveWalk;

	// ActionForceMoveToLocation(location, int bRun=FALSE, float fTimeout=30.0)
	if (ctx.getParams().size() > 2)
		action.timeout = ctx.getParams()[2].getFloat();

	caller->addAction(action);
}

void Functions::actionRandomWalk(Aurora::NWScript::FunctionContext &ctx) {
	// Wander about near here until the actions are cleared.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller)
		return;

	caller->addAction(Action(kActionRandomWalk));
}

void Functions::actionMoveAwayFromObject(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	if (!caller || !target)
		return;
	float callerX, callerY, callerZ;
	float targetX, targetY, targetZ;
	caller->getPosition(callerX, callerY, callerZ);
	target->getPosition(targetX, targetY, targetZ);
	const float distance = MAX<float>(1.0f, ctx.getParams()[2].getFloat());
	glm::vec3 away(callerX - targetX, callerY - targetY, callerZ - targetZ);
	if (glm::length(away) < 0.001f)
		away = glm::vec3(1.0f, 0.0f, 0.0f);
	away = glm::normalize(away) * distance;
	Action action(kActionMoveToPoint);
	action.range = 0.1f;
	action.location = glm::vec3(callerX, callerY, callerZ) + away;
	caller->addAction(action);
}

void Functions::actionMoveAwayFromLocation(Aurora::NWScript::FunctionContext &ctx) {
	// ActionMoveAwayFromLocation(location lMoveAwayFrom, int bRun=FALSE,
	//                            float fMoveAwayRange=40.0f)
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	Location *from = ObjectContainer::toLocation(ctx.getParams()[0].getEngineType());
	if (!caller || !from)
		return;

	float callerX, callerY, callerZ;
	float fromX, fromY, fromZ;
	caller->getPosition(callerX, callerY, callerZ);
	from->getPosition(fromX, fromY, fromZ);

	const float distance = MAX<float>(1.0f, ctx.getParams()[2].getFloat());
	glm::vec3 away(callerX - fromX, callerY - fromY, callerZ - fromZ);
	if (glm::length(away) < 0.001f)
		away = glm::vec3(1.0f, 0.0f, 0.0f);
	away = glm::normalize(away) * distance;

	Action action(kActionMoveToPoint);
	action.range = 0.1f;
	action.location = glm::vec3(callerX, callerY, callerZ) + away;
	caller->addAction(action);
}

void Functions::actionForceMoveToObject(Aurora::NWScript::FunctionContext &ctx) {
	// Alias of ActionMoveToObject for our simple pathfinding
	actionMoveToObject(ctx);
}

void Functions::actionForceMoveToLocation(Aurora::NWScript::FunctionContext &ctx) {
	// Alias of ActionMoveToLocation
	actionMoveToLocation(ctx);
}

void Functions::actionFollowLeader(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller) {
		warning("Functions::actionFollowLeader(): invalid caller");
		return;
	}
	Action action(kActionFollowLeader);
	action.range = 1.0f;
	caller->addAction(action);
}

void Functions::cancelCombat(Aurora::NWScript::FunctionContext &ctx) {
	// CancelCombat(object oidCreature): the creature given, not the caller
	// (the Endar Spire's bridge helper placeable cancels Trask's and the PC's).
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (creature)
		creature->cancelCombat();
}

void Functions::getAttemptedAttackTarget(Aurora::NWScript::FunctionContext &ctx) {
	// GetAttemptedAttackTarget() takes no parameters: it queries the caller.
	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (creature)
		ctx.getReturn() = (Aurora::NWScript::Object *) creature->getAttemptedAttackTarget();
	else
		ctx.getReturn() = (Aurora::NWScript::Object *) nullptr;
}

void Functions::getGoingToBeAttackedBy(Aurora::NWScript::FunctionContext &ctx) {
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);

	Area *area = _game->getModule().getCurrentArea();
	if (!target || !area)
		return;

	for (Creature *creature : area->getCreatures()) {
		if (!creature || creature->isDead() || !creature->isInCombat())
			continue;

		if (creature->getAttemptedAttackTarget() == target) {
			ctx.getReturn() = creature;
			return;
		}
	}
}

void Functions::getLastAttackMode(Aurora::NWScript::FunctionContext &ctx) {
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!creature || !creature->isInCombat()) {
		ctx.getReturn() = 0;
		return;
	}

	const int feat = creature->getLastCombatFeatUsed();
	ctx.getReturn() = feat >= 0 ? feat : 0;
}

void Functions::getLastAttackType(Aurora::NWScript::FunctionContext &ctx) {
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	if (!creature) {
		ctx.getReturn() = 0;
		return;
	}

	// KotOR attack-type constants are not fully modeled yet; expose the last
	// recorded attack result so scripts that only check hit/miss still work.
	ctx.getReturn() = creature->getLastAttackResult();
}

void Functions::getAttemptedSpellTarget(Aurora::NWScript::FunctionContext &ctx) {
	// GetAttemptedSpellTarget() takes no parameters: it queries the caller.
	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (creature)
		ctx.getReturn() = (Aurora::NWScript::Object *) creature->getAttemptedAttackTarget();
	else
		ctx.getReturn() = (Aurora::NWScript::Object *) nullptr;
}

void Functions::clearAllActions(Aurora::NWScript::FunctionContext &ctx) {
	// ClearAllActions operates on the calling object only.  Falling back to the
	// party leader when the caller is null would clear the wrong creature's queue
	// during cinematic sequences where NPCs (not the PC) are the callers.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller)
		return;
	caller->clearActions();
}

void Functions::setFacing(Aurora::NWScript::FunctionContext &ctx) {
	// SetFacing(float fDirection): degrees, DIRECTION_EAST 0, DIRECTION_NORTH 90.
	const float facing = ctx.getParams()[0].getFloat();

	Object *object = ObjectContainer::toObject(ctx.getCaller());
	if (object)
		object->setOrientation(0.0f, 0.0f, 1.0f, scriptFacingToOrientation(facing));
}

void Functions::actionEquipItem(Aurora::NWScript::FunctionContext &ctx) {
	Item *item = dynamic_cast<Item *>(ObjectContainer::toObject(ctx.getParams()[0].getObject()));
	int slot = ctx.getParams()[1].getInt();
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !item)
		return;
	Common::UString resRef = item->getTemplateResRef();
	if (resRef.empty())
		resRef = item->getTag();
	if (item->isNonEquippable() ||
	    _game->getModule().isItemNonEquippable(resRef) ||
	    _game->getModule().isItemNonEquippable(item->getTag()))
		return;
	caller->equipItem(resRef, static_cast<InventorySlot>(slot));
}

void Functions::actionUnequipItem(Aurora::NWScript::FunctionContext &ctx) {
	Item *item = dynamic_cast<Item *>(ObjectContainer::toObject(ctx.getParams()[0].getObject()));
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !item)
		return;
	// In the real engine this would be queued, but we can safely handle it directly.
	for (int i = static_cast<int>(kInventorySlotHead); i < static_cast<int>(kInventorySlotMAX); ++i) {
		InventorySlot slot = static_cast<InventorySlot>(i);
		if (caller->getEquipedItem(slot) == item) {
			caller->equipItem("", slot);
			break;
		}
	}
}

void Functions::actionPickUpItem(Aurora::NWScript::FunctionContext &ctx) {
	// Pick up an item from a container or the ground into caller's inventory.
	// For the Endar Spire milestone, items are primarily created via
	// CreateItemOnObject, so this is a lightweight queue-based stub.
	Object *itemObj = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !itemObj)
		return;
	Action action(kActionPickUpItem);
	action.object = itemObj;
	action.range  = 1.5f;   // Must be within 1.5 units to pick up
	caller->addAction(action);
}

void Functions::actionAttack(Aurora::NWScript::FunctionContext &ctx) {
	Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !target)
		return;
	Action action(kActionAttackObject);
	action.object = target;
	caller->addAction(action);
}

void Functions::cutsceneAttack(Aurora::NWScript::FunctionContext &ctx) {
	// CutsceneAttack(object oTarget, int nAnimation, int nAttackResult, int nDamage)
	//
	// nAttackResult uses the retail ATTACK_RESULT_* script constants:
	// 1 hit, 2 critical hit, 3 automatic hit, 4 miss, 5 resisted, 6 failed,
	// 8 parried, 9 deflected. nAnimation is the animations.2da row the attacker
	// plays (KotOR.js); without it, the attack of the weapon held.
	static const int kScriptAttackResultMiss      = 4;
	static const int kScriptAttackResultResisted  = 5;
	static const int kScriptAttackResultFailed    = 6;
	static const int kScriptAttackResultParried   = 8;
	static const int kScriptAttackResultDeflected = 9;

	Object *target = ObjectContainer::toObject(getParamObject(ctx, 0));
	const int animation = ctx.getParams()[1].getInt();
	const int attackResult = ctx.getParams()[2].getInt();
	const int damage = ctx.getParams()[3].getInt();

	Creature *attacker = ObjectContainer::toCreature(ctx.getCaller());
	if (!attacker || !target)
		return;

	const bool miss = (attackResult == kScriptAttackResultMiss)     ||
	                  (attackResult == kScriptAttackResultResisted) ||
	                  (attackResult == kScriptAttackResultFailed)   ||
	                  (attackResult == kScriptAttackResultParried)  ||
	                  (attackResult == kScriptAttackResultDeflected);

	int flags = 0;
	if (miss) {
		flags |= kCutsceneAttackForceMiss | kCutsceneAttackNoDamage;
	} else {
		flags |= kCutsceneAttackForceHit | kCutsceneAttackPlayReaction;

		Creature *victim = ObjectContainer::toCreature(target);
		if (damage <= 0 || !victim) {
			flags |= kCutsceneAttackNoDamage;
		} else {
			if ((damage >= victim->getCurrentHitPoints()) && !victim->getMinOneHitPoints())
				flags |= kCutsceneAttackFinishingBlow;

			// Applied when the blow lands (Creature::performCutsceneAttack).
		}
	}

	Action action(kActionCutsceneAttack, target, flags);
	action.actionID = animation;
	action.damage = (miss || (flags & kCutsceneAttackNoDamage)) ? 0 : damage;
	attacker->addAction(action);
}

void Functions::cutsceneMove(Aurora::NWScript::FunctionContext &ctx) {
	// CutsceneMove(object oCreature, vector vDestination, int nMovementRate)
	Creature *who = ObjectContainer::toCreature(ctx.getParams()[0].getObject());
	if (!who)
		return;
	float x, y, z;
	ctx.getParams()[1].getVector(x, y, z);
	int movementRate = ctx.getParams()[2].getInt();
	Action action(kActionMoveToPoint);
	action.range = 0.1f;
	action.location = glm::vec3(x, y, z);
	action.choreographyFlags = movementRate > 0 ? 1 : 0;
	who->addAction(action);
}

void Functions::getLastAttacker(Aurora::NWScript::FunctionContext &ctx) {
	Aurora::NWScript::Object *object = ctx.getParams()[0].getObject();
	ctx.getReturn() = static_cast<Aurora::NWScript::Object *>(nullptr);
	// A door or container being bashed knows who hit it, too.
	if (Creature *creature = ObjectContainer::toCreature(object))
		ctx.getReturn() = creature->getLastHostileActor();
	else if (Situated *situated = ObjectContainer::toSituated(object))
		ctx.getReturn() = situated->getLastHostileActor();

}

void Functions::actionSpeakString(Aurora::NWScript::FunctionContext &ctx) {
	const Common::UString &str = ctx.getParams()[0].getString();
	const int talkVolume = (ctx.getParams().size() > 1) ? ctx.getParams()[1].getInt() : 0;
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	if (!caller || str.empty())
		return;

	// TALKVOLUME_SILENT_TALK (3) and TALKVOLUME_SILENT_SHOUT (4) are internal
	// AI broadcasts (e.g. "GEN_I_WAS_ATTACKED") and must never appear on screen.
	if (talkVolume >= 3)
		return;

	_game->getModule().showFloatingText(caller, str);
	if (!caller->playBarkSound())
		caller->playSound("m_select", true);
}

void Functions::speakString(Aurora::NWScript::FunctionContext &ctx) {
	actionSpeakString(ctx);
}

void Functions::speakOneLinerConversation(Aurora::NWScript::FunctionContext &ctx) {
	// SpeakOneLinerConversation(string sDialogResRef="", object oTokenTarget=OBJECT_SELF)
	const Common::UString &dialog = ctx.getParams()[0].getString();
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 1));
	if (!target)
		target = ObjectContainer::toObject(ctx.getCaller());

	if (!dialog.empty()) {
		_game->getModule().delayConversation(dialog, target);
		return;
	}

	if (target)
		_game->getModule().showFloatingText(target, target->getName());
}

void Functions::actionSpeakStringByStrRef(Aurora::NWScript::FunctionContext &ctx) {
	const uint32_t strRef = static_cast<uint32_t>(ctx.getParams()[0].getInt());
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	if (!caller)
		return;

	Common::UString text = TalkMan.getString(strRef);
	if (text.empty())
		text = Common::String::format("<strref:%u>", strRef);

	_game->getModule().showFloatingText(caller, text);
	if (!caller->playBarkSound())
		caller->playSound("m_select", true);
}

void Functions::actionPlayAnimation(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller)
		return;

	// ActionPlayAnimation(int nAnimation, float fSpeed=1.0, float fDurationSeconds=0.0)
	const int animID = ctx.getParams()[0].getInt();

	const float speed  = ctx.getParams()[1].getFloat();
	const float length = ctx.getParams()[2].getFloat();

	// See ActionExecutor::executePlayAnimation() for what the duration means.
	Action action(kActionPlayAnimation);
	action.actionID = animID;
	action.range = speed > 0.0f ? speed : 1.0f;
	action.startTime = length;
	action.step = 0;
	caller->addAction(action);
}

void Functions::playAnimation(Aurora::NWScript::FunctionContext &ctx) {
	// PlayAnimation is the immediate form: it fires now regardless of the action
	// queue.  Uses the same ID→name table but bypasses any pending action state.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller)
		return;
	const int animID = ctx.getParams()[0].getInt();
	const Common::UString animName = caller->getScriptAnimationName(animID);
	if (animName.empty())
		return;
	float speed  = ctx.getParams()[1].getFloat();
	float length = ctx.getParams()[2].getFloat();
	// restart=false: immediate play does not loop-restart a running animation.
	caller->playAnimation(animName, false, length, speed > 0.0f ? speed : 1.0f);
}

void Functions::actionJumpToObject(Aurora::NWScript::FunctionContext &ctx) {
	// Immediately teleport the caller to the position of the target object.
	// This is the action-queued variant of JumpToObject; for the Endar Spire
	// milestone both variants behave identically (instant teleport, no path).
	jumpToObject(ctx);
}

void Functions::actionJumpToLocation(Aurora::NWScript::FunctionContext &ctx) {
	// Immediately teleport the caller to the given location.
	// Delegates to the already-implemented JumpToLocation function.
	jumpToLocation(ctx);
}

void Functions::actionPauseConversation(Aurora::NWScript::FunctionContext &ctx) {
	// Queued: the conversation holds once the actor reaches this point of its
	// action queue, until a queued ActionResumeConversation.
	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (creature)
		creature->addAction(Action(kActionPauseConversation));
	else
		_game->getModule().setConversationPaused(true);
}

void Functions::actionResumeConversation(Aurora::NWScript::FunctionContext &ctx) {
	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (creature)
		creature->addAction(Action(kActionResumeConversation));
	else
		_game->getModule().setConversationPaused(false);
}

void Functions::actionInteractObject(Aurora::NWScript::FunctionContext &ctx) {
	Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !target)
		return;
	Action action(kActionUseObject);
	action.object = target;
	action.range = 1.5f;
	caller->addAction(action);
}

void Functions::actionUseFeat(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	Object *target = ObjectContainer::toObject(ctx.getParams()[1].getObject());
	if (!caller)
		return;
	const int featID = ctx.getParams()[0].getInt();
	caller->setLastCombatFeatUsed(featID);
	caller->queueCombatFeat(featID);
	if (target) {
		caller->setAttemptedAttackTarget(target);
		Action action(kActionAttackObject);
		action.object = target;
		caller->addAction(action);
	}
}

void Functions::actionUseTalentOnObject(Aurora::NWScript::FunctionContext &ctx) {
	const Talent *talent = ObjectContainer::toTalent(ctx.getParams()[0].getEngineType());
	Object *target = ObjectContainer::toObject(ctx.getParams()[1].getObject());
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !talent || !talent->isValid())
		return;
	// Force powers and item spells are cast like ActionCastSpellAtObject.
	if (talent->getType() == kTalentTypeSpell) {
		caller->addAction(makeTalentSpellAction(*caller, *talent, target ? target : caller));
		return;
	}
	if (talent->getType() == kTalentTypeFeat) {
		caller->setLastCombatFeatUsed(talent->getID());
		caller->queueCombatFeat(talent->getID());
		if (target) {
			caller->setAttemptedAttackTarget(target);
			Action action(kActionAttackObject);
			action.object = target;
			caller->addAction(action);
		}
		return;
	}
	if (talent->getType() == kTalentTypeSkill && target) {
		Action action(kActionUseObject);
		action.object = target;
		action.range = 1.5f;
		caller->addAction(action);
	}
}

void Functions::actionUseTalentAtLocation(Aurora::NWScript::FunctionContext &ctx) {
	const Talent *talent = ObjectContainer::toTalent(ctx.getParams()[0].getEngineType());
	Location *target = ObjectContainer::toLocation(ctx.getParams()[1].getEngineType());
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !talent || !talent->isValid() || !target)
		return;
	if (talent->getType() == kTalentTypeSpell) {
		Action spell = makeTalentSpellAction(*caller, *talent, nullptr);
		float sx, sy, sz;
		target->getPosition(sx, sy, sz);
		spell.location = glm::vec3(sx, sy, sz);
		caller->addAction(spell);
		return;
	}
	if (talent->getType() == kTalentTypeFeat)
		caller->setLastCombatFeatUsed(talent->getID());
	if (talent->getType() == kTalentTypeFeat)
		caller->queueCombatFeat(talent->getID());
	float x, y, z;
	target->getPosition(x, y, z);
	Action action(kActionMoveToPoint);
	action.range = 0.1f;
	action.location = glm::vec3(x, y, z);
	caller->addAction(action);
}

void Functions::actionWait(Aurora::NWScript::FunctionContext &ctx) {
	// Queue a wait action with the specified duration (seconds).
	// The action executor pops it immediately after the first tick; this is
	// sufficient for any script that only needs to yield briefly.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller)
		return;
	// Store the wait duration in the `range` field (repurposed as a float
	// payload; the executor currently completes the wait on the first tick).
	Action action(kActionWait);
	action.range = ctx.getParams()[0].getFloat();
	caller->addAction(action);
}

void Functions::getUserActionsPending(Aurora::NWScript::FunctionContext &ctx) {
	// Returns TRUE if the calling creature has any actions in its queue.
	// Cinematic scripts use this in wait loops:
	//   while (GetUserActionsPending()) { ActionWait(0.1); }
	// Returning a hardcoded 0 caused those loops to never execute.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	ctx.getReturn() = (caller && caller->getCurrentAction()) ? 1 : 0;
}

void Functions::noClicksFor(Aurora::NWScript::FunctionContext &ctx) {
	const float duration = ctx.getParams()[0].getFloat();
	_game->getModule().noClicksFor(duration);
}

void Functions::actionPutDownItem(Aurora::NWScript::FunctionContext &ctx) {
	Item *item = dynamic_cast<Item *>(ObjectContainer::toObject(ctx.getParams()[0].getObject()));
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !item)
		return;

	Action action(kActionDropItem);
	action.object = item;
	float x, y, z;
	caller->getPosition(x, y, z);
	action.location = glm::vec3(x, y, z);
	caller->addAction(action);
}

void Functions::actionCastSpellAtObject(Aurora::NWScript::FunctionContext &ctx) {
	int spellID = ctx.getParams()[0].getInt();
	Object *target = ObjectContainer::toObject(ctx.getParams()[1].getObject());

	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !target)
		return;

	Action action(kActionCastSpell);
	action.object = target;
	action.actionID = spellID;
	// ActionCastSpellAtObject(nSpell, oTarget, nMetaMagic, bCheat, ...)
	action.cheat = (ctx.getParams().size() > 3) && (ctx.getParams()[3].getInt() != 0);
	caller->addAction(action);
}

void Functions::actionCastSpellAtLocation(Aurora::NWScript::FunctionContext &ctx) {
	int spellID = ctx.getParams()[0].getInt();
	Location *target = ObjectContainer::toLocation(ctx.getParams()[1].getEngineType());

	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (!caller || !target)
		return;

	float x, y, z;
	target->getPosition(x, y, z);
	Action action(kActionCastSpell);
	action.location = glm::vec3(x, y, z);
	action.actionID = spellID;
	// ActionCastSpellAtLocation(nSpell, lTargetLocation, nMetaMagic, bCheat, ...)
	action.cheat = (ctx.getParams().size() > 3) && (ctx.getParams()[3].getInt() != 0);
	caller->addAction(action);
}

void Functions::actionBarkString(Aurora::NWScript::FunctionContext &ctx) {
	const uint32_t strRef = static_cast<uint32_t>(ctx.getParams()[0].getInt());
	Common::UString text = TalkMan.getString(strRef);
	if (text.empty())
		text = Common::String::format("<strref:%u>", strRef);
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	const Common::UString who = caller ? caller->getTag() : Common::UString("(unknown)");
	if (caller)
		_game->getModule().showFloatingText(caller, text);

	if (caller && !caller->playBarkSound())
		caller->playSound("m_select", true);
	status("ActionBarkString [%s]: %s", who.c_str(), text.c_str());
}

// ---------------------------------------------------------------------------
// Item transfer actions
// ---------------------------------------------------------------------------

void Functions::actionGiveItem(Aurora::NWScript::FunctionContext &ctx) {
	// ActionGiveItem(object oItem, object oGiveTo)
	// Transfer an item from the caller's inventory (creature or placeable) to oGiveTo's inventory.
	Object *itemObj      = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Object *giveTo       = ObjectContainer::toObject(ctx.getParams()[1].getObject());
	Object *callerObj    = ObjectContainer::toObject(ctx.getCaller());
	Creature *caller     = ObjectContainer::toCreature(callerObj);
	Placeable *callerPlc = ObjectContainer::toPlaceable(callerObj);
	Creature *target     = ObjectContainer::toCreature(giveTo);
	Placeable *targetPlc = ObjectContainer::toPlaceable(giveTo);
	if (!itemObj || (!target && !targetPlc) || callerObj == giveTo)
		return;

	Common::UString resRef = itemObj->getTemplateResRef();
	if (resRef.empty())
		resRef = itemObj->getTag();
	if (resRef.empty())
		return;

	Item *item = dynamic_cast<Item *>(itemObj);
	const int count = item ? MAX(1, item->getStackSize()) : 1;

	if (target)
		_game->getModule().getInventoryOf(*target).addItem(resRef, count);
	else
		targetPlc->getInventory().addItem(resRef, count);

	if (caller) {
		for (int s = 0; s < kInventorySlotMAX; ++s) {
			const InventorySlot slot = static_cast<InventorySlot>(s);
			Item *eq = caller->getEquipedItem(slot);
			if (eq && (eq == itemObj || eq->getTemplateResRef().equalsIgnoreCase(resRef))) {
				caller->equipItem("", slot);
				break;
			}
		}
		_game->getModule().getInventoryOf(*caller).removeItem(resRef, count);
	} else if (callerPlc) {
		callerPlc->getInventory().removeItem(resRef, count);
	}

	noteItemTransfer(itemObj->getName(), caller, target);
}

void Functions::noteItemTransfer(const Common::UString &name, Creature *from, Creature *to) {
	// Only what enters or leaves the party shows in the status summary
	Module &module = _game->getModule();

	const bool fromParty = from && module.isObjectPartyMember(from);
	const bool toParty   = to   && module.isObjectPartyMember(to);

	if (toParty && !fromParty)
		module.getStatusSummary().addItemReceived(name);
	else if (fromParty && !toParty)
		module.getStatusSummary().addItemLost();
}

void Functions::actionTakeItem(Aurora::NWScript::FunctionContext &ctx) {
	// ActionTakeItem(object oItem, object oTakeFrom)
	// Remove an item from oTakeFrom's inventory (creature or placeable) and give it to the caller.
	Object *itemObj      = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	Object *takeFrom     = ObjectContainer::toObject(ctx.getParams()[1].getObject());
	Object *callerObj    = ObjectContainer::toObject(ctx.getCaller());
	Creature *caller     = ObjectContainer::toCreature(callerObj);
	Placeable *callerPlc = ObjectContainer::toPlaceable(callerObj);
	Creature *source     = ObjectContainer::toCreature(takeFrom);
	Placeable *sourcePlc = ObjectContainer::toPlaceable(takeFrom);
	if (!itemObj || (!source && !sourcePlc) || callerObj == takeFrom)
		return;

	Common::UString resRef = itemObj->getTemplateResRef();
	if (resRef.empty())
		resRef = itemObj->getTag();
	if (resRef.empty())
		return;

	Item *item = dynamic_cast<Item *>(itemObj);
	const int count = item ? MAX(1, item->getStackSize()) : 1;

	if (source) {
		for (int s = 0; s < kInventorySlotMAX; ++s) {
			const InventorySlot slot = static_cast<InventorySlot>(s);
			Item *eq = source->getEquipedItem(slot);
			if (eq && (eq == itemObj || eq->getTemplateResRef().equalsIgnoreCase(resRef))) {
				source->equipItem("", slot);
				break;
			}
		}
		_game->getModule().getInventoryOf(*source).removeItem(resRef, count);
	} else {
		sourcePlc->getInventory().removeItem(resRef, count);
	}

	if (caller)
		_game->getModule().getInventoryOf(*caller).addItem(resRef, count);
	else if (callerPlc)
		callerPlc->getInventory().addItem(resRef, count);

	noteItemTransfer(itemObj->getName(), source, caller);
}

void Functions::giveItem(Aurora::NWScript::FunctionContext &ctx) {
	// GiveItem(object oItem, object oGiveTo) — immediate, non-queued form.
	// Delegates to the queued implementation since our executor handles
	// ActionGiveItem instantly.
	actionGiveItem(ctx);
}

// ---------------------------------------------------------------------------
// ActionDoCommand — execute a captured script state now
// ---------------------------------------------------------------------------

void Functions::actionDoCommand(Aurora::NWScript::FunctionContext &ctx) {
	// ActionDoCommand(action aAction): run the closure once the caller's
	// earlier queued actions are done (e.g. walk somewhere, then destroy self).
	Common::UString script = ctx.getScriptName();
	if (script.empty())
		return;

	const Aurora::NWScript::ScriptState &state = ctx.getParams()[0].getScriptState();

	Creature *creature = ObjectContainer::toCreature(ctx.getCaller());
	if (!creature) {
		// Only creatures have an action queue; others run it right away.
		_game->getModule().delayScript(script, state, ctx.getCaller(), ctx.getTriggerer(), 0);
		return;
	}

	Action action(kActionDoCommand);
	action.script = script;
	action.scriptState = std::make_shared<Aurora::NWScript::ScriptState>(state);
	creature->addAction(action);
}

// ---------------------------------------------------------------------------
// ActionUseSkill
// ---------------------------------------------------------------------------

void Functions::actionUseSkill(Aurora::NWScript::FunctionContext &ctx) {
	// ActionUseSkill(int nSkill, object oTarget, int nSubSkill=0, object oItemUsed=OBJECT_INVALID)
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	Object   *target = ObjectContainer::toObject(ctx.getParams()[1].getObject());
	if (!caller || !target)
		return;

	const int skill    = ctx.getParams()[0].getInt();
	const int subSkill = ctx.getParams()[2].getInt();

	// SUBSKILL_FLAGTRAP, SUBSKILL_RECOVERTRAP, SUBSKILL_EXAMINETRAP
	static const int kSubSkillFlagTrap    = 100;
	static const int kSubSkillRecoverTrap = 101;
	static const int kSubSkillExamineTrap = 102;

	Situated *situated = ObjectContainer::toSituated(target);

	if ((skill == kSkillSecurity) && situated && situated->isLocked()) {
		// Pick the lock, with a security tunneler if one is given.
		Action action(kActionOpenLock, target);
		action.range = 1.5f;
		if (Item *item = ObjectContainer::toItem(ctx.getParams()[3].getObject()))
			action.item = item->getTemplateResRef().empty() ? item->getTag() : item->getTemplateResRef();

		caller->addAction(action);
		return;
	}

	if (skill == kSkillDemolitions) {
		ActionType type = kActionDisableTrap;
		if (subSkill == kSubSkillFlagTrap)
			type = kActionFlagTrap;
		else if (subSkill == kSubSkillRecoverTrap)
			type = kActionRecoverTrap;
		else if (subSkill == kSubSkillExamineTrap)
			type = kActionExamineTrap;

		caller->addAction(Action(type, target));
		return;
	}

	// Anything else: use the object; its OnUsed script does the skill check.
	Action action(kActionUseObject);
	action.object = target;
	action.range  = 1.5f;
	caller->addAction(action);
}

// ---------------------------------------------------------------------------
// SetFacingPoint — rotate caller toward a world position
// ---------------------------------------------------------------------------

void Functions::setFacingPoint(Aurora::NWScript::FunctionContext &ctx) {
	// SetFacingPoint(vector vTarget): turn the caller towards vTarget.
	Object *caller = ObjectContainer::toObject(ctx.getCaller());
	if (!caller)
		return;

	float tx, ty, tz;
	ctx.getParams()[0].getVector(tx, ty, tz);

	float cx, cy, cz;
	caller->getPosition(cx, cy, cz);
	if ((std::fabs(tx - cx) < 0.0001f) && (std::fabs(ty - cy) < 0.0001f))
		return;

	caller->makeLookAt(tx, ty);
}

void Functions::actionEquipMostDamagingMelee(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (caller)
		caller->equipMostDamagingMelee();
}

void Functions::actionEquipMostDamagingRanged(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (caller)
		caller->equipMostDamagingRanged();
}

void Functions::actionRest(Aurora::NWScript::FunctionContext &ctx) {
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (caller) {
		Action action(kActionRest);
		caller->addAction(action);
	}
}

void Functions::getIsResting(Aurora::NWScript::FunctionContext &ctx) {
	Creature *creature = ObjectContainer::toCreature(getParamObject(ctx, 0));
	ctx.getReturn() = (creature && creature->isResting()) ? 1 : 0;
}

void Functions::actionCircleObject(Aurora::NWScript::FunctionContext &ctx) {
	Object *target = ObjectContainer::toObject(ctx.getParams()[0].getObject());
	float radius = ctx.getParams()[1].getFloat();
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	if (caller && target) {
		Action action(kActionMoveToPoint); // Simple alias for now
		float x, y, z;
		target->getPosition(x, y, z);
		action.location = glm::vec3(x + radius, y, z);
		caller->addAction(action);
	}
}

void Functions::actionLockObject(Aurora::NWScript::FunctionContext &ctx) {
	// ActionLockObject(object oTarget): walk up to it, close and lock it.
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	Situated *target = ObjectContainer::toSituated(getParamObject(ctx, 0));
	if (!caller || !target)
		return;

	Action action(kActionLock, target);
	action.range = 2.0f;
	caller->addAction(action);
}

void Functions::actionUnlockObject(Aurora::NWScript::FunctionContext &ctx) {
	// ActionUnlockObject(object oTarget): walk up to it and pick the lock (Security).
	Creature *caller = ObjectContainer::toCreature(ctx.getCaller());
	Situated *target = ObjectContainer::toSituated(getParamObject(ctx, 0));
	if (!caller || !target)
		return;

	Action action(kActionOpenLock, target);
	action.range = 1.5f;
	caller->addAction(action);
}

void Functions::actionCastFakeSpellAtObject(Aurora::NWScript::FunctionContext &ctx) {
	// ActionCastFakeSpellAtObject(int nSpell, object oTarget, int nProjectilePathType=0):
	// the caster goes through the motions of casting, with no effect.
	const int spellId = ctx.getParams()[0].getInt();
	Object *target = ObjectContainer::toObject(getParamObject(ctx, 1));

	Creature *caster = ObjectContainer::toCreature(ctx.getCaller());
	if (!caster || !target)
		return;

	Action action(kActionCastSpell);
	action.object = target;
	action.actionID = spellId;
	action.cheat = true;
	action.fake = true;
	caster->addAction(action);
}

void Functions::actionCastFakeSpellAtLocation(Aurora::NWScript::FunctionContext &ctx) {
	// ActionCastFakeSpellAtLocation(int nSpell, location lTarget, int nProjectilePathType=0)
	const int spellId = ctx.getParams()[0].getInt();
	const Location *target = ObjectContainer::toLocation(ctx.getParams()[1].getEngineType());

	Creature *caster = ObjectContainer::toCreature(ctx.getCaller());
	if (!caster || !target)
		return;

	float x, y, z;
	target->getPosition(x, y, z);

	Action action(kActionCastSpell);
	action.location = glm::vec3(x, y, z);
	action.actionID = spellId;
	action.cheat = true;
	action.fake = true;
	caster->addAction(action);
}

} // End of namespace KotORBase

} // End of namespace Engines
