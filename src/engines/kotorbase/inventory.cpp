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
 *  Collection of inventory items in KotOR games.
 */

#include <cassert>
#include <iterator>

#include "src/common/util.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"

#include "src/engines/kotorbase/inventory.h"

namespace Engines {

namespace KotORBase {

Inventory::ItemGroup::ItemGroup() {
}

Inventory::ItemGroup::ItemGroup(const ItemGroup &other) {
	operator=(other);
}

Inventory::ItemGroup &Inventory::ItemGroup::operator=(const ItemGroup &other) {
	tag = other.tag;
	count = other.count;

	return *this;
}

Inventory &Inventory::operator=(const Inventory &other) {
	_items = other._items;
	_gold = other._gold;
	return *this;
}

Inventory::Inventory(const Inventory &other) {
	operator=(other);
}

void Inventory::save(Aurora::GFF3WriterList &list) const {
	for (const auto &entry : _items) {
		const ItemGroup &group = entry.second;
		if (group.count <= 0)
			continue;

		Aurora::GFF3WriterStructPtr item = list.addStruct();
		item->addResRef("InventoryRes", group.tag);
		item->addUint32("Quantity", static_cast<uint32_t>(group.count));
	}
}

void Inventory::read(const Aurora::GFF3List &list) {
	_items.clear();
	for (Aurora::GFF3List::const_iterator it = list.begin(); it != list.end(); ++it) {
		const Aurora::GFF3Struct &item = **it;
		Common::UString tag = item.getString("InventoryRes");
		uint32_t count = item.getUint("Quantity", 1);
		if (count == 0) count = 1;

		addItem(tag, count);
	}
}

static std::map<Common::UString, Inventory::ItemGroup>::iterator findItemIgnoreCase(
		std::map<Common::UString, Inventory::ItemGroup> &items, const Common::UString &tag) {
	auto exact = items.find(tag);
	if (exact != items.end())
		return exact;
	for (auto it = items.begin(); it != items.end(); ++it)
		if (it->first.equalsIgnoreCase(tag))
			return it;
	return items.end();
}

static std::map<Common::UString, Inventory::ItemGroup>::const_iterator findItemIgnoreCase(
		const std::map<Common::UString, Inventory::ItemGroup> &items, const Common::UString &tag) {
	auto exact = items.find(tag);
	if (exact != items.end())
		return exact;
	for (auto it = items.begin(); it != items.end(); ++it)
		if (it->first.equalsIgnoreCase(tag))
			return it;
	return items.end();
}

void Inventory::addItem(const Common::UString &tag, int count) {
	if (tag.empty())
		return;

	assert(count > 0);

	ItemMap::iterator i = findItemIgnoreCase(_items, tag);
	if (i == _items.end()) {
		ItemGroup item;
		item.tag = tag;
		item.count = count;
		_items.insert(std::pair<Common::UString, ItemGroup>(tag, item));
	} else {
		i->second.count += count;
	}
}

void Inventory::removeItem(const Common::UString &tag, int count) {
	if (tag.empty())
		return;

	assert(count > 0);

	ItemMap::iterator i = findItemIgnoreCase(_items, tag);
	if (i == _items.end())
		return;

	if (i->second.count > count)
		i->second.count -= count;
	else
		_items.erase(i);
}

void Inventory::removeAllItems() {
	_items.clear();
	_gold = 0;
}

uint32_t Inventory::getGold() const {
	return _gold;
}

void Inventory::setGold(uint32_t amount) {
	_gold = amount;
}

void Inventory::addGold(uint32_t amount) {
	_gold += amount;
}

void Inventory::removeGold(uint32_t amount) {
	if (_gold >= amount)
		_gold -= amount;
	else
		_gold = 0;
}

const std::map<Common::UString, Inventory::ItemGroup> &Inventory::getItems() const {
	return _items;
}

bool Inventory::hasItem(const Common::UString &tag) const {
	if (tag.empty())
		return false;
	return findItemIgnoreCase(_items, tag) != _items.end();
}

int Inventory::countItems(const Common::UString &tag) const {
	int count = 0;
	for (const auto &item : _items)
		if (item.first.equalsIgnoreCase(tag))
			count += MAX(item.second.count, 0);

	return count;
}

int moveInventoryItems(Inventory &from, Inventory &to, const Common::UString &item, int count) {
	const auto it = from.getItems().find(item);
	if ((it == from.getItems().end()) || (count <= 0))
		return 0;

	// item may be the key of the entry the removal erases.
	const Common::UString tag = item;
	const int moved = MIN(count, MAX(it->second.count, 1));

	from.removeItem(tag, moved);
	to.addItem(tag, moved);

	return moved;
}

int takeInventoryItems(Inventory &from, Inventory &party, const Common::UString &item, int count,
                       int creditsPerItem) {

	if (creditsPerItem <= 0)
		return moveInventoryItems(from, party, item, count);

	const auto it = from.getItems().find(item);
	if ((it == from.getItems().end()) || (count <= 0))
		return 0;

	const Common::UString tag = item;
	const int moved = MIN(count, MAX(it->second.count, 1));

	from.removeItem(tag, moved);
	party.addGold(static_cast<uint32_t>(moved) * static_cast<uint32_t>(creditsPerItem));

	return moved;
}

Inventory collectLoot(const Inventory &carried, const std::map<InventorySlot, Common::UString> &equipment,
                      const std::function<bool(const Common::UString &)> &isDroppable) {

	Inventory loot;

	for (const auto &entry : carried.getItems())
		if ((entry.second.count > 0) && isDroppable(entry.first))
			loot.addItem(entry.first, entry.second.count);

	for (const auto &equipped : equipment)
		if (!equipped.second.empty() && isDroppable(equipped.second))
			loot.addItem(equipped.second, 1);

	loot.setGold(carried.getGold());

	return loot;
}

std::map<Common::UString, int> inventoryChanges(const Inventory &before, const Inventory &after) {
	std::map<Common::UString, int> changes;

	for (const auto &entry : before.getItems())
		changes[entry.first] -= entry.second.count;
	for (const auto &entry : after.getItems())
		changes[entry.first] += entry.second.count;

	for (auto it = changes.begin(); it != changes.end(); )
		it = (it->second == 0) ? changes.erase(it) : std::next(it);

	return changes;
}

} // End of namespace KotORBase

} // End of namespace Engines
