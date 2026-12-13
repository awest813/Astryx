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

#include "src/aurora/talkman.h"

#include "src/sound/sound.h"

#include "src/engines/aurora/util.h"

#include "src/engines/odyssey/panel.h"
#include "src/engines/odyssey/scrollbar.h"
#include "src/engines/odyssey/listbox.h"
#include "src/engines/odyssey/label.h"

#include "src/engines/kotorbase/item.h"

#include "src/engines/kotorbase/gui/inventoryitem.h"

#include "src/engines/kotor/gui/ingame/container.h"

namespace Engines {

namespace KotOR {

ContainerMenu::ContainerMenu(Console *console) : KotORBase::GUI(console) {

	load("container");

	Odyssey::WidgetPanel *guiPanel = getPanel("TGuiPanel");
	guiPanel->setPosition(-guiPanel->getWidth()/2, -guiPanel->getHeight()/2, 0);

	Odyssey::WidgetListBox *lbItems = getListBox("LB_ITEMS");
	lbItems->setItemWidgetFactoryFunction([](Engines::GUI &gui, const Common::UString &tag) { return new KotORBase::WidgetInventoryItem(gui, tag); });
	lbItems->setPadding(18);
	lbItems->createItemWidgets(3);
}

// TLK strings of the container menu (as in KotOR.js).
static const uint32_t kStrItemsAvailable     = 392;
static const uint32_t kStrContainerInventory = 393;
static const uint32_t kStrNoItems            = 394;
static const uint32_t kStrSwitchTo           = 47884;
static const uint32_t kStrGetItems           = 38542;
static const uint32_t kStrGiveItems          = 38543;

/** The credits one item of this template is worth, 0 if it isn't credits. */
static int getCreditsPerItem(const Common::UString &tag) {
	try {
		KotORBase::Item item(tag);
		if (item.isCredits())
			return MAX(item.getStackSize(), 1);
	} catch (...) {
	}

	return 0;
}

void ContainerMenu::bindInventories(KotORBase::Inventory &container, KotORBase::Inventory &party) {
	_container = &container;
	_party = &party;

	setGiveMode(false);
}

void ContainerMenu::setGiveMode(bool give) {
	_giveMode = give;

	setWidgetText("LBL_MESSAGE", TalkMan.getString(give ? kStrItemsAvailable : kStrContainerInventory));
	setWidgetText("BTN_GIVEITEMS", TalkMan.getString(kStrSwitchTo) + " " +
	                               TalkMan.getString(give ? kStrGetItems : kStrGiveItems));
	setWidgetText("BTN_OK", TalkMan.getString(give ? kStrGiveItems : kStrGetItems));

	refreshList();
}

void ContainerMenu::refreshList() {
	KotORBase::Inventory *inv = _giveMode ? _party : _container;
	if (inv)
		fillFromInventory(*inv);
}

// The credits item a container's gold (a corpse's) is shown as.
static const char * const kCreditsTemplate = "g_i_credits001";

void ContainerMenu::fillFromInventory(const KotORBase::Inventory &inv) {
	_itemTags.clear();

	// The party's gold isn't given away; a corpse's is listed as credits.
	const uint32_t gold = (&inv == _container) ? inv.getGold() : 0;

	if (inv.getItems().empty() && (gold == 0))
		setWidgetText("LBL_MESSAGE", TalkMan.getString(kStrNoItems));

	Odyssey::WidgetListBox *lbItems = getListBox("LB_ITEMS");
	lbItems->removeAllItems();

	if (gold > 0) {
		Common::UString name = "Credits", icon;
		try {
			KotORBase::Item credits(kCreditsTemplate);
			name = credits.getName();
			icon = credits.getIcon();
		} catch (...) {
		}

		_itemTags.push_back(""); // The gold, not an item
		lbItems->addItem(Common::String::format("%s|%s|%u", name.c_str(), icon.c_str(), gold));
	}

	const std::map<Common::UString, KotORBase::Inventory::ItemGroup> &invItems = inv.getItems();
	for (std::map<Common::UString, KotORBase::Inventory::ItemGroup>::const_iterator i = invItems.begin();
			i != invItems.end(); ++i) {
		try {
			KotORBase::Item item(i->second.tag);
			_itemTags.push_back(i->first);
			lbItems->addItem(Common::String::format("%s|%s|%u",
			                                         item.getName().c_str(),
			                                         item.getIcon().c_str(),
			                                         i->second.count));
		} catch (Common::Exception &e) {
			e.add("Failed to load item %s", i->second.tag.c_str());
			Common::printException(e, "WARNING: ");
		}
	}

	lbItems->refreshItemWidgets();

	if (!_itemTags.empty() && lbItems->getSelectedIndex() < 0)
		lbItems->selectItem(0);
}

void ContainerMenu::takeSelectedItem() {
	if (!_container || !_party)
		return;

	Odyssey::WidgetListBox *lbItems = getListBox("LB_ITEMS");
	if (!lbItems)
		return;

	const int index = lbItems->getSelectedIndex();
	if (index < 0 || index >= (int)_itemTags.size())
		return;

	const Common::UString &tag = _itemTags[index];
	if (tag.empty()) {
		takeGold();
		::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
		fillFromInventory(*_container);
		if (_container->getItems().empty() && _container->getGold() == 0) {
			_returnCode = 1;
			return;
		}
		if (!lbItems->isEmpty())
			lbItems->selectItem(MIN(index, (int)_itemTags.size() - 1));
		return;
	}

	const auto &items = _container->getItems();
	const auto it = items.find(tag);
	if (it == items.end())
		return;

	const Common::UString item = tag;
	const int moved = KotORBase::takeInventoryItems(*_container, *_party, item, MAX(it->second.count, 1),
	                                                getCreditsPerItem(item));
	if (moved > 0) {
		::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
		_disturbances.push_back({ item, moved, KotORBase::kInventoryDisturbTypeRemoved });
	}

	fillFromInventory(*_container);

	if (_container->getItems().empty() && _container->getGold() == 0) {
		_returnCode = 1;
		return;
	}

	if (!lbItems->isEmpty())
		lbItems->selectItem(index < (int)_itemTags.size() ? index : (int)_itemTags.size() - 1);
}

void ContainerMenu::takeGold() {
	if (!_container || !_party || (_container->getGold() == 0))
		return;

	_party->addGold(_container->getGold());
	_container->setGold(0);
}

void ContainerMenu::takeAllItems() {
	if (!_container || !_party)
		return;

	const bool hadAnything = (_container->getGold() > 0) || !_container->getItems().empty();
	takeGold();

	const std::map<Common::UString, KotORBase::Inventory::ItemGroup> items = _container->getItems();
	for (const auto &entry : items) {
		const int moved = KotORBase::takeInventoryItems(*_container, *_party, entry.first,
		                                                MAX(entry.second.count, 1),
		                                                getCreditsPerItem(entry.first));
		if (moved > 0)
			_disturbances.push_back({ entry.first, moved, KotORBase::kInventoryDisturbTypeRemoved });
	}

	if (hadAnything)
		::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);

	_container->removeAllItems();
	fillFromInventory(*_container);
}

void ContainerMenu::giveSelectedItem() {
	if (!_container || !_party)
		return;

	Odyssey::WidgetListBox *lbItems = getListBox("LB_ITEMS");
	if (!lbItems)
		return;

	const int index = lbItems->getSelectedIndex();
	if (index < 0 || index >= (int)_itemTags.size())
		return;

	// One at a time, like the original.
	const Common::UString item = _itemTags[index];
	if (KotORBase::moveInventoryItems(*_party, *_container, item, 1) > 0) {
		::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
		_disturbances.push_back({ item, 1, KotORBase::kInventoryDisturbTypeAdded });
	}

	fillFromInventory(*_party);

	if (!lbItems->isEmpty())
		lbItems->selectItem(index < (int)_itemTags.size() ? index : (int)_itemTags.size() - 1);
}

void ContainerMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_OK") {
		if (_giveMode) {
			giveSelectedItem();
			return;
		}

		takeAllItems();
		_returnCode = 1;
		return;
	}

	if (tag == "BTN_GIVEITEMS") {
		::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
		setGiveMode(!_giveMode);
		return;
	}

	if (tag == "BTN_CANCEL") {
		_returnCode = kReturnCodeAbort;
		return;
	}

	if (tag == "LB_ITEMS" || tag.beginsWith("LB_ITEMS")) {
		if (_giveMode)
			giveSelectedItem();
		else
			takeSelectedItem();
		return;
	}
}

void ContainerMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type == Events::kEventKeyDown) {
		switch (key) {
			case Events::kKeyEscape:
				_returnCode = kReturnCodeAbort;
				break;
			case Events::kKeyUp:
				if (Odyssey::WidgetListBox *lb = getListBox("LB_ITEMS"))
					lb->selectPreviousItem();
				break;
			case Events::kKeyDown:
				if (Odyssey::WidgetListBox *lb = getListBox("LB_ITEMS"))
					lb->selectNextItem();
				break;
			case Events::kKeySpace:
				if (!_giveMode) {
					takeAllItems();
					_returnCode = 1;
				}
				break;
			case Events::kKeyReturn:
				if (_giveMode)
					giveSelectedItem();
				else
					takeSelectedItem();
				break;
			default:
				break;
		}
	}
}

} // End of namespace KotOR

} // End of namespace Engines
