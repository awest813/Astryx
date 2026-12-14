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
 *  Basic type definitions for KotOR games.
 */

#ifndef ENGINES_KOTORBASE_TYPES_H
#define ENGINES_KOTORBASE_TYPES_H

#include "src/common/ustring.h"

namespace Engines {

namespace KotORBase {

/** Object type, matches the bitfield in nwscript.nss */
enum ObjectType {
	kObjectTypeCreature     = 1U << 0,
	kObjectTypeItem         = 1U << 1,
	kObjectTypeTrigger      = 1U << 2,
	kObjectTypeDoor         = 1U << 3,
	kObjectTypeAreaOfEffect = 1U << 4,
	kObjectTypeWaypoint     = 1U << 5,
	kObjectTypePlaceable    = 1U << 6,
	kObjectTypeStore        = 1U << 7,
	kObjectTypeEncounter    = 1U << 8,
	kObjectTypeSound        = 1U << 9,

	kObjectTypeInvalid      = 0x7FFF,
	kObjectTypeAll          = 0x7FFF,

	kObjectTypeMAX          = 0x7FFF,

	kObjectTypeArea         = 1U << 29, ///< Fake value for an area object.
	kObjectTypeModule       = 1U << 30, ///< Fake value for a module object.
	kObjectTypeSelf         = 1U << 31  ///< Fake value to describe the calling object in a script.
};

enum Script {
	kScriptAccelerate    =  0,
	kScriptActivateItem      ,
	kScriptAnimate           ,
	kScriptAquireItem        ,
	kScriptAttacked          ,
	kScriptBlocked           ,
	kScriptBreak             ,
	kScriptClick             ,
	kScriptClosed            ,
	kScriptCreate            ,
	kScriptDamaged           ,
	kScriptDeath             ,
	kScriptDialogue          ,
	kScriptDisarm            ,
	kScriptDisturbed         ,
	kScriptEndDialogue       ,
	kScriptEndRound          ,
	kScriptEnter             ,
	kScriptExhausted         ,
	kScriptExit              ,
	kScriptFailToOpen        ,
	kScriptFire              ,
	kScriptHeartbeart        ,
	kScriptHeartbeat         ,
	kScriptHitBullet         ,
	kScriptHitFollower       ,
	kScriptHitObstacle       ,
	kScriptHitWorld          ,
	kScriptLock              ,
	kScriptModuleLoad        ,
	kScriptModuleStart       ,
	kScriptNotice            ,
	kScriptOpen              ,
	kScriptOpenStore         ,
	kScriptPlayerDeath       ,
	kScriptPlayerDying       ,
	kScriptPlayerLevelUp     ,
	kScriptPlayerRespawn     ,
	kScriptPlayerRest        ,
	kScriptRest              ,
	kScriptSpawn             ,
	kScriptSpellCastAt       ,
	kScriptTrackLoop         ,
	kScriptTrapTriggered     ,
	kScriptUnaquireItem      ,
	kScriptUnlock            ,
	kScriptUsed              ,
	kScriptUserdefined       ,

	kScriptMAX
};

enum Gender {
	kGenderMale = 0,
	kGenderFemale,
	kGenderBoth,
	kGenderOther,
	kGenderNone
};


enum Skin {
	kSkinA = 0,
	kSkinB,
	kSkinC,
	kSkinH, // KotOR 2

	kSkinMAX
};

enum Class {
	kClassSoldier = 0,
	kClassScout,
	kClassScoundrel,
	kClassJediGuardian,
	kClassJediConsular,
	kClassJediSentinel,
	kClassExpertDroid,
	kClassCombatDroid,
	kClassMinion,

	// KotOR 2 classes
	kClassTechSpecialist,
	kClassBountyHunter,
	kClassJediWeaponMaster,
	kClassJediMaster,
	kClassJediWatchMan,
	kClassSithMarauder,
	kClassSithLord,
	kClassSithAssassin,

	kClassInvalid = 255
};

enum Race {
	kRaceUnknown = 0,
	kRaceElf,
	kRaceGnome,
	kRaceHalfling,
	kRaceHalfElf,
	kRaceDroid,
	kRaceHuman,
	kRaceAll,
	kRaceInvalid
};

enum SubRace {
	kSubRaceNone = 0,
	kSubRaceWookie
};

enum Faction {
	kFactionInvalid = -1,

	kFactionPlayer   = 0, ///< Row 0 of repute.2da.
	kFactionHostile1 = 1,
	kFactionFriendly1,
	kFactionHostile2,
	kFactionFriendly2,
	kFactionNeutral,
	kFactionInsane,
	kFactionPTatTuskan,
	kFactionGlbXor,
	kFactionSurrender1,
	kFactionSurrender2,
	kFactionPredator,
	kFactionPrey,
	kFactionTrap,
	kFactionEndarSpire,
	kFactionRancor,
	kFactionGizka1,
	kFactionGizka2,

	// Kotor 2 related factions.
	kFactionSelfLoathing = 21,
	kFactionOneOnOne,
	kFactionPartyPuppet
};

/** Attack result codes returned by GetLastAttackResult (NWN/KotOR convention). */
enum AttackResult {
	kAttackResultInvalid               = 0,
	kAttackResultHitSuccessful         = 1,
	kAttackResultMiss                  = 2,
	kAttackResultAttackTargetDestroyed = 3,
	kAttackResultCriticalHitSuccessful = 4
};

/** Immunity type codes used by EffectImmunity / GetIsImmune. */
enum ImmunityType {
	kImmunityTypeNone              = 0,
	kImmunityTypeMindSpells        = 1,
	kImmunityTypePoison            = 2,
	kImmunityTypeDisease           = 3,
	kImmunityTypeCriticalHits      = 4,
	kImmunityTypeDeath             = 5,
	kImmunityTypeKnockdown         = 6,
	kImmunityTypeParalysis         = 7,
	kImmunityTypeFear              = 8,
	kImmunityTypeStun              = 9,
	kImmunityTypeSleep             = 10,
	kImmunityTypeAbilityDecrease   = 11,
	kImmunityTypeDazed             = 12,
	kImmunityTypeConfusion         = 13,
	kImmunityTypeMovementSpeedDecrease = 14,
	kImmunityTypeBlindness         = 15,
	kImmunityTypeDeafness          = 16
};

enum Skill {
	kSkillComputerUse = 0,
	kSkillDemolitions,
	kSkillStealth,
	kSkillAwareness,
	kSkillPersuade,
	kSkillRepair,
	kSkillSecurity,
	kSkillTreatInjury,

	kSkillMAX
};

enum Ability {
	kAbilityStrength = 0,
	kAbilityDexterity,
	kAbilityConstitution,
	kAbilityIntelligence,
	kAbilityWisdom,
	kAbilityCharisma
};

enum SavingThrow {
	kSavingThrowFortitude = 0,
	kSavingThrowReflex,
	kSavingThrowWill
};

enum DamageType {
	kDamageTypeBludgeoning = 1,
	kDamageTypePiercing    = 2,
	kDamageTypeSlashing    = 4,
	kDamageTypeEnergy      = 8,
	kDamageTypeFire        = 16,
	kDamageTypeCold        = 32,
	kDamageTypeLightSide   = 64,
	kDamageTypeDarkSide    = 128,
	kDamageTypeSonic       = 256,
	kDamageTypeUniversal   = 512
};

enum InventorySlot {
	kInventorySlotHead         = 0,
	kInventorySlotBody         = 1,
	kInventorySlotHands        = 3,
	kInventorySlotRightWeapon  = 4,
	kInventorySlotLeftWeapon   = 5,
	kInventorySlotLeftArm      = 7,
	kInventorySlotRightArm     = 8,
	kInventorySlotImplant      = 9,
	kInventorySlotBelt         = 10,
	kInventorySlotCWeaponL     = 14,
	kInventorySlotCWeaponR     = 15,
	kInventorySlotCWeaponB     = 16,
	kInventorySlotCArmour      = 17,
	kInventorySlotRightWeapon2 = 18,
	kInventorySlotLeftWeapon2  = 19,

	kInventorySlotMAX          = 20,
	kInventorySlotInvalid      = 255
};

enum DoorAction {
	kDoorActionOpen   = 0,
	kDoorActionUnlock = 1,
	kDoorActionBash   = 2,
	kDoorActionIgnore = 3,
	kDoorActionKnock  = 4
};

enum ActionType {
	kActionMoveToPoint   = 0,
	kActionPickUpItem    = 1,
	kActionDropItem      = 2,
	kActionAttackObject  = 3,
	kActionCastSpell     = 4,
	kActionOpenDoor      = 5,
	kActionCloseDoor     = 6,
	kActionDialogObject  = 7,
	kActionDisableTrap   = 8,
	kActionRecoverTrap   = 9,
	kActionFlagTrap      = 10,
	kActionExamineTrap   = 11,
	kActionSetTrap       = 12,
	kActionOpenLock      = 13,
	kActionLock          = 14,
	kActionUseObject     = 15,
	kActionAnimalEmpathy = 16,
	kActionRest          = 17,
	kActionTaunt         = 18,
	kActionItemCastSpell = 19,
	kActionCounterSpell  = 31,
	kActionHeal          = 33,
	kActionPickpocket    = 34,
	kActionFollow        = 35,
	kActionWait          = 36,
	kActionSit           = 37,
	kActionFollowLeader  = 38,
	kActionMoveToObject  = 39,
	kActionDoCommand     = 40,
	kActionPlayAnimation  = 41,
	kActionCutsceneAttack = 42,
	kActionGiveItem      = 43,
	kActionTakeItem      = 44,
	kActionPauseConversation  = 45,
	kActionResumeConversation = 46,
	kActionRandomWalk    = 47, ///< Engine-internal: ActionRandomWalk.
	kActionQueueEmpty    = 65534,
	kActionInvalid       = 65535
};

/** INVENTORY_DISTURB_TYPE_* (nwscript.nss): why OnInventoryDisturbed fired. */
enum InventoryDisturbType {
	kInventoryDisturbTypeAdded   = 0,
	kInventoryDisturbTypeRemoved = 1,
	kInventoryDisturbTypeStolen  = 2
};

enum CreatureType {
	kCreatureTypeRacialType             = 0,
	kCreatureTypePlayerChar             = 1,
	kCreatureTypeClass                  = 2,
	kCreatureTypeReputation             = 3,
	kCreatureTypeIsAlive                = 4,
	kCreatureTypeHasSpellEffect         = 5,
	kCreatureTypeDoesNotHaveSpellEffect = 6,
	kCreatureTypePerception             = 7,

	kCreatureTypeInvalid                = 255
};

enum ReputationType {
	kReputationTypeFriend  = 0,
	kReputationTypeEnemy   = 1,
	kReputationTypeNeutral = 2
};

enum Perception {
	kPerceptionSeenAndHeard       = 0,
	kPerceptionNotSeenAndNotHeard = 1,
	kPerceptionHeardAndNotSeen    = 2,
	kPerceptionSeenAndNotHeard    = 3,
	kPerceptionNotHeard           = 4,
	kPerceptionHeard              = 5,
	kPerceptionNotSeen            = 6,
	kPerceptionSeen               = 7
};

enum WeaponWield {
	kWeaponWieldBaton  = 1,
	kWeaponWieldSword  = 2,
	kWeaponWieldStaff  = 3,
	kWeaponWieldPistol = 4,
	kWeaponWieldRifle  = 5,
	kWeaponWieldHeavy  = 6
};

inline bool canDualWield(WeaponWield rightWield, WeaponWield leftWield) {
	const bool rightMelee = (rightWield == kWeaponWieldBaton) || (rightWield == kWeaponWieldSword);
	const bool leftMelee  = (leftWield == kWeaponWieldBaton) || (leftWield == kWeaponWieldSword);
	if (rightMelee && leftMelee)
		return true;
	if ((rightWield == kWeaponWieldPistol) && (leftWield == kWeaponWieldPistol))
		return true;
	return false;
}

enum BaseItem {
	kBaseItemLightsaber       = 9,
	kBaseItemDoubleLightsaber = 10,
	kBaseItemShortLightsaber  = 11
};

/** KotOR feat IDs: feat.2da rows, the values of K1's nwscript FEAT_* constants
 *  (scripts and creature blueprints use these numbers). */
enum FeatID {
	kFeatImprovedJediDefense         =   1, ///< FEAT_ADVANCED_JEDI_DEFENSE
	kFeatTwoWeaponFighting           =   3,
	kFeatCaution                     =   7,
	kFeatCriticalStrike              =   8,
	kFeatImprovedTwoWeapon           =   9, ///< FEAT_TWO_WEAPON_ADVANCED
	kFeatEmpathy                     =  10,
	kFeatFlurry                      =  11,
	kFeatGearHead                    =  12,
	kFeatConditioning                =  13,
	kFeatImprovedPowerAttack         =  17,
	kFeatImprovedPowerBlast          =  18,
	kFeatImprovedCriticalStrike      =  19,
	kFeatImprovedSniperShot          =  20,
	kFeatImprovedConditioning        =  21,
	kFeatMasterConditioning          =  22,
	kFeatMasterJediDefense           =  24,
	kFeatMasterRapidShot             =  26,
	kFeatPowerAttack                 =  28,
	kFeatPowerBlast                  =  29,
	kFeatRapidShot                   =  30,
	kFeatSniperShot                  =  31,
	kFeatWeaponFocusBlaster          =  32,
	kFeatWeaponFocusBlasterRifle     =  33,
	kFeatWeaponFocusHeavyWeapons     =  35,
	kFeatWeaponFocusLightsaber       =  36,
	kFeatWeaponFocusMelee            =  37,
	kFeatWeaponSpecializationBlaster      = 46,
	kFeatWeaponSpecializationBlasterRifle = 47,
	kFeatWeaponSpecializationHeavyWeapons = 49,
	kFeatWeaponSpecializationLightsaber   = 50,
	kFeatWeaponSpecializationMelee        = 51,
	kFeatMasterFlurry                =  53,
	kFeatJediDefense                 =  55,
	kFeatSneakAttack1                =  60, ///< Sneak attack ranks are consecutive.
	kFeatSneakAttack2                =  61,
	kFeatSneakAttack3                =  62,
	kFeatSneakAttack4                =  63,
	kFeatSneakAttack5                =  64,
	kFeatSneakAttack6                =  65,
	kFeatSneakAttack7                =  66,
	kFeatSneakAttack8                =  67,
	kFeatSneakAttack9                =  68,
	kFeatSneakAttack10               =  69,
	kFeatMasterSniperShot            =  77,
	kFeatMasterCriticalStrike        =  81,
	kFeatMasterPowerBlast            =  82,
	kFeatMasterPowerAttack           =  83,
	kFeatToughness                   =  84,
	kFeatMasterTwoWeapon             =  85, ///< FEAT_TWO_WEAPON_MASTERY
	kFeatImprovedFlurry              =  91,
	kFeatImprovedRapidShot           =  92,
	kFeatImprovedToughness           = 123,
	kFeatMasterToughness             = 124,
	kFeatForceFocus                  =  88,
	kFeatForceFocusAdvanced          =  89,
	kFeatForceFocusMastery           =  90,
	kFeatForceImmunityFear           =  98,
	kFeatForceImmunityStun           =  99,
	kFeatForceImmunityParalysis      = 100,
	kFeatForceJump                   = 101,
	kFeatForceJumpAdvanced           = 102,
	kFeatForceJumpMastery            = 103,
	kFeatScoundrelsLuck              = 104,
	kFeatImprovedScoundrelsLuck      = 105,
	kFeatMasterScoundrelsLuck        = 106,
	kFeatJediSense                   = 107,
	kFeatKnightSense                 = 108,
	kFeatMasterSense                 = 109,
	kFeatDueling                     = 113,
	kFeatImprovedDueling             = 114,
	kFeatMasterDueling               = 115,
	kFeatImprovedCaution             = 117,
	kFeatMasterCaution               = 118,
	kFeatImprovedGearHead            = 119,
	kFeatMasterGearHead              = 120,
	kFeatImprovedEmpathy             = 121,
	kFeatMasterEmpathy               = 122
};

enum CameraMode {
	kCameraModeCloseup   = 0,
	kCameraModeMedium    = 1,
	kCameraModeWide      = 2,
	kCameraModeIsometric = 3,
	kCameraModeReveal    = 4
};

/** How a scripted move goes (Action::choreographyFlags of kActionMoveToPoint). */
enum MoveSpeed {
	kMoveAuto = 0, ///< Walk short distances, run longer ones.
	kMoveRun  = 1, ///< bRun TRUE.
	kMoveWalk = 2  ///< bRun FALSE.
};

enum CutsceneAttackFlag {
	kCutsceneAttackForceHit      = 1 << 0,
	kCutsceneAttackForceMiss     = 1 << 1,
	kCutsceneAttackNoDamage      = 1 << 2,
	kCutsceneAttackPlayReaction  = 1 << 3,
	kCutsceneAttackKnockback     = 1 << 4,
	kCutsceneAttackDelayImpact   = 1 << 5,
	kCutsceneAttackFinishingBlow = 1 << 6
};

enum EffectType {
	kEffectPoison = 0,
	kEffectStun   = 1,
	kEffectSpeed  = 2,
	kEffectShield = 3,
	kEffectHeal   = 4,
	kEffectVFX    = 5,
	kEffectKnockdown = 6,
	kEffectDamage = 7,
	kEffectConfusion = 8,
	kEffectDazed = 9,
	kEffectModifier = 10, ///< A KotOR effect kept active for its duration (AC, attack, ability, shield...).
	kEffectDisguise = 11  ///< EffectDisguise: temporarily overrides creature appearance.2da row.
};

/** Item property types: KotOR I's itempropdef.2da rows, as KotOR.js'
 *  ModuleItemProperty and nwscript.nss' ITEM_PROPERTY_* have them. */
enum ItemPropertyType {
	kItemPropertyAbilityBonus            =  0,
	kItemPropertyACBonus                 =  1,
	kItemPropertyEnhancementBonus        =  5,
	kItemPropertyBonusFeat               =  9,
	kItemPropertyCastSpell               = 10, ///< "Activate Item".
	kItemPropertyDamageBonus             = 11,
	kItemPropertyDamageResistance        = 16,
	kItemPropertyDamageImmunity          = 17,
	kItemPropertyImmunityMisc            = 24,
	kItemPropertySavingThrowBonus        = 26, ///< IPRP_SAVEELEMENT (0 = Universal / All).
	kItemPropertySavingThrowBonusSpecific = 27, ///< IPRP_SAVINGTHROW (0=All, 1=Fort, 2=Ref, 3=Will).
	kItemPropertyKeen                    = 29,
	kItemPropertyMassiveCriticals        = 31,
	kItemPropertyOnHit                   = 32,
	kItemPropertyRegeneration            = 35,
	kItemPropertySkillBonus              = 36,
	kItemPropertyAttackBonus             = 38,
	kItemPropertyUseLimitAlign           = 43,
	kItemPropertyUseLimitClass           = 44,
	kItemPropertyUseLimitRace            = 45,
	kItemPropertyUseLimitFeat            = 57,
	kItemPropertyDisguise                = 59
};

/** World-space map note marker for minimap rendering. */
struct MapPin {
	float worldX { 0.0f };
	float worldY { 0.0f };
	Common::UString note;
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_TYPES_H
