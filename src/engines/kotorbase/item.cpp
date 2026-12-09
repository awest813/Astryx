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
 *  Inventory item in KotOR games.
 */

#include <map>

#include "src/common/string.h"
#include "src/common/strutil.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/2dareg.h"

#include "src/engines/aurora/model.h"
#include "src/graphics/aurora/model.h"

#include "src/engines/kotorbase/item.h"

namespace Engines {

namespace KotORBase {

Item::~Item() = default;

Item::Item(const Common::UString &item) : Object(kObjectTypeItem), _stackSize(1) {
	std::unique_ptr<Aurora::GFF3File> uti = std::make_unique<Aurora::GFF3File>(item, Aurora::kFileTypeUTI);

	load(uti->getTopLevel());

	// Inventories are keyed by the template an item was made from
	_templateResRef = item;
}

int Item::getCost() const {
	return _cost;
}

bool Item::hasItemProperty(int propertyType) const {
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type == propertyType)
			return true;
	}
	return false;
}

/** A Damage Bonus property's CostValue is a row of iprp_damagecost: dice
 *  ("numdice" d "die"; their average here) or a flat bonus (the row label). */
static int damageCostAmount(int costValue) {
	try {
		const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("iprp_damagecost");
		const Aurora::TwoDARow &row = twoda.getRow(static_cast<size_t>(costValue));
		if (!row.empty("numdice") && !row.empty("die"))
			return (row.getInt("numdice") * (row.getInt("die") + 1)) / 2;
		if (!row.empty("label"))
			return row.getInt("label");
	} catch (...) {
	}

	return costValue;
}

int Item::getPropertyBonusSum(int propertyType) const {
	int sum = 0;
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type != propertyType)
			continue;

		if ((propertyType == kItemPropertyDamageBonus) && (prop.costValue > 0))
			sum += damageCostAmount(prop.costValue);
		else
			sum += prop.amount();
	}
	return sum;
}

int Item::getBaseACBonus() const {
	return _acBonus;
}

int Item::getMaxDexBonus() const {
	return _maxDexBonus;
}

int Item::getCritThreat() const {
	return _critThreat;
}

int Item::getCritMultiplier() const {
	return _critMultiplier;
}

bool Item::isKeen() const {
	return hasItemProperty(kItemPropertyKeen);
}

int Item::getMassiveCriticals() const {
	int sum = 0;
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type == kItemPropertyMassiveCriticals)
			sum += (prop.costValue > 0) ? damageCostAmount(prop.costValue) : prop.amount();
	}
	return sum;
}

int Item::getSkillBonus(Skill skill) const {
	int bonus = 0;
	for (const ItemPropertyData &prop : _properties) {
		if ((prop.type == kItemPropertySkillBonus) && (prop.subtype == static_cast<int>(skill)))
			bonus += prop.amount();
	}
	return bonus;
}

int Item::getSavingThrowBonus(SavingThrow type) const {
	int bonus = 0;
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type == kItemPropertySavingThrowBonus) {
			// iprp_saveelement row 0 = Universal (all saves)
			if (prop.subtype == 0)
				bonus += prop.amount();
		} else if (prop.type == kItemPropertySavingThrowBonusSpecific) {
			// iprp_savingthrow: 0=All, 1=Fortitude, 2=Reflex, 3=Will
			if (prop.subtype == 0 ||
			    (prop.subtype == 1 && type == kSavingThrowFortitude) ||
			    (prop.subtype == 2 && type == kSavingThrowReflex) ||
			    (prop.subtype == 3 && type == kSavingThrowWill)) {
				bonus += prop.amount();
			}
		}
	}
	return bonus;
}

bool Item::hasBonusFeat(uint32_t feat) const {
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type == kItemPropertyBonusFeat && static_cast<uint32_t>(prop.subtype) == feat)
			return true;
	}
	return false;
}

bool Item::hasImmunity(int immunityType) const {
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type != kItemPropertyImmunityMisc)
			continue;
		// iprp_immunity.2da rows -> ImmunityType enum
		if ((prop.subtype == 2 && immunityType == kImmunityTypeMindSpells) ||
		    (prop.subtype == 3 && immunityType == kImmunityTypePoison) ||
		    (prop.subtype == 4 && immunityType == kImmunityTypeDisease) ||
		    (prop.subtype == 5 && immunityType == kImmunityTypeFear) ||
		    (prop.subtype == 6 && immunityType == kImmunityTypeKnockdown) ||
		    (prop.subtype == 7 && immunityType == kImmunityTypeParalysis) ||
		    (prop.subtype == 8 && immunityType == kImmunityTypeCriticalHits) ||
		    (prop.subtype == 9 && immunityType == kImmunityTypeDeath)) {
			return true;
		}
	}
	return false;
}

int Item::getRegeneration() const {
	return getPropertyBonusSum(kItemPropertyRegeneration);
}

int Item::getDamageResistance(int damageType) const {
	int best = 0;
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type != kItemPropertyDamageResistance)
			continue;
		if (prop.subtype < 0 || prop.subtype > 15)
			continue;
		const int propMask = 1 << prop.subtype;
		if ((propMask & damageType) == 0)
			continue;

		int amount = prop.costValue * 5;
		try {
			const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("iprp_resistcost");
			if (prop.costValue >= 0 && static_cast<size_t>(prop.costValue) < twoda.getRowCount())
				amount = twoda.getRow(static_cast<size_t>(prop.costValue)).getInt("amount");
		} catch (...) {
		}
		if (amount > best)
			best = amount;
	}
	return best;
}

int Item::getDamageImmunityPercent(int damageType) const {
	static const int kFallbackPct[] = { 0, 5, 10, 25, 50, 75, 90, 100 };
	int total = 0;
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type != kItemPropertyDamageImmunity)
			continue;
		if (prop.subtype < 0 || prop.subtype > 15)
			continue;
		const int propMask = 1 << prop.subtype;
		if ((propMask & damageType) == 0)
			continue;

		int pct = (prop.costValue >= 0 && prop.costValue < 8) ? kFallbackPct[prop.costValue] : 0;
		try {
			const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("iprp_immuncost");
			if (prop.costValue >= 0 && static_cast<size_t>(prop.costValue) < twoda.getRowCount())
				pct = twoda.getRow(static_cast<size_t>(prop.costValue)).getInt("value");
		} catch (...) {
		}
		total += pct;
	}
	return total > 100 ? 100 : total;
}

std::vector<Item::OnHitEffect> Item::getOnHitEffects() const {
	static const int kChanceTable[] = { 25, 50, 75, 100 };
	std::vector<OnHitEffect> effects;
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type != kItemPropertyOnHit)
			continue;
		OnHitEffect e;
		e.subtype = prop.subtype;
		// iprp_onhitcost: DC = 10 + costValue * 2 (typical range 14..26).
		e.dc = (prop.costValue > 0) ? (10 + prop.costValue * 2) : 14;
		// iprp_onhitdc / param1Value: 0=25%, 1=50%, 2=75%, 3=100% (default 50%).
		if (prop.param1Value >= 0 && prop.param1Value < 4)
			e.chancePercent = kChanceTable[prop.param1Value];
		else
			e.chancePercent = 50;
		effects.push_back(e);
	}
	return effects;
}

int Item::getEnhancementBonus() const {
	return getPropertyBonusSum(kItemPropertyEnhancementBonus);
}

int Item::getDamageBonus() const {
	return getPropertyBonusSum(kItemPropertyDamageBonus) + _upgradeDamageBonus;
}

int Item::getAttackBonus() const {
	return getPropertyBonusSum(kItemPropertyAttackBonus) + getEnhancementBonus() + _upgradeAttackBonus;
}

void Item::load(const Aurora::GFF3Struct &gff) {
	// Tag, name and description
	_tag = gff.getString("Tag");
	_name = gff.getString("LocalizedName");
	_description = gff.getString("Description");

	// Base item
	_baseItem = gff.getSint("BaseItem");
	const Aurora::TwoDARow &twoDA = TwoDAReg.get2DA("baseitems").getRow(_baseItem);
	_equipableSlotsMask = twoDA.getInt("equipableslots");
	_itemClass = twoDA.getString("itemclass");
	_itemType = twoDA.empty("itemtype") ? -1 : twoDA.getInt("itemtype");
	_weaponWield = static_cast<WeaponWield>(twoDA.getInt("weaponwield"));
	_rangedWeapon = twoDA.getInt("rangedweapon");
	_maxAttackRange = twoDA.getFloat("maxattackrange");
	_numDice = twoDA.getInt("numdice");
	_dieToRoll = twoDA.getInt("dietoroll");
	_acBonus = twoDA.empty("baseac") ? twoDA.getInt("ACBonus") : twoDA.getInt("baseac");
	_maxDexBonus = twoDA.empty("dexbonus") ? -1 : twoDA.getInt("dexbonus");
	_critThreat = twoDA.empty("critthreat") ? 1 : (twoDA.getInt("critthreat") > 1 ? twoDA.getInt("critthreat") : 1);
	_critMultiplier = twoDA.empty("crithitmult") ? 2 : (twoDA.getInt("crithitmult") > 2 ? twoDA.getInt("crithitmult") : 2);

	for (int i = 0; i < 5; i++) {
		const Common::UString column = Common::String::format("reqfeat%d", i);
		_requiredFeats.push_back(twoDA.empty(column) ? -1 : twoDA.getInt(column));
	}
	_droidOrHuman = twoDA.empty("droidorhuman") ? 0 : twoDA.getInt("droidorhuman");
	_denySubrace  = twoDA.empty("denysubrace")  ? 0 : twoDA.getInt("denysubrace");

	// Model, body and texture variations
	_modelVariation = gff.getSint("ModelVariation");
	_bodyVariation = gff.getSint("BodyVariation");
	_textureVariation = gff.getSint("TextureVar");
	_stackSize = gff.getSint("StackSize", 1);
	_droppable = gff.getBool("Dropable", false);
	_plotFlag = gff.getBool("Plot", false);
	_cost = gff.getSint("Cost");

	const Aurora::GFF3List &properties = gff.getList("PropertiesList");
	for (Aurora::GFF3List::const_iterator it = properties.begin(); it != properties.end(); ++it) {
		if (!*it)
			continue;

		ItemPropertyData prop;
		prop.type = (*it)->getUint("PropertyName");
		prop.subtype = (*it)->getUint("Subtype");
		prop.param1 = (*it)->getUint("Param1");
		prop.param1Value = (*it)->getUint("Param1Value");
		prop.costValue = (*it)->getUint("CostValue", 0);
		prop.useable = (*it)->getUint("Useable", 1) != 0;
		_properties.push_back(prop);
	}
}

const Common::UString &Item::getName() const {
	return _name;
}

WeaponWield Item::getWeaponWield() const {
	return _weaponWield;
}

float Item::getMaxAttackRange() const {
	return _maxAttackRange;
}

int Item::getNumDice() const {
	return _numDice;
}

int Item::getDieToRoll() const {
	return _dieToRoll;
}

bool Item::isSlotEquipable(InventorySlot slot) const {
	if (slot > 31)
		return false;

	return (_equipableSlotsMask & (1U << slot)) != 0;
}

bool Item::isRangedWeapon() const {
	return _rangedWeapon;
}

int Item::getACBonus() const {
	return _acBonus + getPropertyBonusSum(kItemPropertyACBonus) + _upgradeACBonus;
}

int Item::getBaseItem() const {
	return _baseItem;
}

ItemRequirements Item::getRequirements() const {
	ItemRequirements requirements;
	requirements.equipableSlots = _equipableSlotsMask;
	requirements.requiredFeats  = _requiredFeats;
	requirements.droidOrHuman   = _droidOrHuman;
	requirements.denySubrace    = _denySubrace;

	for (const ItemPropertyData &prop : _properties) {
		ItemUseProperty use;
		use.type    = prop.type;
		use.subtype = prop.subtype;
		use.useable = prop.useable;
		requirements.properties.push_back(use);
	}

	return requirements;
}

// baseitems.2da: the credits row and its itemtype (as KotOR.js identifies them).
static const int kBaseItemCredits = 57;
static const int kItemTypeCredits = 23;

bool Item::isCredits() const {
	return (_itemType == kItemTypeCredits) || (_baseItem == kBaseItemCredits);
}

const Common::UString &Item::getItemClass() const {
	return _itemClass;
}

int Item::getItemPropertyValue(int propertyType, int fallback) const {
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type == propertyType)
			return prop.param1Value;
	}
	return fallback;
}

int Item::getItemPropertySubtype(int propertyType, int fallback) const {
	for (const ItemPropertyData &prop : _properties) {
		if (prop.type == propertyType)
			return prop.subtype;
	}
	return fallback;
}

int Item::getAbilityBonus(Ability ability) const {
	int bonus = 0;
	for (const ItemPropertyData &prop : _properties) {
		if ((prop.type == kItemPropertyAbilityBonus) && (prop.subtype == ability))
			bonus += prop.amount();
	}
	return bonus;
}

int resolveCastSpellSubtype(int subtype, const Aurora::TwoDAFile *subtypeTable) {
	if (!subtypeTable || (subtype < 0) || (static_cast<size_t>(subtype) >= subtypeTable->getRowCount()))
		return subtype;

	const Aurora::TwoDARow &row = subtypeTable->getRow(subtype);
	if (row.empty("spellindex"))
		return subtype;

	return row.getInt("spellindex");
}

/** The subtype 2DA of the CastSpell property, when it isn't spells.2da itself. */
static const Aurora::TwoDAFile *getCastSpellSubtypeTable() {
	try {
		const Aurora::TwoDARow &def = TwoDAReg.get2DA("itempropdef").getRow(kItemPropertyCastSpell);
		const Common::UString &table = def.getString("subtyperesref");
		if (table.empty() || table.equalsIgnoreCase("spells"))
			return nullptr;

		return &TwoDAReg.get2DA(table);
	} catch (...) {
		return nullptr;
	}
}

std::vector<int> Item::getCastSpells() const {
	std::vector<int> spells;

	const Aurora::TwoDAFile *subtypeTable = nullptr;
	bool haveTable = false;

	for (const ItemPropertyData &prop : _properties) {
		if (prop.type != kItemPropertyCastSpell)
			continue;

		if (!haveTable) {
			subtypeTable = getCastSpellSubtypeTable();
			haveTable = true;
		}

		const int spell = resolveCastSpellSubtype(prop.subtype, subtypeTable);
		if (spell >= 0)
			spells.push_back(spell);
	}

	return spells;
}

const std::vector<int> &Item::getConsumableSpells(const Common::UString &resRef) {
	static std::map<Common::UString, std::vector<int>> cache;

	std::map<Common::UString, std::vector<int>>::iterator it = cache.find(resRef);
	if (it != cache.end())
		return it->second;

	std::vector<int> spells;
	try {
		const Item item(resRef);
		if (item._equipableSlotsMask == 0)
			spells = item.getCastSpells();
	} catch (...) {
	}

	return cache.emplace(resRef, spells).first->second;
}

bool Item::isDroppable() const {
	return _droppable;
}

bool Item::isTemplateDroppable(const Common::UString &resRef) {
	static std::map<Common::UString, bool> cache;

	std::map<Common::UString, bool>::const_iterator it = cache.find(resRef);
	if (it != cache.end())
		return it->second;

	bool droppable = false;
	try {
		droppable = Item(resRef).isDroppable();
	} catch (...) {
	}

	return cache.emplace(resRef, droppable).first->second;
}

int Item::getStackSize() const {
	return _stackSize;
}

void Item::setStackSize(int size) {
	_stackSize = (size >= 0) ? size : 0;
}

int Item::getBodyVariation() const {
	return _bodyVariation;
}

int Item::getTextureVariation() const {
	return _textureVariation;
}

int Item::getDisguiseAppearance() const {
	// itempropdef.2da row 59 = Disguise (subtyperesref = appearance.2da).
	static const int kItemPropertyDisguise = 59;
	for (const auto &prop : _properties) {
		if (prop.type == kItemPropertyDisguise && prop.subtype >= 0)
			return prop.subtype;
	}
	return -1;
}

const Common::UString Item::getIcon() const {
	int variation = (_modelVariation == 0) ? _textureVariation : _modelVariation;
	if (variation == 0)
		variation = 1;
	return Common::String::format("i%s_%03d", _itemClass.c_str(), variation);
}

const Common::UString Item::getModelName() const {
	return Common::String::format("%s_%03d", _itemClass.c_str(), _modelVariation);
}

bool Item::isVisible() const {
	return _model && _model->isVisible();
}

void Item::show() {
	if (_model)
		_model->show();
}

void Item::hide() {
	if (_model)
		_model->hide();
}

void Item::setPosition(float x, float y, float z) {
	Object::setPosition(x, y, z);

	if (_model)
		_model->setPosition(x, y, z);
}

void Item::setUpgradeBonuses(int attack, int damage, int ac) {
	_upgradeAttackBonus = attack;
	_upgradeDamageBonus = damage;
	_upgradeACBonus = ac;
}

void Item::prepareWorldDrop(const Common::UString &templateResRef) {
	_templateResRef = templateResRef;
	_tag = templateResRef + "_" + Common::composeString(getID());
	_usable = true;

	const Common::UString &modelName = getModelName();
	if (modelName.empty())
		return;

	_model.reset(loadModelObject(modelName));
	if (!_model)
		return;

	_model->setTag(_tag);
	_model->setClickable(isClickable());
	_ids.push_back(_model->getID());
}

} // End of namespace KotORBase

} // End of namespace Engines
