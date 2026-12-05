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
 *
 *  The rules follow KotOR.js (engine/managers/PazaakManager.ts), which
 *  carries them over from the original game: a shuffled 40-card main deck,
 *  four side cards dealt from each player's ten-card side deck, opponent
 *  side decks from pazaakdecks.2da and the opponent's stepped AI.
 */

#ifndef ENGINES_KOTORBASE_PAZAAK_H
#define ENGINES_KOTORBASE_PAZAAK_H

#include <functional>
#include <vector>

#include "src/common/types.h"
#include "src/common/ustring.h"

namespace Aurora {
	class TwoDAFile;
}

namespace Engines {

namespace KotORBase {

/** The side cards of KotOR I, numbered as the party table's PT_PAZAAKCARDS. */
enum PazaakCard {
	kPazaakCardInvalid    = -1,
	kPazaakCardPlus1      =  0, ///< +1 to +6 are 0 to 5.
	kPazaakCardMinus1     =  6, ///< -1 to -6 are 6 to 11.
	kPazaakCardPlusMinus1 = 12, ///< +/-1 to +/-6 are 12 to 17.
	kPazaakCardCount      = 18
};

/** TLK strings reporting the end of a set or the match. */
static const uint32_t kPazaakMsgWinSet    = 32334;
static const uint32_t kPazaakMsgLoseSet   = 32335;
static const uint32_t kPazaakMsgWinMatch  = 32336;
static const uint32_t kPazaakMsgLoseMatch = 32337;
static const uint32_t kPazaakMsgTied      = 32338;

/** A random number in [0, n). */
typedef std::function<int(int)> PazaakRandom;

/** Read a pazaakdecks.2da card: "+N", "-N", "*N" or "+-N" with N in 1-6.
 *  KotOR II's gold cards and anything else are invalid. */
int pazaakCardFromLabel(const Common::UString &label);

bool isPazaakPlusMinusCard(int card);

/** What playing this side card adds to the total. Plus/minus cards
 *  count negative if @p negative is set. */
int pazaakCardValue(int card, bool negative = false);

/** The opponent's side deck: the ten cards of row @p deck of pazaakdecks.2da.
 *  A negative deck, or one past the end, picks a row at random; an invalid
 *  card becomes a +1. Without a table, ten +1 cards. */
std::vector<int> pazaakOpponentDeck(const Aurora::TwoDAFile *decks, int deck, const PazaakRandom &random);

/** The largest wager allowed: never more than the player's credits.
 *  Zero means the game is played without a wager. */
uint32_t clampPazaakMaxWager(int maxWager, uint32_t gold);

/** How much the player's credits change at the end of the match: a win pays
 *  the wager, a loss costs it, but never more than the player has. */
int pazaakWinnings(bool won, uint32_t wager, uint32_t gold);

/** The message for a finished set. The set that decides the match reports
 *  the match instead. */
uint32_t pazaakSetResultMessage(int result, int winsAfter);

class PazaakGame {
public:
	static const int kTargetPoints = 20;
	static const int kTargetWins   =  3;
	static const int kBoardSlots   =  9;
	static const int kHandSize     =  4;

	enum Side {
		kSidePlayer   = 0,
		kSideOpponent = 1
	};

	/** The outcome of a set. */
	enum Result {
		kResultTied     = -1,
		kResultPlayer   =  0,
		kResultOpponent =  1
	};

	enum State {
		kStateIdle,       ///< No match started yet.
		kStatePlayerTurn, ///< Waiting for the player to play a card, end the turn or stand.
		kStateOpponentTurn, ///< A paced opponent plays; update() moves it on.
		kStateSetOver,    ///< A set is over; nextSet() deals the next.
		kStateMatchOver
	};

	/** A card on the board. */
	struct BoardCard {
		int value { 0 };
		int card { kPazaakCardInvalid }; ///< The side card, invalid for the main deck's.
		bool negative { false };         ///< A plus/minus card played as minus.
	};

	struct Table {
		std::vector<BoardCard> board;
		std::vector<int> hand; ///< kHandSize cards, invalid once played.
		int points { 0 };
		int wins { 0 };
		bool stand { false };
		bool handCardPlayed { false }; ///< One side card per turn.
	};

	/** @param random A random number source; the game's RNG if empty. */
	explicit PazaakGame(PazaakRandom random = PazaakRandom());

	/** Deal the hands and begin the first set with the player's turn. */
	void start(const std::vector<int> &playerSideDeck, const std::vector<int> &opponentSideDeck);

	/** Replace the main deck; cards are drawn from the back. When it runs
	 *  out, a freshly shuffled deck follows. */
	void setMainDeck(const std::vector<int> &deck);

	State getState() const;
	const Table &getTable(Side side) const;
	Side getTurn() const;

	/** The outcome of the last finished set and its message. */
	Result getSetResult() const;
	uint32_t getSetMessage() const;

	bool playerWon() const;

	/** The player plays a side card from the hand. Only once a turn. */
	bool playHandCard(size_t index, bool negative = false);
	/** The player ends the turn without standing. */
	void endTurn();
	/** The player stands on the current total for the rest of the set. */
	void stand();

	/** After a set is over, begin the next. */
	void nextSet();

	/** Let the opponent take its time, as KotOR.js does: 0.5 s after its turn
	 *  begins, 0.4 s before each card and 1 s after it. Unpaced (the
	 *  default), its whole turn plays out at once. */
	void setPaced(bool paced);
	/** Advance a paced opponent's turn by @p dt seconds. */
	void update(float dt);

	/** How many cards the player has drawn this match (for the tutorial). */
	int getPlayerDraws() const { return _playerDraws; }

	/** The GUI sounds played since the last call, oldest first. */
	std::vector<Common::UString> takeSounds();

private:
	enum AIResult {
		kAIDone     = 0,
		kAIDraw     = 1,
		kAIPlaySide = 2,
		kAIStand    = 3,
		kAIPass     = 4
	};

	struct SidePick {
		int total { 0 };
		int handIndex { -1 };
		bool negative { false };
	};

	PazaakRandom _random;

	Table _tables[2];
	Side _turn { kSidePlayer };
	State _state { kStateIdle };

	std::vector<int> _mainDeck;

	Result _setResult { kResultTied };
	uint32_t _setMessage { 0 };

	std::vector<Common::UString> _sounds;

	int _playerDraws { 0 };

	bool _paced { false };
	float _wait { 0.0f };      ///< Seconds until the opponent's next step.
	int _aiStep { 0 };         ///< The AI's step, its last result.
	int _aiAction { kAIDone }; ///< A card the opponent is about to draw or play.
	SidePick _aiPick;
	int _aiDecisions { 0 };    ///< Against a runaway AI.

	int random(int n);

	void dealHand(Table &table, const std::vector<int> &sideDeck);
	void shuffleMainDeck();
	int drawMainCard();
	void addCard(Table &table, const BoardCard &card);
	bool playSideCard(Side side, size_t index, bool negative);

	void beginSet();
	void beginTurn(Side side);
	void finishTurn(Side side, bool standing);
	void finishSet();
	Result determineSetWinner() const;

	void opponentTurn();
	void stepOpponent();
	int aiStep(int step, SidePick &pick);
	SidePick findSideCardTotal(const Table &table, bool maximize) const;
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_PAZAAK_H
