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

#ifndef ENGINES_KOTORBASE_INVENTORY_H
#define ENGINES_KOTORBASE_INVENTORY_H

#include <functional>
#include <map>

#include "src/common/ustring.h"

#include "src/aurora/types.h"

#include "src/engines/kotorbase/types.h"

namespace Aurora {
class GFF3WriterList;
}

namespace Engines {

namespace KotORBase {

class Inventory {
public:
	Inventory() = default;
	Inventory(const Inventory &other);

	Inventory &operator=(const Inventory &other);

	void save(Aurora::GFF3WriterList &list) const;
	void read(const Aurora::GFF3List &list);

	struct ItemGroup {
		Common::UString tag;
		int count { 0 };

		ItemGroup();
		ItemGroup(const ItemGroup &other);

		ItemGroup &operator=(const ItemGroup &other);
	};

	const std::map<Common::UString, ItemGroup> &getItems() const;

	bool hasItem(const Common::UString &tag) const;
	/** How many items of this tag (or template), ignoring case, are there? */
	int countItems(const Common::UString &tag) const;

	void addItem(const Common::UString &tag, int count = 1);
	void removeItem(const Common::UString &tag, int count = 1);
	void removeAllItems();

	uint32_t getGold() const;
	void setGold(uint32_t amount);
	void addGold(uint32_t amount);
	void removeGold(uint32_t amount);

private:
	typedef std::map<Common::UString, ItemGroup> ItemMap;

	ItemMap _items;
	uint32_t _gold { 0 };
};

/** Items moved into or out of a container, for its OnInventoryDisturbed. */
struct InventoryDisturbance {
	Common::UString item; ///< The template of the moved items.
	int count { 0 };
	InventoryDisturbType type { kInventoryDisturbTypeRemoved };
};

/** Move up to count items of this template from one inventory to another.
 *  Return how many were moved. */
int moveInventoryItems(Inventory &from, Inventory &to, const Common::UString &item, int count);

/** Move up to count items of this template from a container into the party's
 *  inventory. Credits (@p creditsPerItem > 0, the template's stack size) become
 *  gold instead of items, as in the original. Return how many were moved. */
int takeInventoryItems(Inventory &from, Inventory &party, const Common::UString &item, int count,
                       int creditsPerItem = 0);

/** What a dead creature leaves for the taking (its body bag, as KotOR.js has it):
 *  the droppable items it carries and has equipped, and its gold. */
Inventory collectLoot(const Inventory &carried, const std::map<InventorySlot, Common::UString> &equipment,
                      const std::function<bool(const Common::UString &)> &isDroppable);

/** Per item template, how many more (positive) or fewer (negative) items
 *  @p after holds than @p before. Unchanged templates are left out. */
std::map<Common::UString, int> inventoryChanges(const Inventory &before, const Inventory &after);

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_INVENTORY_H
