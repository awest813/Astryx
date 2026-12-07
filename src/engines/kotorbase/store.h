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

#ifndef ENGINES_KOTORBASE_STORE_H
#define ENGINES_KOTORBASE_STORE_H

#include <set>

#include "src/common/ustring.h"

#include "src/engines/kotorbase/object.h"
#include "src/engines/kotorbase/inventory.h"

namespace Aurora {
class GFF3Struct;
class GFF3WriterStruct;
}

namespace Engines {

namespace KotORBase {

class Item;
class Creature;

class Store : public Object {
public:
	enum BuySellFlag {
		kBuyOnly    = 1,
		kSellOnly   = 2,
		kBuyAndSell = 3
	};

	Store();
	explicit Store(const Aurora::GFF3Struct &store);
	explicit Store(const Common::UString &resRef);
	~Store();

	Inventory &getInventory();
	const Inventory &getInventory() const;

	int getMarkUp() const;
	void setMarkUp(int markUp);

	int getMarkDown() const;
	void setMarkDown(int markDown);

	int getBuySellFlag() const;
	void setBuySellFlag(int flag);

	bool isItemInfinite(const Common::UString &tag) const;
	void setItemInfinite(const Common::UString &tag, bool infinite);

	/** Extra percentages for one visit (OpenStore's nBonusMarkUp / nBonusMarkDown). */
	void setBonusMarks(int bonusMarkUp, int bonusMarkDown);

	/** Calculate the price at which the store sells an item to the PC. */
	int getBuyPrice(const Item &item, const Creature &pc) const;
	/** Calculate the price at which the store buys an item from the PC. */
	int getSellPrice(const Item &item, const Creature &pc) const;

	void saveState(Aurora::GFF3WriterStruct &gff) const override;
	void loadState(const Aurora::GFF3Struct &gff) override;

private:
	void loadTemplate(const Common::UString &resRef);
	void loadFromUTM(const Aurora::GFF3Struct &utm);

	Inventory _inventory;
	std::set<Common::UString, Common::UString::iless> _infiniteItems;

	int _markUp { 100 };     ///< Purchase price multiplier (default 100%).
	int _markDown { 50 };    ///< Sale price multiplier (default 50%).
	int _buySellFlag { kBuyAndSell };
	int _bonusMarkUp { 0 };
	int _bonusMarkDown { 0 };
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_STORE_H
