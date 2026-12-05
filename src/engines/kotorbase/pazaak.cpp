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
 *  Pazaak, the card game of Star Wars: Knights of the Old Republic.
 */

#include <string>

#include "src/common/util.h"
#include "src/common/strutil.h"
#include "src/common/random.h"
#include "src/common/fallthrough.h"

#include "src/aurora/2dafile.h"

#include "src/engines/kotorbase/pazaak.h"

namespace Engines {

namespace KotORBase {

/** The total of a busted side, below any other. */
static const int kBust = -1000000;

/** Copies of each card 1 to 10 in the main deck. */
static const int kMainDeckCopies = 4;

static const char * const kSoundStartTurn = "mgs_startturn";
static const char * const kSoundDrawMain  = "mgs_drawmain";
static const char * const kSoundPlaySide  = "mgs_playside";
static const char * const kSoundWarnBust  = "mgs_warnbust";
static const char * const kSoundWinSet    = "mgs_winset";
static const char * const kSoundLoseSet   = "mgs_loseset";
static const char * const kSoundWinMatch  = "mgs_winmatch";
static const char * const kSoundLoseMatch = "mgs_losematch";

int pazaakCardFromLabel(const Common::UString &label) {
	std::string entry = label.c_str();

	const size_t first = entry.find_first_not_of(" \t");
	if (first == std::string::npos)
		return kPazaakCardInvalid;
	entry = entry.substr(first);

	int base = kPazaakCardInvalid;
	size_t digit = 1;

	if (entry.compare(0, 2, "+-") == 0) {
		base  = kPazaakCardPlusMinus1;
		digit = 2;
	} else if (entry[0] == '*') {
		base = kPazaakCardPlusMinus1;
	} else if (entry[0] == '-') {
		base = kPazaakCardMinus1;
	} else if (entry[0] == '+') {
		base = kPazaakCardPlus1;
	}

	if ((base == kPazaakCardInvalid) || (digit >= entry.size()))
		return kPazaakCardInvalid;

	const int value = entry[digit] - '0';
	if ((value < 1) || (value > 6))
		return kPazaakCardInvalid;

	return base + value - 1;
}

bool isPazaakPlusMinusCard(int card) {
	return (card >= kPazaakCardPlusMinus1) && (card < kPazaakCardCount);
}

int pazaakCardValue(int card, bool negative) {
	if ((card < 0) || (card >= kPazaakCardCount))
		return 0;

	const int value = (card % 6) + 1;

	if (card < kPazaakCardMinus1)
		return value;
	if (card < kPazaakCardPlusMinus1)
		return -value;

	return negative ? -value : value;
}

std::vector<int> pazaakOpponentDeck(const Aurora::TwoDAFile *decks, int deck, const PazaakRandom &random) {
	std::vector<int> cards(10, kPazaakCardPlus1);
	if (!decks || (decks->getRowCount() == 0))
		return cards;

	const int rows = static_cast<int>(decks->getRowCount());
	if (deck < 0)
		deck = random ? CLIP(random(rows), 0, rows - 1) : RNG.getNext(0, rows);
	if (deck >= rows)
		deck = 0;

	const Aurora::TwoDARow &row = decks->getRow(static_cast<size_t>(deck));
	for (size_t i = 0; i < cards.size(); i++) {
		const int card = pazaakCardFromLabel(row.getString("card" + Common::composeString(i)));
		if (card != kPazaakCardInvalid)
			cards[i] = card;
	}

	return cards;
}

uint32_t clampPazaakMaxWager(int maxWager, uint32_t gold) {
	if (maxWager <= 0)
		return 0;

	return MIN(static_cast<uint32_t>(maxWager), gold);
}

int pazaakWinnings(bool won, uint32_t wager, uint32_t gold) {
	if (wager == 0)
		return 0;

	return won ? static_cast<int>(wager) : -static_cast<int>(MIN(wager, gold));
}

uint32_t pazaakSetResultMessage(int result, int winsAfter) {
	const bool match = winsAfter >= PazaakGame::kTargetWins;

	if (result == PazaakGame::kResultPlayer)
		return match ? kPazaakMsgWinMatch : kPazaakMsgWinSet;
	if (result == PazaakGame::kResultOpponent)
		return match ? kPazaakMsgLoseMatch : kPazaakMsgLoseSet;

	return kPazaakMsgTied;
}


PazaakGame::PazaakGame(PazaakRandom random) : _random(std::move(random)) {
}

int PazaakGame::random(int n) {
	if (n <= 1)
		return 0;

	if (_random)
		return CLIP(_random(n), 0, n - 1);

	return RNG.getNext(0, n);
}

PazaakGame::State PazaakGame::getState() const {
	return _state;
}

const PazaakGame::Table &PazaakGame::getTable(Side side) const {
	return _tables[side];
}

PazaakGame::Side PazaakGame::getTurn() const {
	return _turn;
}

PazaakGame::Result PazaakGame::getSetResult() const {
	return _setResult;
}

uint32_t PazaakGame::getSetMessage() const {
	return _setMessage;
}

bool PazaakGame::playerWon() const {
	return (_state == kStateMatchOver) && (_tables[kSidePlayer].wins >= kTargetWins);
}

std::vector<Common::UString> PazaakGame::takeSounds() {
	std::vector<Common::UString> sounds;
	sounds.swap(_sounds);

	return sounds;
}

void PazaakGame::setMainDeck(const std::vector<int> &deck) {
	_mainDeck = deck;
}

void PazaakGame::start(const std::vector<int> &playerSideDeck, const std::vector<int> &opponentSideDeck) {
	for (Table &table : _tables)
		table = Table();

	_playerDraws = 0;

	dealHand(_tables[kSidePlayer], playerSideDeck);
	dealHand(_tables[kSideOpponent], opponentSideDeck);

	beginSet();
}

void PazaakGame::dealHand(Table &table, const std::vector<int> &sideDeck) {
	// Four different cards of the side deck, at random. The hand lasts the
	// whole match: played cards are not replaced.
	std::vector<int> remaining;
	for (int card : sideDeck)
		if ((card >= 0) && (card < kPazaakCardCount))
			remaining.push_back(card);

	table.hand.assign(kHandSize, kPazaakCardInvalid);
	for (int i = 0; (i < kHandSize) && !remaining.empty(); i++) {
		const int pick = random(static_cast<int>(remaining.size()));

		table.hand[i] = remaining[pick];
		remaining.erase(remaining.begin() + pick);
	}
}

void PazaakGame::shuffleMainDeck() {
	_mainDeck.clear();
	for (int copy = 0; copy < kMainDeckCopies; copy++)
		for (int value = 1; value <= 10; value++)
			_mainDeck.push_back(value);

	for (int i = static_cast<int>(_mainDeck.size()) - 1; i > 0; i--)
		std::swap(_mainDeck[i], _mainDeck[random(i + 1)]);
}

int PazaakGame::drawMainCard() {
	if (_mainDeck.empty())
		shuffleMainDeck();

	const int card = _mainDeck.back();
	_mainDeck.pop_back();

	return card;
}

void PazaakGame::addCard(Table &table, const BoardCard &card) {
	if (table.board.size() < static_cast<size_t>(kBoardSlots)) {
		table.board.push_back(card);
		table.points += card.value;
	}

	// Reaching exactly 20 or filling the last slot stands automatically.
	if ((table.board.size() >= static_cast<size_t>(kBoardSlots)) || (table.points == kTargetPoints))
		table.stand = true;
}

bool PazaakGame::playSideCard(Side side, size_t index, bool negative) {
	Table &table = _tables[side];

	if (table.handCardPlayed || (index >= table.hand.size()) || (table.hand[index] == kPazaakCardInvalid))
		return false;
	if (table.board.size() >= static_cast<size_t>(kBoardSlots))
		return false;

	BoardCard card;
	card.card     = table.hand[index];
	card.negative = negative && isPazaakPlusMinusCard(card.card);
	card.value    = pazaakCardValue(card.card, card.negative);

	addCard(table, card);

	table.hand[index] = kPazaakCardInvalid;
	table.handCardPlayed = true;

	_sounds.push_back(kSoundPlaySide);
	return true;
}

bool PazaakGame::playHandCard(size_t index, bool negative) {
	if ((_state != kStatePlayerTurn) || (_turn != kSidePlayer))
		return false;

	if (!playSideCard(kSidePlayer, index, negative))
		return false;

	if (_tables[kSidePlayer].stand)
		finishTurn(kSidePlayer, true);

	return true;
}

void PazaakGame::endTurn() {
	if ((_state == kStatePlayerTurn) && (_turn == kSidePlayer))
		finishTurn(kSidePlayer, false);
}

void PazaakGame::stand() {
	if ((_state == kStatePlayerTurn) && (_turn == kSidePlayer))
		finishTurn(kSidePlayer, true);
}

void PazaakGame::nextSet() {
	if (_state == kStateSetOver)
		beginSet();
}

void PazaakGame::beginSet() {
	for (Table &table : _tables) {
		table.board.clear();
		table.points = 0;
		table.stand = false;
		table.handCardPlayed = false;
	}

	// In KotOR I the player opens every set.
	beginTurn(kSidePlayer);
}

void PazaakGame::beginTurn(Side side) {
	Table &table = _tables[side];

	_turn = side;
	table.handCardPlayed = false;

	if (table.stand) {
		finishTurn(side, true);
		return;
	}

	_sounds.push_back(kSoundStartTurn);

	if (side == kSideOpponent) {
		opponentTurn();
		return;
	}

	// The player's turn starts with a card from the main deck.
	BoardCard card;
	card.value = drawMainCard();
	addCard(table, card);
	_playerDraws++;

	_sounds.push_back(kSoundDrawMain);
	if (table.points > kTargetPoints)
		_sounds.push_back(kSoundWarnBust);

	if (table.stand) {
		finishTurn(side, true);
		return;
	}

	_state = kStatePlayerTurn;
}

void PazaakGame::finishTurn(Side side, bool standing) {
	if (standing)
		_tables[side].stand = true;

	// A bust isn't final until the end of the turn: a minus card can still
	// save it. Past that, the set is over.
	if ((_tables[kSidePlayer].points > kTargetPoints) || (_tables[kSideOpponent].points > kTargetPoints)) {
		_tables[kSidePlayer].stand = true;
		_tables[kSideOpponent].stand = true;
	}

	if (_tables[kSidePlayer].stand && _tables[kSideOpponent].stand) {
		finishSet();
		return;
	}

	beginTurn((side == kSidePlayer) ? kSideOpponent : kSidePlayer);
}

PazaakGame::Result PazaakGame::determineSetWinner() const {
	const Table &player   = _tables[kSidePlayer];
	const Table &opponent = _tables[kSideOpponent];

	const int playerScore   = (player.points   > kTargetPoints) ? kBust : player.points;
	const int opponentScore = (opponent.points > kTargetPoints) ? kBust : opponent.points;

	// In KotOR I a full board doesn't win by itself, and there are no tie breakers.
	if (playerScore > opponentScore)
		return kResultPlayer;
	if (opponentScore > playerScore)
		return kResultOpponent;

	return kResultTied;
}

void PazaakGame::finishSet() {
	_setResult = determineSetWinner();

	int winsAfter = 0;
	if (_setResult == kResultPlayer) {
		winsAfter = ++_tables[kSidePlayer].wins;
		_sounds.push_back((winsAfter >= kTargetWins) ? kSoundWinMatch : kSoundWinSet);
	} else if (_setResult == kResultOpponent) {
		winsAfter = ++_tables[kSideOpponent].wins;
		_sounds.push_back((winsAfter >= kTargetWins) ? kSoundLoseMatch : kSoundLoseSet);
	}

	_setMessage = pazaakSetResultMessage(_setResult, winsAfter);

	if ((_tables[kSidePlayer].wins >= kTargetWins) || (_tables[kSideOpponent].wins >= kTargetWins))
		_state = kStateMatchOver;
	else
		_state = kStateSetOver;
}

/** KotOR.js' pauses in the opponent's turn (s). */
static const float kWaitTurnStart  = 0.5f;
static const float kWaitBeforeCard = 0.4f;
static const float kWaitAfterCard  = 1.0f;

/** Most AI decisions a turn may take before the opponent just stands. */
static const int kMaxAIDecisions = 16;

void PazaakGame::setPaced(bool paced) {
	_paced = paced;
}

void PazaakGame::opponentTurn() {
	_state       = kStateOpponentTurn;
	_wait        = kWaitTurnStart;
	_aiStep      = 0;
	_aiAction    = kAIDone;
	_aiPick      = SidePick();
	_aiDecisions = 0;

	if (_paced)
		return;

	// A turn that ends may start the next (the player stands): the inner call plays it out.
	while (_state == kStateOpponentTurn)
		stepOpponent();
}

void PazaakGame::update(float dt) {
	if (_state != kStateOpponentTurn)
		return;

	_wait -= MAX(dt, 0.0f);
	while ((_state == kStateOpponentTurn) && (_wait <= 0.0f)) {
		const float over = -_wait;
		stepOpponent();
		_wait -= over;
	}
}

void PazaakGame::stepOpponent() {
	Table &table = _tables[kSideOpponent];

	// The card it chose
	if (_aiAction == kAIDraw) {
		_aiAction = kAIDone;

		BoardCard card;
		card.value = drawMainCard();
		addCard(table, card);

		_sounds.push_back(kSoundDrawMain);
		if (table.points > kTargetPoints)
			_sounds.push_back(kSoundWarnBust);

		_wait = kWaitAfterCard;
		return;
	}

	if (_aiAction == kAIPlaySide) {
		_aiAction = kAIDone;

		playSideCard(kSideOpponent, static_cast<size_t>(_aiPick.handIndex), _aiPick.negative);

		_wait = kWaitAfterCard;
		return;
	}

	if (_aiDecisions++ >= kMaxAIDecisions) {
		finishTurn(kSideOpponent, true);
		return;
	}

	// Each step's result is also the next step.
	SidePick pick;
	_aiStep = aiStep(_aiStep, pick);

	switch (_aiStep) {
		case kAIDraw:
		case kAIPlaySide:
			_aiAction = _aiStep;
			_aiPick   = pick;
			_wait     = kWaitBeforeCard;
			break;

		case kAIStand:
			finishTurn(kSideOpponent, true);
			break;

		case kAIPass:
			finishTurn(kSideOpponent, false);
			break;

		default:
			finishTurn(kSideOpponent, table.stand);
			break;
	}
}

PazaakGame::SidePick PazaakGame::findSideCardTotal(const Table &table, bool maximize) const {
	// The best (maximize) or lowest unbusted (minimize) total one side card
	// can reach. Plus/minus cards are tried negative first; an equal total
	// only replaces a plus/minus pick.
	const int raw = table.points;

	SidePick pick;
	pick.total = (raw > kTargetPoints) ? kBust : raw;

	bool bestIsPlusMinus = false;

	for (size_t i = 0; i < table.hand.size(); i++) {
		const int card = table.hand[i];
		if (card == kPazaakCardInvalid)
			continue;

		const bool plusMinus = isPazaakPlusMinusCard(card);

		for (int option = 0; option < (plusMinus ? 2 : 1); option++) {
			const bool negative = plusMinus && (option == 0);

			int total = raw + pazaakCardValue(card, negative);
			if (total > kTargetPoints)
				total = kBust;

			bool take = maximize ? (total > pick.total) : ((total > kBust) && (total < pick.total));
			if (!take && (total == pick.total) && bestIsPlusMinus)
				take = true;

			if (take) {
				pick.total     = total;
				pick.handIndex = static_cast<int>(i);
				pick.negative  = negative;

				bestIsPlusMinus = plusMinus;
			}
		}
	}

	return pick;
}

int PazaakGame::aiStep(int step, SidePick &pick) {
	Table &ai     = _tables[kSideOpponent];
	Table &player = _tables[kSidePlayer];

	int playerTotal = player.points;
	if (playerTotal > kTargetPoints) {
		playerTotal = kBust;
		player.stand = true;
	}

	switch (step) {
		case 0:
			return ai.stand ? kAIDone : kAIDraw;

		case 1: {
			const int aiRaw = ai.points;
			const bool earlySets = (player.wins + 1) < kTargetWins;

			// Already ahead of a standing player.
			if (player.stand && (playerTotal < aiRaw) && (aiRaw <= kTargetPoints))
				return kAIStand;

			const SidePick minSide = findSideCardTotal(ai, false);
			const SidePick maxSide = findSideCardTotal(ai, true);

			if ((maxSide.total > 17) && (playerTotal <= maxSide.total) &&
			    ((maxSide.total > 19) || ((maxSide.total > 18) && (minSide.total > 11)) || (minSide.total > 13)) &&
			    (maxSide.handIndex >= 0)) {

				pick = maxSide;
				return kAIPlaySide;
			}

			if (aiRaw > kTargetPoints) {
				if (earlySets && (playerTotal > 17) && (maxSide.total < playerTotal))
					return kAIPass;

				if (maxSide.handIndex >= 0) {
					pick = maxSide;
					return kAIPlaySide;
				}
			}
		}
			// Otherwise decide between standing and passing
			XOREOS_FALLTHROUGH;

		case 2: {
			const int aiTotal = (ai.points > kTargetPoints) ? kBust : ai.points;

			if (player.stand && (aiTotal < playerTotal))
				return kAIPass;

			if ((aiTotal < 18) && (findSideCardTotal(ai, false).total < 16))
				return kAIPass;

			return kAIStand;
		}

		default:
			return kAIDone;
	}
}

} // End of namespace KotORBase

} // End of namespace Engines
