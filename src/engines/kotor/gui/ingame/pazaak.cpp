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
 *  The Pazaak game table of Star Wars: Knights of the Old Republic.
 *
 *  Widget names and card textures as in KotOR.js (MenuPazaakGame.ts).
 */

#include "src/common/strutil.h"

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"

#include "src/engines/odyssey/widget.h"

#include "src/aurora/talkman.h"

#include "src/engines/kotor/gui/dialogs/confirm.h"
#include "src/engines/kotor/gui/ingame/pazaak.h"

namespace Engines {

namespace KotOR {

using KotORBase::PazaakGame;

/** "Quit Pazaak?" */
static const uint32_t kStrQuitPazaak = 42424;

static const char * const kTextureCardBack     = "lbl_cardback";
static const char * const kTextureCardMain     = "lbl_cardstand";
static const char * const kTextureCardPlus     = "lbl_cardmpos";
static const char * const kTextureCardMinus    = "lbl_cardmneg";
static const char * const kTextureCardPMPlus   = "lbl_cardrarem";
static const char * const kTextureCardPMMinus  = "lbl_cardraref";
static const char * const kTextureWinMarkEmpty = "lbl_winmark01";
static const char * const kTextureWinMarkWon   = "lbl_winmark02";

static Common::UString cardTexture(int card, bool negative) {
	if (card == KotORBase::kPazaakCardInvalid)
		return kTextureCardMain;
	if (KotORBase::isPazaakPlusMinusCard(card))
		return negative ? kTextureCardPMMinus : kTextureCardPMPlus;

	return (KotORBase::pazaakCardValue(card) < 0) ? kTextureCardMinus : kTextureCardPlus;
}

static Common::UString cardLabel(int value, bool signedValue) {
	if (signedValue && (value >= 0))
		return "+" + Common::composeString(value);

	return Common::composeString(value);
}

KotORBase::PazaakTutorial::Action showPazaakHelp(KotORBase::PazaakTutorial &tutorial,
		uint32_t strRef, Console *console) {

	KotORBase::PazaakTutorial::Action result = KotORBase::PazaakTutorial::kActionNone;

	while ((strRef != 0) && !EventMan.quitRequested()) {
		ConfirmDialog dialog(console);
		dialog.setText(TalkMan.getString(strRef));
		dialog.setCancelShown(false);
		dialog.show();
		dialog.run();
		dialog.hide();

		const KotORBase::PazaakTutorial::Action action = tutorial.helpClosed(strRef, strRef);
		if (action != KotORBase::PazaakTutorial::kActionNone)
			result = action;
	}

	return result;
}

static Common::UString indexed(const char *prefix, int index) {
	return Common::UString(prefix) + Common::composeString(index);
}

PazaakGUI::PazaakGUI(PazaakGame &game, const Common::UString &playerName,
                     const Common::UString &opponentName, Console *console) :
		KotORBase::GUI(console), _game(game) {

	load("pazaakgame");
	addBackground(KotORBase::kBackgroundTypePazaak);

	if (!playerName.empty())
		setWidgetText("LBL_PLRNAME", playerName);
	setWidgetText("LBL_NPCNAME", opponentName);

	refresh();
}

void PazaakGUI::setTutorial(KotORBase::PazaakTutorial *tutorial) {
	_tutorial = tutorial;
}

KotORBase::PazaakTutorial::Action PazaakGUI::showHelp(uint32_t strRef) {
	if (!_tutorial || (strRef == 0))
		return KotORBase::PazaakTutorial::kActionNone;

	const KotORBase::PazaakTutorial::Action action = showPazaakHelp(*_tutorial, strRef, _console);

	// The opponent doesn't play on while the player reads.
	_lastTime = EventMan.getTimestamp();

	return action;
}

bool PazaakGUI::warn(uint32_t (KotORBase::PazaakTutorial::*begin)(), KotORBase::PazaakTutorial::Action &action) {
	if (!_tutorial || !_tutorial->isEnabled())
		return false;

	action = showHelp((_tutorial->*begin)());
	return true;
}

void PazaakGUI::checkTutorial() {
	if (!_tutorial || !_tutorial->isEnabled())
		return;

	showHelp(_tutorial->beginGame());

	if (_game.getState() == PazaakGame::kStateOpponentTurn)
		showHelp(_tutorial->beginEnemyTurn());

	const int draws = _game.getPlayerDraws();
	if (draws > _drawsSeen) {
		_drawsSeen = draws;

		if (draws == 1)
			showHelp(_tutorial->beginDrawnCard());
		else
			showHelp(_tutorial->beginTotal(_game.getTable(PazaakGame::kSidePlayer).points));
	}
}

void PazaakGUI::show() {
	KotORBase::GUI::show();

	_lastTime = EventMan.getTimestamp();

	// Widgets hidden while the GUI was hidden stay so.
	update();
}

void PazaakGUI::update() {
	refresh();
	playSounds();
}

void PazaakGUI::setShown(const Common::UString &tag, bool shown) {
	Odyssey::Widget *widget = dynamic_cast<Odyssey::Widget *>(getWidget(tag));
	if (!widget)
		return;

	widget->setInvisible(!shown);

	if (!shown)
		widget->hide();
	else if (isVisible())
		widget->show();
}

void PazaakGUI::setFill(const Common::UString &tag, const Common::UString &fill) {
	Odyssey::Widget *widget = dynamic_cast<Odyssey::Widget *>(getWidget(tag));
	if (widget)
		widget->setFill(fill);
}

void PazaakGUI::refresh() {
	const bool playerTurn = (_game.getState() == PazaakGame::kStatePlayerTurn) &&
	                        (_game.getTurn() == PazaakGame::kSidePlayer);

	setShown("LBL_PLRTURN", _game.getTurn() == PazaakGame::kSidePlayer);
	setShown("LBL_NPCTURN", _game.getTurn() == PazaakGame::kSideOpponent);

	bool hasPlusMinus = false;

	for (int side = 0; side < 2; side++) {
		const PazaakGame::Table &table = _game.getTable(static_cast<PazaakGame::Side>(side));
		const char *prefix = (side == PazaakGame::kSidePlayer) ? "PLR" : "NPC";

		setWidgetText(Common::UString("LBL_") + prefix + "TOTAL", Common::composeString(table.points));

		for (int i = 0; i < PazaakGame::kTargetWins; i++)
			setFill(indexed((Common::UString("LBL_") + prefix + "SCORE").c_str(), i),
			        (i < table.wins) ? kTextureWinMarkWon : kTextureWinMarkEmpty);

		// The cards on the board
		for (int i = 0; i < PazaakGame::kBoardSlots; i++) {
			const Common::UString button = indexed((Common::UString("BTN_") + prefix).c_str(), i);
			const Common::UString label  = indexed((Common::UString("LBL_") + prefix).c_str(), i);

			const bool used = i < static_cast<int>(table.board.size());

			setShown(button, used);
			setShown(label, used);
			if (!used)
				continue;

			const PazaakGame::BoardCard &card = table.board[i];

			setFill(button, cardTexture(card.card, card.negative));
			setWidgetText(label, cardLabel(card.value, card.card != KotORBase::kPazaakCardInvalid));
		}

		// The hand: the player's face up, the opponent's face down
		for (int i = 0; i < PazaakGame::kHandSize; i++) {
			const Common::UString button = indexed((Common::UString("BTN_") + prefix + "SIDE").c_str(), i);
			const Common::UString label  = indexed((Common::UString("LBL_") + prefix + "SIDE").c_str(), i);

			const int card = (i < static_cast<int>(table.hand.size())) ? table.hand[i] : KotORBase::kPazaakCardInvalid;
			const bool held = card != KotORBase::kPazaakCardInvalid;
			const bool own  = side == PazaakGame::kSidePlayer;

			const bool plusMinus = held && KotORBase::isPazaakPlusMinusCard(card);
			if (!plusMinus && own)
				_negative[i] = false;

			setShown(button, held);
			setShown(label, held && own);
			if (own) {
				if (Odyssey::Widget *w = dynamic_cast<Odyssey::Widget *>(getWidget(button)))
					w->setDisabled(!playerTurn || table.handCardPlayed);
				setShown(indexed("BTN_FLIP", i), plusMinus && playerTurn && !table.handCardPlayed);
			}

			if (!held)
				continue;

			if (own) {
				hasPlusMinus = hasPlusMinus || plusMinus;

				setFill(button, cardTexture(card, _negative[i]));
				setWidgetText(label, cardLabel(KotORBase::pazaakCardValue(card, _negative[i]), true));
			} else {
				setFill(button, kTextureCardBack);
			}
		}
	}

	setShown("LBL_FLIPICON", hasPlusMinus);
	setShown("LBL_FLIPLEGEND", hasPlusMinus);

	setShown("BTN_XTEXT", playerTurn);
	setShown("BTN_YTEXT", playerTurn);
}

void PazaakGUI::playSounds() {
	for (const Common::UString &sound : _game.takeSounds())
		::Engines::playSound(sound, Sound::kSoundTypeSFX);
}

void PazaakGUI::checkSetOver() {
	if ((_game.getState() == PazaakGame::kStateSetOver) || (_game.getState() == PazaakGame::kStateMatchOver))
		_returnCode = kReturnCodeSetOver;
}

void PazaakGUI::callbackRun() {
	const uint32_t now = EventMan.getTimestamp();
	const float dt = (_lastTime == 0) ? 0.0f : ((now - _lastTime) / 1000.0f);
	_lastTime = now;

	checkTutorial();

	if (_game.getState() != PazaakGame::kStateOpponentTurn)
		return;

	_game.update(dt);

	update();
	checkSetOver();
}

void PazaakGUI::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if ((_game.getState() != PazaakGame::kStatePlayerTurn) || (_game.getTurn() != PazaakGame::kSidePlayer))
		return;

	const int points = _game.getTable(PazaakGame::kSidePlayer).points;
	KotORBase::PazaakTutorial::Action action = KotORBase::PazaakTutorial::kActionNone;

	if (tag == "BTN_XTEXT") {
		// The tutorial stands for the player who'd draw on a high total.
		if ((points > KotORBase::kPazaakTutorialContinueAbove) &&
		    warn(&KotORBase::PazaakTutorial::beginContinueHigh, action) && (action == KotORBase::PazaakTutorial::kActionStand))
			_game.stand();
		else
			_game.endTurn();
	} else if (tag == "BTN_YTEXT") {
		// Standing on a low total: the warning has the last word, and stands.
		if (points < KotORBase::kPazaakTutorialStandBelow)
			warn(&KotORBase::PazaakTutorial::beginStandLow, action);
		_game.stand();
	} else if (tag.beginsWith("BTN_FLIP")) {
		const int index = atoi(tag.c_str() + 8);
		if ((index >= 0) && (index < PazaakGame::kHandSize)) {
			_negative[index] = !_negative[index];
			::Engines::playSound("gui_actscroll", Sound::kSoundTypeSFX);
		}
	} else if (tag.beginsWith("BTN_PLRSIDE")) {
		const int index = atoi(tag.c_str() + 11);
		if ((index < 0) || (index >= PazaakGame::kHandSize) ||
		    (static_cast<size_t>(index) >= _game.getTable(PazaakGame::kSidePlayer).hand.size()))
			return;

		// Wasting a side card on a low total: warned, but it's played.
		if ((points < KotORBase::kPazaakTutorialPlaySideBelow) &&
		    !_game.getTable(PazaakGame::kSidePlayer).handCardPlayed &&
		    (_game.getTable(PazaakGame::kSidePlayer).hand[index] != KotORBase::kPazaakCardInvalid))
			warn(&KotORBase::PazaakTutorial::beginPlaySideLow, action);

		if (_game.playHandCard(index, _negative[index]))
			_negative[index] = false;
	} else
		return;

	update();
	checkTutorial();
	checkSetOver();
}

void PazaakGUI::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	// KotOR I has no forfeit button; Escape gives up the match, so that a
	// broken table can't trap the player. It asks first: the wager is lost.
	if (key == Events::kKeyEscape) {
		ConfirmDialog dialog(_console);
		dialog.setText(TalkMan.getString(kStrQuitPazaak));
		dialog.show();
		dialog.run();
		dialog.hide();

		if (dialog.getAccepted())
			_returnCode = kReturnCodeForfeit;

		// The opponent doesn't play on while the player is asked.
		_lastTime = EventMan.getTimestamp();
		return;
	}

	if ((_game.getState() != PazaakGame::kStatePlayerTurn) || (_game.getTurn() != PazaakGame::kSidePlayer))
		return;

	if (key == Events::kKeySpace || key == Events::kKeyReturn) {
		if (Widget *w = getWidget("BTN_XTEXT"))
			callbackActive(*w);
	} else if (key == Events::kKeyS) {
		if (Widget *w = getWidget("BTN_YTEXT"))
			callbackActive(*w);
	} else if (key >= Events::kKey1 && key <= Events::kKey4) {
		const int idx = static_cast<int>(key) - static_cast<int>(Events::kKey1);
		if (Widget *w = getWidget(indexed("BTN_PLRSIDE", idx)))
			callbackActive(*w);
	}
}

} // End of namespace KotOR

} // End of namespace Engines
