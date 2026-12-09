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
 *  The ingame store GUI.
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_STORE_H
#define ENGINES_KOTOR_GUI_INGAME_STORE_H

#include <vector>

#include "src/common/ustring.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotORBase {
	class Module;
	class Store;
}

namespace KotOR {

/** The ingame store GUI.
 *
 *  Loads the retail "store" GUI resource.
 */
class StoreGUI : public KotORBase::GUI {
public:
	StoreGUI(KotORBase::Module &module, KotORBase::Store &store, ::Engines::Console *console = 0);
	~StoreGUI();

private:
	KotORBase::Module &_module;
	KotORBase::Store  &_store;

	bool _sellMode { false };

	/** Tags of the items actually listed, in list box order. */
	std::vector<Common::UString> _storeTags;
	std::vector<Common::UString> _playerTags;

	/** Selection the price label was last computed for (-2: never). */
	int _pricedStoreIdx { -2 };
	int _pricedPlayerIdx { -2 };

	static const Common::UString *getTag(const std::vector<Common::UString> &tags, int index);

	Odyssey::WidgetListBox *getShopListBox();
	Odyssey::WidgetListBox *getPlayerListBox();

	void updateModeUI();
	void fillStoreInventory();
	void fillPlayerInventory();
	void updatePrice();
	void buySelectedItem();
	void sellSelectedItem();

	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;
	void callbackRun() override;
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_STORE_H
