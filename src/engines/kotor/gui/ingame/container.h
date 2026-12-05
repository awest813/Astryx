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
 *  The ingame container inventory menu.
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_CONTAINER_H
#define ENGINES_KOTOR_GUI_INGAME_CONTAINER_H

#include <vector>

#include "src/engines/aurora/console.h"

#include "src/engines/kotorbase/inventory.h"
#include "src/engines/kotorbase/module.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotOR {

class ContainerMenu : public KotORBase::GUI {
public:
	ContainerMenu(Engines::Console *console = 0);

	void bindInventories(KotORBase::Inventory &container, KotORBase::Inventory &party);
	void fillFromInventory(const KotORBase::Inventory &inv);

	/** Items taken out of / given to the container, in order (OnInventoryDisturbed). */
	const std::vector<KotORBase::InventoryDisturbance> &getDisturbances() const { return _disturbances; }

protected:
	void callbackActive(Widget &widget);
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type);

private:
	void takeSelectedItem();
	void takeAllItems();
	/** Move the container's gold (a corpse's) to the party. */
	void takeGold();
	/** Give one of the selected party items to the container. */
	void giveSelectedItem();
	/** Switch between taking items and giving the party's items (BTN_GIVEITEMS). */
	void setGiveMode(bool give);
	void refreshList();

	KotORBase::Inventory *_container { nullptr };
	KotORBase::Inventory *_party { nullptr };
	std::vector<Common::UString> _itemTags;
	std::vector<KotORBase::InventoryDisturbance> _disturbances;
	bool _giveMode { false };
};

} // End of namespace KotOR

} // End of namespace Engines


#endif // ENGINES_KOTOR_GUI_INGAME_CONTAINER_H
