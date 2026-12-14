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
 *  Placeable within an area in KotOR games.
 */

#include "external/glm/gtc/type_ptr.hpp"
#include "external/glm/gtc/matrix_transform.hpp"

#include <memory>
#include "src/common/util.h"
#include "src/common/maths.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/2dareg.h"

#include "src/graphics/aurora/model.h"
#include "src/graphics/aurora/cursorman.h"

#include "src/engines/aurora/util.h"

#include "src/engines/kotorbase/placeable.h"

namespace Engines {

namespace KotORBase {

Placeable::Placeable(const Aurora::GFF3Struct &placeable) :
		Situated(kObjectTypePlaceable),
		_state(kStateDefault),
		_hasInventory(false) {

	load(placeable);
}

void Placeable::load(const Aurora::GFF3Struct &placeable) {
	_templateResRef = placeable.getString("TemplateResRef");

	std::unique_ptr<Aurora::GFF3File> utp;
	if (!_templateResRef.empty())
		utp.reset(loadOptionalGFF3(_templateResRef, Aurora::kFileTypeUTP, MKTAG('U', 'T', 'P', ' ')));

	Situated::load(placeable, utp ? &utp->getTopLevel() : 0);

	if (!utp)
		warning("Placeable \"%s\" has no blueprint", _tag.c_str());

	// Snap visuals when a placeable starts already open, activated, or destroyed in the GIT.
	if (_model) {
		if (_state == kStateDestroyed && _model->hasAnimation("dead"))
			_model->playAnimation("dead");
		else if (_state == kStateOpen && _model->hasAnimation("opened"))
			_model->playAnimation("opened");
		else if (_state == kStateActivated && _model->hasAnimation("on"))
			_model->playAnimation("on");
	}
}

void Placeable::hide() {
	leave();

	Situated::hide();
}

void Placeable::loadObject(const Aurora::GFF3Struct &gff) {
	// State

	_state = (State) gff.getUint("AnimationState", (uint) _state);

	// Inventory

	_hasInventory = gff.getBool("HasInventory", _hasInventory);

	if (_hasInventory && gff.hasField("ItemList")) {
		_inventory.removeAllItems();
		Aurora::GFF3List classList = gff.getList("ItemList");
		for (Aurora::GFF3List::const_iterator iter = classList.begin(); iter != classList.end(); ++iter) {
			const Aurora::GFF3Struct &item = **iter;
			_inventory.addItem(item.getString("InventoryRes"));
		}
	}

	// Hit Points

	_maxHitPoints     = gff.getSint("HP", _maxHitPoints);
	_currentHitPoints = gff.getSint("CurrentHP", _currentHitPoints);

	_minOneHitPoint = gff.getBool("Min1HP", _minOneHitPoint);
}

void Placeable::loadAppearance() {
	if (_appearanceID == Aurora::kFieldIDInvalid)
		return;

	const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("placeables");

	_modelName    = twoda.getRow(_appearanceID).getString("ModelName");
	_soundAppType = twoda.getRow(_appearanceID).getInt("SoundAppType");
}

const Common::UString &Placeable::getCursor() const {
	static Common::UString cursor("use");
	return cursor;
}

void Placeable::highlight(bool enabled) {
	if (_model)
		_model->drawBound(enabled);
}

bool Placeable::isOpen() const {
	return (_state == kStateOpen) || (_state == kStateActivated);
}

bool Placeable::isActivated() const {
	return isOpen();
}

bool Placeable::click(Object *triggerer) {
	CursorMan.set();

	// If the placeable is locked, play the locked sound and run OnFailToOpen.
	if (isLocked()) {
		playSound(_soundLocked);
		runScript(kScriptFailToOpen, this, triggerer);
		return false;
	}

	// If the object was destroyed, nothing more can be done with it
	if (_state == kStateDestroyed)
		return true;

	_lastUsedBy = triggerer;

	// Objects with an inventory toggle between open and closed
	if (_hasInventory) {
		if (isOpen())
			return close(triggerer);

		return open(triggerer);
	}

	// Objects without an inventory toggle between activated and deactivated
	if (isActivated())
		return deactivate(triggerer);

	return activate(triggerer);
}

bool Placeable::open(Object *opener) {
	if (!_hasInventory)
		return false;

	if (isOpen())
		return true;

	if (isLocked()) {
		playSound(_soundLocked);
		runScript(kScriptFailToOpen, this, opener);
		return false;
	}

	if (getTrapActive())
		triggerTrap(opener);

	_lastOpenedBy = opener;

	if (_model) {
		if (_model->hasAnimation("open"))
			_model->playAnimation("open");
		else if (_model->hasAnimation("opened"))
			_model->playAnimation("opened");
	}

	playSound(_soundOpened);
	runScript(kScriptOpen, this, opener);

	_state = kStateOpen;

	return true;
}

bool Placeable::close(Object *closer) {
	if (!_hasInventory)
		return false;

	if (!isOpen())
		return true;

	_lastClosedBy = closer;

	if (_model) {
		if (_model->hasAnimation("close"))
			_model->playAnimation("close");
		else if (_model->hasAnimation("closed"))
			_model->playAnimation("closed");
	}

	playSound(_soundClosed);
	runScript(kScriptClosed, this, closer);

	_state = kStateClosed;

	return true;
}

bool Placeable::activate(Object *user) {
	if (_hasInventory)
		return false;

	if (isActivated())
		return true;

	if (isLocked()) {
		playSound(_soundLocked);
		runScript(kScriptFailToOpen, this, user);
		return false;
	}

	if (getTrapActive())
		triggerTrap(user);

	if (_model) {
		if (_model->hasAnimation("activate"))
			_model->playAnimation("activate");
		else if (_model->hasAnimation("on"))
			_model->playAnimation("on");
	}

	playSound(_soundUsed);
	runScript(kScriptUsed, this, user);

	_state = kStateActivated;

	return true;
}

bool Placeable::deactivate(Object *user) {
	if (_hasInventory)
		return false;

	if (!isActivated())
		return true;

	if (isLocked()) {
		playSound(_soundLocked);
		runScript(kScriptFailToOpen, this, user);
		return false;
	}

	if (_model) {
		if (_model->hasAnimation("deactivate"))
			_model->playAnimation("deactivate");
		else if (_model->hasAnimation("off"))
			_model->playAnimation("off");
	}

	playSound(_soundUsed);
	runScript(kScriptUsed, this, user);

	_state = kStateDeactivated;

	return true;
}

bool Placeable::unlock(Object *UNUSED(unlocker)) {
	if (_locked) {
		_locked = false;
		return true;
	}

	return false;
}

void Placeable::breakOpen(Object *breaker) {
	// Situated::takeDamage() marks the object broken as soon as it dies; this
	// runs once, after its OnDeath script.
	Situated::breakOpen(breaker);

	_lastOpenedBy = breaker;

	if (_hasInventory)
		_state = kStateOpen;

	if (_model) {
		if (_model->hasAnimation("die"))
			_model->playAnimation("die");
		else if (_hasInventory)
			_model->playAnimation("open");
	}
}

bool Placeable::hasInventory() {
	return _hasInventory;
}

Inventory &Placeable::getInventory() {
	return _inventory;
}

Item *Placeable::addScriptItem(const Common::UString &tag) {
	if (tag.empty())
		return nullptr;

	for (auto &item : _scriptItems)
		if (item && (item->getTag().equalsIgnoreCase(tag) ||
		             item->getTemplateResRef().equalsIgnoreCase(tag)))
			return item.get();

	try {
		_scriptItems.push_back(std::make_unique<Item>(tag));
		return _scriptItems.back().get();
	} catch (Common::Exception &e) {
		e.add("Failed to create script item \"%s\"", tag.c_str());
		Common::printException(e, "WARNING: ");
		return nullptr;
	}
}

Item *Placeable::findInventoryItemByTag(const Common::UString &tag) const {
	for (const auto &item : _scriptItems) {
		if (item && (item->getTag().equalsIgnoreCase(tag) ||
		             item->getTemplateResRef().equalsIgnoreCase(tag)))
			return item.get();
	}
	return nullptr;
}

bool Placeable::removeScriptItem(Item *item, Common::UString &templateResRef) {
	for (auto it = _scriptItems.begin(); it != _scriptItems.end(); ++it) {
		if (it->get() == item) {
			templateResRef = (*it)->getTemplateResRef();
			_scriptItems.erase(it);
			return true;
		}
	}
	return false;
}

void Placeable::saveState(Aurora::GFF3WriterStruct &gff) const {
	Situated::saveState(gff);
	gff.addUint32("AnimationState", static_cast<uint32_t>(_state));
	gff.addByte("HasInventory", _hasInventory ? 1 : 0);
	if (_hasInventory) {
		Aurora::GFF3WriterListPtr itemList = gff.addList("ItemList");
		_inventory.save(*itemList);
	}
}

void Placeable::loadState(const Aurora::GFF3Struct &gff) {
	Situated::loadState(gff);
	_state = static_cast<State>(gff.getUint("AnimationState", static_cast<uint32_t>(_state)));
	_hasInventory = gff.getBool("HasInventory", _hasInventory);
	if (gff.hasField("ItemList")) {
		_hasInventory = true;
		_inventory.read(gff.getList("ItemList"));
	}

	if (!_model)
		return;

	if (_broken && _model->hasAnimation("dead"))
		_model->playAnimation("dead");
	else if (_state == kStateOpen)
		_model->playAnimation("opened");
	else if (_state == kStateActivated)
		_model->playAnimation("on");
	else if (_state == kStateClosed || _state == kStateDeactivated || _state == kStateDefault)
		_model->playAnimation("closed");
}

} // End of namespace KotORBase

} // End of namespace Engines
