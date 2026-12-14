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
 *  Store object in KotOR games.
 */

#include <algorithm>
#include <memory>

#include "src/common/error.h"
#include "src/common/util.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"
#include "src/aurora/resman.h"

#include "src/engines/aurora/util.h"

#include "src/engines/kotorbase/store.h"
#include "src/engines/kotorbase/item.h"
#include "src/engines/kotorbase/creature.h"

namespace Engines {

namespace KotORBase {

Store::Store() : Object(kObjectTypeStore) {
}

Store::Store(const Aurora::GFF3Struct &store) : Object(kObjectTypeStore) {
	const Common::UString resRef = store.getString("ResRef");
	if (!resRef.empty())
		loadTemplate(resRef);

	const float x = static_cast<float>(store.getDouble("XPosition"));
	const float y = static_cast<float>(store.getDouble("YPosition"));
	const float z = static_cast<float>(store.getDouble("ZPosition"));
	setPosition(x, y, z);
}

Store::Store(const Common::UString &resRef) : Object(kObjectTypeStore) {
	if (!resRef.empty())
		loadTemplate(resRef);
}

Store::~Store() {
}

void Store::loadTemplate(const Common::UString &resRef) {
	std::unique_ptr<Aurora::GFF3File> utm(loadOptionalGFF3(resRef, Aurora::kFileTypeUTM, MKTAG('U', 'T', 'M', ' ')));
	if (!utm) {
		warning("Store::loadTemplate(): Could not load UTM \"%s\"", resRef.c_str());
		_tag = resRef;
		return;
	}

	loadFromUTM(utm->getTopLevel());
	if (_tag.empty())
		_tag = resRef;
}

void Store::loadFromUTM(const Aurora::GFF3Struct &utm) {
	_tag = utm.getString("Tag", _tag);
	_name = utm.getString("LocName", _name);
	_markUp = utm.getSint("MarkUp", 100);
	_markDown = utm.getSint("MarkDown", 50);

	const int flag = utm.getSint("BuySellFlag", kBuyAndSell);
	_buySellFlag = (flag >= kBuyOnly && flag <= kBuyAndSell) ? flag : kBuyAndSell;

	if (utm.hasField("ItemList")) {
		const Aurora::GFF3List &items = utm.getList("ItemList");
		for (const Aurora::GFF3Struct *entry : items) {
			if (!entry)
				continue;

			const Common::UString itemRes = entry->getString("InventoryRes");
			if (itemRes.empty())
				continue;

			const bool infinite = entry->getBool("Infinite", false);
			const int quantity = MAX<int>(1, static_cast<int>(entry->getUint("Quantity", 1)));
			_inventory.addItem(itemRes, quantity);
			if (infinite)
				_infiniteItems.insert(itemRes.toLower());
		}
	}
}

Inventory &Store::getInventory() {
	return _inventory;
}

const Inventory &Store::getInventory() const {
	return _inventory;
}

int Store::getMarkUp() const {
	return _markUp;
}

void Store::setMarkUp(int markUp) {
	_markUp = markUp;
}

int Store::getMarkDown() const {
	return _markDown;
}

void Store::setMarkDown(int markDown) {
	_markDown = markDown;
}

int Store::getBuySellFlag() const {
	return _buySellFlag;
}

void Store::setBuySellFlag(int flag) {
	if (flag >= kBuyOnly && flag <= kBuyAndSell)
		_buySellFlag = flag;
}

bool Store::isItemInfinite(const Common::UString &tag) const {
	return _infiniteItems.find(tag.toLower()) != _infiniteItems.end();
}

void Store::setItemInfinite(const Common::UString &tag, bool infinite) {
	const Common::UString key = tag.toLower();
	if (infinite)
		_infiniteItems.insert(key);
	else
		_infiniteItems.erase(key);
}

void Store::setBonusMarks(int bonusMarkUp, int bonusMarkDown) {
	_bonusMarkUp   = std::max(-100, std::min(100, bonusMarkUp));
	_bonusMarkDown = std::max(-100, std::min(100, bonusMarkDown));
}

int Store::getBuyPrice(const Item &item, const Creature &UNUSED(pc)) const {
	// Original KotOR / KotOR.js MenuStore: floor((MarkUp + bonusMarkUp) * cost / 100).
	const int markUp = std::max(0, _markUp + _bonusMarkUp);
	const int price = (item.getCost() * markUp) / 100;
	return std::max(price, 0);
}

int Store::getSellPrice(const Item &item, const Creature &UNUSED(pc)) const {
	// Original KotOR / KotOR.js MenuStore: floor((MarkDown + bonusMarkDown) * cost / 100).
	const int markDown = std::max(0, _markDown + _bonusMarkDown);
	const int price = (item.getCost() * markDown) / 100;
	return std::max(price, 0);
}

void Store::saveState(Aurora::GFF3WriterStruct &gff) const {
	Object::saveState(gff);
	gff.addSint32("MarkUp", _markUp);
	gff.addSint32("MarkDown", _markDown);
	gff.addSint32("BuySellFlag", _buySellFlag);

	Aurora::GFF3WriterListPtr itemList = gff.addList("ItemList");
	_inventory.save(*itemList);

	Aurora::GFF3WriterListPtr infList = gff.addList("InfiniteList");
	for (const Common::UString &tag : _infiniteItems)
		infList->addStruct()->addExoString("Tag", tag);
}

void Store::loadState(const Aurora::GFF3Struct &gff) {
	Object::loadState(gff);
	_markUp = gff.getSint("MarkUp", _markUp);
	_markDown = gff.getSint("MarkDown", _markDown);

	const int flag = gff.getSint("BuySellFlag", _buySellFlag);
	if (flag >= kBuyOnly && flag <= kBuyAndSell)
		_buySellFlag = flag;

	if (gff.hasField("ItemList")) {
		_inventory.removeAllItems();
		_inventory.read(gff.getList("ItemList"));
	}

	if (gff.hasField("InfiniteList")) {
		_infiniteItems.clear();
		for (const Aurora::GFF3Struct *entry : gff.getList("InfiniteList")) {
			if (entry) {
				const Common::UString tag = entry->getString("Tag").toLower();
				if (!tag.empty())
					_infiniteItems.insert(tag);
			}
		}
	}
}

} // End of namespace KotORBase

} // End of namespace Engines
