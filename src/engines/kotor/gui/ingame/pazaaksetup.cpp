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
 *  The pazaak side deck setup and wager menus.
 */

#include <algorithm>

#include "src/common/strutil.h"

#include "src/sound/sound.h"

#include "src/engines/aurora/util.h"

#include "src/aurora/talkman.h"

#include "src/engines/odyssey/widget.h"
#include "src/engines/odyssey/panel.h"

#include "src/engines/kotor/gui/dialogs/confirm.h"
#include "src/engines/kotor/gui/ingame/pazaaksetup.h"

namespace Engines {

namespace KotOR {

using KotORBase::PazaakCollection;

static const uint32_t kStrConfirmSideDeck = 32322;
static const uint32_t kStrQuitPazaak      = 42424;
static const uint32_t kStrMaxWager        = 32321;
static const uint32_t kStrYourCredits     = 38600;

static const char * const kTextureCardBack    = "lbl_cardback";
static const char * const kTextureCardPlus    = "lbl_cardmpos";
static const char * const kTextureCardMinus   = "lbl_cardmneg";
static const char * const kTextureCardPMPlus  = "lbl_cardrarem";

/** The available-card widgets are numbered by row and column: card 7 is "11". */
static Common::UString availTag(const char *prefix, int card) {
	return Common::UString(prefix) + Common::composeString(card / 6) + Common::composeString(card % 6);
}

static Common::UString indexed(const char *prefix, int index) {
	return Common::UString(prefix) + Common::composeString(index);
}

static bool askConfirmation(Console *console, uint32_t strRef) {
	ConfirmDialog dialog(console);
	dialog.setText(TalkMan.getString(strRef));
	dialog.show();
	dialog.run();
	dialog.hide();

	return dialog.getAccepted();
}

// -- PazaakSetupMenu --

PazaakSetupMenu::PazaakSetupMenu(PazaakCollection &cards, Console *console) :
		KotORBase::GUI(console), _cards(cards) {

	load("pazaaksetup");
	addBackground(KotORBase::kBackgroundTypePazaak);

	for (int i = 0; i < KotORBase::kPazaakCardCount; i++)
		_known[i] = _cards.getCount(i) > 0;
	for (int i = 0; i < PazaakCollection::kSideDeckSize; i++) {
		const int card = _cards.getSideDeckCard(i);
		if ((card >= 0) && (card < KotORBase::kPazaakCardCount))
			_known[card] = true;
	}

	// KotOR I's layout has no use for the Y button.
	setShown("BTN_YTEXT", false);

	refresh();
}

void PazaakSetupMenu::show() {
	KotORBase::GUI::show();

	// Widgets hidden while the GUI was hidden stay so.
	refresh();
}

void PazaakSetupMenu::setShown(const Common::UString &tag, bool shown) {
	Odyssey::Widget *widget = dynamic_cast<Odyssey::Widget *>(getWidget(tag));
	if (!widget)
		return;

	widget->setInvisible(!shown);

	if (!shown)
		widget->hide();
	else if (isVisible())
		widget->show();
}

void PazaakSetupMenu::refresh() {
	for (int i = 0; i < KotORBase::kPazaakCardCount; i++) {
		const bool shown = _known[i] || (_cards.getCount(i) > 0);

		setShown(availTag("BTN_AVAIL", i), shown);
		setShown(availTag("LBL_AVAIL", i), shown);
		setShown(availTag("LBL_AVAILNUM", i), shown);

		if (getWidget(availTag("LBL_AVAILNUM", i)))
			setWidgetText(availTag("LBL_AVAILNUM", i), Common::composeString(_cards.getCount(i)));
	}

	for (int i = 0; i < PazaakCollection::kSideDeckSize; i++) {
		const Common::UString button = indexed("BTN_CHOSEN", i);
		const Common::UString label  = indexed("LBL_CHOSEN", i);

		const int card = _cards.getSideDeckCard(i);

		Odyssey::Widget *widget = dynamic_cast<Odyssey::Widget *>(getWidget(button));
		if (card == KotORBase::kPazaakCardInvalid) {
			if (widget)
				widget->setFill(kTextureCardBack);
			if (getWidget(label))
				setWidgetText(label, "");
			continue;
		}

		if (widget) {
			if (KotORBase::isPazaakPlusMinusCard(card))
				widget->setFill(kTextureCardPMPlus);
			else
				widget->setFill((KotORBase::pazaakCardValue(card) < 0) ? kTextureCardMinus : kTextureCardPlus);
		}

		if (getWidget(label))
			setWidgetText(label, KotORBase::pazaakCardName(card));
	}

	// The game starts only with ten side cards.
	setShown("BTN_ATEXT", _cards.isSideDeckComplete());
}

bool PazaakSetupMenu::confirm(uint32_t strRef) {
	return askConfirmation(_console, strRef);
}

void PazaakSetupMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_ATEXT") {
		if (_cards.isSideDeckComplete() && confirm(kStrConfirmSideDeck)) {
			::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
			_returnCode = kReturnCodeStart;
		}
		return;
	}

	if (tag.beginsWith("BTN_AVAIL") && (tag.size() == 11)) {
		const int row    = tag.c_str()[9]  - '0';
		const int column = tag.c_str()[10] - '0';
		if ((row >= 0) && (row < 3) && (column >= 0) && (column < 6) && _cards.addToSideDeck(row * 6 + column)) {
			::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
			refresh();
		}
		return;
	}

	if (tag.beginsWith("BTN_CHOSEN")) {
		const int slot = atoi(tag.c_str() + 10);
		if ((slot >= 0) && (slot < PazaakCollection::kSideDeckSize) &&
		    (_cards.getSideDeckCard(slot) != KotORBase::kPazaakCardInvalid)) {
			_cards.removeFromSideDeck(slot);
			::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
			refresh();
		}
		return;
	}
}

void PazaakSetupMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	if ((key == Events::kKeyReturn) && _cards.isSideDeckComplete() && confirm(kStrConfirmSideDeck)) {
		::Engines::playSound("gui_actuse", Sound::kSoundTypeSFX);
		_returnCode = kReturnCodeStart;
		return;
	}

	if ((key == Events::kKeyEscape) && confirm(kStrQuitPazaak))
		_returnCode = kReturnCodeQuit;
}

// -- PazaakWagerMenu --

PazaakWagerMenu::PazaakWagerMenu(uint32_t maxWager, uint32_t gold, Console *console) :
		KotORBase::GUI(console), _maxWager(std::min(maxWager, gold)), _wager(_maxWager) {

	load("pazaakwager");

	// A popup, centred like the other dialogs.
	if (Odyssey::WidgetPanel *panel = getPanel("TGuiPanel"))
		panel->setPosition(-panel->getWidth() / 2.0f, -panel->getHeight() / 2.0f, 0.0f);

	setWidgetText("LBL_MAXIMUM", TalkMan.getString(kStrMaxWager) + " " + Common::composeString(_maxWager) + "\n" +
	                             TalkMan.getString(kStrYourCredits) + " " + Common::composeString(gold));
	step(0);
}

void PazaakWagerMenu::step(int s) {
	const uint32_t next = KotORBase::stepPazaakWager(_wager, s, _maxWager);
	if (s != 0 && next != _wager)
		::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
	_wager = next;
	setWidgetText("LBL_WAGERVAL", Common::composeString(_wager));
}

void PazaakWagerMenu::quit() {
	if (askConfirmation(_console, kStrQuitPazaak))
		_returnCode = kReturnCodeQuit;
}

void PazaakWagerMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_LESS")
		step(-1);
	else if (tag == "BTN_MORE")
		step(1);
	else if (tag == "BTN_WAGER")
		_returnCode = kReturnCodeWager;
	else if (tag == "BTN_QUIT")
		quit();
}

void PazaakWagerMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	switch (key) {
		case Events::kKeyLeft:
		case Events::kKeyDown:
			step(-1);
			break;
		case Events::kKeyRight:
		case Events::kKeyUp:
			step(1);
			break;
		case Events::kKeyReturn:
			_returnCode = kReturnCodeWager;
			break;
		case Events::kKeyEscape:
			quit();
			break;
		default:
			break;
	}
}

} // End of namespace KotOR

} // End of namespace Engines
