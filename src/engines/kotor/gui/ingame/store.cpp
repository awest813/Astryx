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

#include "src/common/string.h"
#include "src/common/strutil.h"

#include "src/aurora/talkman.h"

#include "src/events/events.h"

#include "src/graphics/graphics.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/listbox.h"
#include "src/engines/odyssey/label.h"

#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/store.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/item.h"
#include "src/engines/kotorbase/gui/inventoryitem.h"

#include "src/engines/kotor/gui/ingame/store.h"

namespace Engines {

namespace KotOR {

StoreGUI::StoreGUI(KotORBase::Module &module, KotORBase::Store &store, ::Engines::Console *console) :
		KotORBase::GUI(console),
		_module(module),
		_store(store) {

	try {
		load("store");
	} catch (...) {
		load("storepnl");
	}

	addBackground(KotORBase::kBackgroundTypeMenu);

	if (Odyssey::WidgetListBox *lbStore = getShopListBox()) {
		lbStore->setItemWidgetFactoryFunction([](Engines::GUI &gui, const Common::UString &tag) {
			return new KotORBase::WidgetInventoryItem(gui, tag);
		});
		lbStore->setHideScrollbar(false);
		lbStore->createItemWidgets(8);
	}

	if (Odyssey::WidgetListBox *lbPlayer = getPlayerListBox()) {
		lbPlayer->setItemWidgetFactoryFunction([](Engines::GUI &gui, const Common::UString &tag) {
			return new KotORBase::WidgetInventoryItem(gui, tag);
		});
		lbPlayer->setHideScrollbar(false);
		lbPlayer->createItemWidgets(8);
	}

	if (Odyssey::WidgetListBox *lbDesc = getListBox("LB_DESCRIPTION")) {
		lbDesc->setHideScrollbar(false);
		lbDesc->createItemWidgets(1);
	}

	const int buySellFlag = _store.getBuySellFlag();
	if (buySellFlag == KotORBase::Store::kSellOnly)
		_sellMode = true;
	else
		_sellMode = false;

	fillStoreInventory();
	fillPlayerInventory();
	updateModeUI();
	updatePrice();
}

StoreGUI::~StoreGUI() {
}

Odyssey::WidgetListBox *StoreGUI::getShopListBox() {
	if (Odyssey::WidgetListBox *lb = getListBox("LB_SHOPITEMS"))
		return lb;
	return getListBox("LB_STORE_ITEMS");
}

Odyssey::WidgetListBox *StoreGUI::getPlayerListBox() {
	if (Odyssey::WidgetListBox *lb = getListBox("LB_INVITEMS"))
		return lb;
	return getListBox("LB_PLAYER_ITEMS");
}

const Common::UString *StoreGUI::getTag(const std::vector<Common::UString> &tags, int index) {
	if (index < 0 || index >= static_cast<int>(tags.size()))
		return nullptr;

	return &tags[index];
}

void StoreGUI::updateModeUI() {
	Odyssey::WidgetListBox *lbShop = getListBox("LB_SHOPITEMS");
	Odyssey::WidgetListBox *lbInv = getListBox("LB_INVITEMS");
	if (lbShop && lbInv) {
		if (_sellMode) {
			lbShop->hide();
			lbInv->show();
		} else {
			lbInv->hide();
			lbShop->show();
		}
	}

	const auto tlkOr = [](uint32_t strRef, const char *fallback) -> Common::UString {
		const Common::UString s = TalkMan.getString(strRef);
		return s.empty() ? Common::UString(fallback) : s;
	};

	if (Odyssey::WidgetLabel *lbl = getLabel("LBL_BUYSELL"))
		lbl->setText(_sellMode ? tlkOr(32130, "Sell") : tlkOr(32132, "Buy"));

	if (Odyssey::WidgetLabel *lblCost = getLabel("LBL_COST"))
		lblCost->setText(_sellMode ? tlkOr(41945, "Value:") : tlkOr(41943, "Cost:"));

	if (Odyssey::WidgetButton *btnExamine = getButton("BTN_Examine")) {
		if (_store.getBuySellFlag() == KotORBase::Store::kBuyAndSell) {
			btnExamine->show();
			btnExamine->setText(_sellMode ? tlkOr(41937, "Buy") : tlkOr(41938, "Sell"));
		} else {
			btnExamine->hide();
		}
	}

	if (Odyssey::WidgetButton *btnAccept = getButton("BTN_Accept"))
		btnAccept->setText(_sellMode ? tlkOr(32130, "Sell") : tlkOr(32132, "Buy"));

	_pricedStoreIdx = -2;
	_pricedPlayerIdx = -2;
}

void StoreGUI::updatePrice() {
	Odyssey::WidgetListBox *lbStore = getShopListBox();
	Odyssey::WidgetListBox *lbPlayer = getPlayerListBox();

	KotORBase::Creature *pc = _module.getPC();
	if (!pc)
		return;

	const int selectedStoreIdx = lbStore ? lbStore->getSelectedIndex() : -1;
	const int selectedPlayerIdx = lbPlayer ? lbPlayer->getSelectedIndex() : -1;

	if (selectedStoreIdx == _pricedStoreIdx && selectedPlayerIdx == _pricedPlayerIdx)
		return;

	_pricedStoreIdx = selectedStoreIdx;
	_pricedPlayerIdx = selectedPlayerIdx;

	const Common::UString *activeTag = _sellMode
		? getTag(_playerTags, selectedPlayerIdx)
		: getTag(_storeTags, selectedStoreIdx);

	// Fallback if both lists are visible (legacy layout) and the other has selection.
	bool selling = _sellMode;
	if (!activeTag && !getListBox("LB_SHOPITEMS")) {
		if (const Common::UString *t = getTag(_storeTags, selectedStoreIdx)) {
			activeTag = t;
			selling = false;
		} else if (const Common::UString *t2 = getTag(_playerTags, selectedPlayerIdx)) {
			activeTag = t2;
			selling = true;
		}
	}

	Common::UString costText = "0";
	Common::UString stockText = "0";
	Common::UString descText;

	if (activeTag) {
		try {
			KotORBase::Item item(*activeTag);
			const int price = selling ? _store.getSellPrice(item, *pc) : _store.getBuyPrice(item, *pc);
			costText = Common::composeString(price);

			if (!selling && _store.isItemInfinite(*activeTag)) {
				const Common::UString inf = TalkMan.getString(41951);
				stockText = inf.empty() ? "Infinite" : inf;
			} else {
				const uint32_t count = selling
					? pc->getInventory().countItems(*activeTag)
					: _store.getInventory().countItems(*activeTag);
				stockText = Common::composeString(count);
			}

			descText = item.getDescription();
			if (descText.empty())
				descText = item.getName();

			if (Odyssey::WidgetLabel *lblLegacy = getLabel("LBL_TRANSACTION_PRICE")) {
				lblLegacy->setText(Common::String::format("%s: %d Credits", selling ? "Sell" : "Buy", price));
			}
		} catch (Common::Exception &e) {
			printException(e, "WARNING: ");
		}
	}

	if (Odyssey::WidgetLabel *lblCost = getLabel("LBL_COST_VALUE"))
		lblCost->setText(costText);

	if (Odyssey::WidgetLabel *lblStock = getLabel("LBL_STOCK_VALUE"))
		lblStock->setText(stockText);

	if (Odyssey::WidgetListBox *lbDesc = getListBox("LB_DESCRIPTION")) {
		lbDesc->removeAllItems();
		if (!descText.empty())
			lbDesc->addItem(descText);
		lbDesc->refreshItemWidgets();
	}
}

void StoreGUI::buySelectedItem() {
	if (_store.getBuySellFlag() == KotORBase::Store::kSellOnly)
		return;

	Odyssey::WidgetListBox *lbStore = getShopListBox();
	KotORBase::Creature *pc = _module.getPC();
	const Common::UString *selected = lbStore ? getTag(_storeTags, lbStore->getSelectedIndex()) : nullptr;
	if (!selected || !pc)
		return;

	const Common::UString itemTag = *selected;

	try {
		KotORBase::Item item(itemTag);
		const int price = _store.getBuyPrice(item, *pc);

		if (pc->getInventory().getGold() < static_cast<uint32_t>(price)) {
			_module.playSound("gui_actusebad");
			if (Odyssey::WidgetListBox *lbDesc = getListBox("LB_DESCRIPTION")) {
				const Common::UString cantAfford = TalkMan.getString(41950);
				lbDesc->removeAllItems();
				lbDesc->addItem(cantAfford.empty() ? "You do not have enough credits for that item." : cantAfford);
				lbDesc->refreshItemWidgets();
			}
			return;
		}

		pc->getInventory().addGold(-price);
		_store.getInventory().addGold(price);

		pc->getInventory().addItem(itemTag, 1);
		if (!_store.isItemInfinite(itemTag))
			_store.getInventory().removeItem(itemTag, 1);
		_module.collectPazaakCards();
		_module.playSound("gui_actuse");

		fillStoreInventory();
		fillPlayerInventory();
		updatePrice();
	} catch (Common::Exception &e) {
		printException(e, "WARNING: ");
	}
}

void StoreGUI::sellSelectedItem() {
	if (_store.getBuySellFlag() == KotORBase::Store::kBuyOnly)
		return;

	Odyssey::WidgetListBox *lbPlayer = getPlayerListBox();
	KotORBase::Creature *pc = _module.getPC();
	const Common::UString *selected = lbPlayer ? getTag(_playerTags, lbPlayer->getSelectedIndex()) : nullptr;
	if (!selected || !pc)
		return;

	const Common::UString itemTag = *selected;

	try {
		KotORBase::Item item(itemTag);
		if (item.getPlotFlag() || item.isCredits()) {
			_module.playSound("gui_actusebad");
			return;
		}

		const int price = _store.getSellPrice(item, *pc);

		pc->getInventory().addGold(price);
		_store.getInventory().addItem(itemTag, 1);
		pc->getInventory().removeItem(itemTag, 1);
		_module.playSound("gui_actuse");

		fillStoreInventory();
		fillPlayerInventory();
		updatePrice();
	} catch (Common::Exception &e) {
		printException(e, "WARNING: ");
	}
}

void StoreGUI::callbackActive(::Engines::Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_Cancel" || tag == "BTN_EXIT") {
		_returnCode = 1;
		return;
	}

	if (tag == "BTN_Examine") {
		if (_store.getBuySellFlag() != KotORBase::Store::kBuyAndSell)
			return;
		_sellMode = !_sellMode;
		updateModeUI();
		updatePrice();
		return;
	}

	if (tag == "BTN_Accept") {
		if (_sellMode)
			sellSelectedItem();
		else
			buySelectedItem();
		return;
	}

	if (tag == "BTN_BUY") {
		buySelectedItem();
		return;
	}

	if (tag == "BTN_SELL") {
		sellSelectedItem();
		return;
	}

	if (tag.beginsWith("LB_SHOPITEMS") || tag.beginsWith("LB_INVITEMS") ||
	    tag.beginsWith("LB_STORE_ITEMS") || tag.beginsWith("LB_PLAYER_ITEMS")) {
		_pricedStoreIdx = -2;
		_pricedPlayerIdx = -2;
		updatePrice();
		return;
	}
}

void StoreGUI::fillStoreInventory() {
	Odyssey::WidgetListBox *lbStore = getShopListBox();
	if (!lbStore)
		return;

	const int previousSelection = lbStore->getSelectedIndex();
	lbStore->removeAllItems();
	lbStore->selectItem(-1);
	_storeTags.clear();
	_pricedStoreIdx = -2;
	for (const auto &group : _store.getInventory().getItems()) {
		try {
			KotORBase::Item item(group.second.tag);
			lbStore->addItem(Common::String::format("%s|%s|%u",
				item.getName().c_str(), item.getIcon().c_str(), group.second.count));
			_storeTags.push_back(group.second.tag);
		} catch (...) {
		}
	}

	if (previousSelection >= 0 && previousSelection < static_cast<int>(_storeTags.size()))
		lbStore->selectItemByIndex(previousSelection);
	else if (!_storeTags.empty())
		lbStore->selectItemByIndex(0);

	if (Odyssey::WidgetLabel *lblStoreCredits = getLabel("LBL_STORE_CREDITS"))
		lblStoreCredits->setText(Common::String::format("%u", _store.getInventory().getGold()));

	lbStore->refreshItemWidgets();
}

void StoreGUI::fillPlayerInventory() {
	Odyssey::WidgetListBox *lbPlayer = getPlayerListBox();
	if (!lbPlayer)
		return;

	KotORBase::Creature *pc = _module.getPC();
	if (!pc)
		return;

	const int previousSelection = lbPlayer->getSelectedIndex();
	lbPlayer->removeAllItems();
	lbPlayer->selectItem(-1);
	_playerTags.clear();
	_pricedPlayerIdx = -2;
	for (const auto &group : pc->getInventory().getItems()) {
		try {
			KotORBase::Item item(group.second.tag);
			if (item.getPlotFlag() || item.isCredits())
				continue;
			lbPlayer->addItem(Common::String::format("%s|%s|%u",
				item.getName().c_str(), item.getIcon().c_str(), group.second.count));
			_playerTags.push_back(group.second.tag);
		} catch (...) {
		}
	}

	if (previousSelection >= 0 && previousSelection < static_cast<int>(_playerTags.size()))
		lbPlayer->selectItemByIndex(previousSelection);
	else if (!_playerTags.empty())
		lbPlayer->selectItemByIndex(0);

	const Common::UString goldText = Common::String::format("%u", pc->getInventory().getGold());
	if (Odyssey::WidgetLabel *lblPCCredits = getLabel("LBL_CREDITS_VALUE"))
		lblPCCredits->setText(goldText);
	if (Odyssey::WidgetLabel *lblLegacyCredits = getLabel("LBL_PC_CREDITS"))
		lblLegacyCredits->setText(goldText);

	lbPlayer->refreshItemWidgets();
}

void StoreGUI::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	switch (key) {
	case Events::kKeyEscape:
		_returnCode = 1;
		break;
	case Events::kKeyReturn:
		if (_sellMode)
			sellSelectedItem();
		else
			buySelectedItem();
		break;
	case Events::kKeyUp:
		if (Odyssey::WidgetListBox *lb = _sellMode ? getPlayerListBox() : getShopListBox()) {
			lb->selectPreviousItem();
			_pricedStoreIdx = -2;
			_pricedPlayerIdx = -2;
			updatePrice();
		}
		break;
	case Events::kKeyDown:
		if (Odyssey::WidgetListBox *lb = _sellMode ? getPlayerListBox() : getShopListBox()) {
			lb->selectNextItem();
			_pricedStoreIdx = -2;
			_pricedPlayerIdx = -2;
			updatePrice();
		}
		break;
	default:
		break;
	}
}

void StoreGUI::callbackRun() {
	updatePrice();
}

} // End of namespace KotOR

} // End of namespace Engines
