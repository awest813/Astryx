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
 *  Unit tests for Pazaak in KotOR.
 */

#include <algorithm>
#include <memory>
#include <vector>

#include "gtest/gtest.h"

#include "src/common/ustring.h"
#include "src/common/memreadstream.h"

#include "src/aurora/2dafile.h"

#include "src/engines/kotorbase/pazaak.h"

using namespace Engines::KotORBase;

static int firstChoice(int) {
	return 0;
}

static int lastChoice(int n) {
	return n - 1;
}

/** A main deck that deals these cards in this order. */
static std::vector<int> dealing(std::vector<int> cards) {
	std::reverse(cards.begin(), cards.end());
	return cards;
}

static Aurora::TwoDAFile *makeTwoDA(const char *text) {
	Common::MemoryReadStream stream(text);
	return new Aurora::TwoDAFile(stream);
}

TEST(KotORPazaakCards, LabelsOfPazaakDecks) {
	EXPECT_EQ(pazaakCardFromLabel("+1"), kPazaakCardPlus1);
	EXPECT_EQ(pazaakCardFromLabel("+6"), kPazaakCardPlus1 + 5);
	EXPECT_EQ(pazaakCardFromLabel("-3"), kPazaakCardMinus1 + 2);
	EXPECT_EQ(pazaakCardFromLabel("*1"), kPazaakCardPlusMinus1);
	EXPECT_EQ(pazaakCardFromLabel("*6"), kPazaakCardPlusMinus1 + 5);
	EXPECT_EQ(pazaakCardFromLabel("+-4"), kPazaakCardPlusMinus1 + 3);
	EXPECT_EQ(pazaakCardFromLabel(" -2"), kPazaakCardMinus1 + 1);

	// KotOR II's gold cards and anything malformed
	EXPECT_EQ(pazaakCardFromLabel("$$"), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel("F1"), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel("TT"), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel(""), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel("+9"), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel("+0"), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel("x1"), kPazaakCardInvalid);
	EXPECT_EQ(pazaakCardFromLabel("+"), kPazaakCardInvalid);
}

TEST(KotORPazaakCards, Values) {
	EXPECT_EQ(pazaakCardValue(kPazaakCardPlus1 + 3), 4);
	EXPECT_EQ(pazaakCardValue(kPazaakCardMinus1 + 5), -6);
	EXPECT_EQ(pazaakCardValue(kPazaakCardPlusMinus1 + 1), 2);
	EXPECT_EQ(pazaakCardValue(kPazaakCardPlusMinus1 + 1, true), -2);
	EXPECT_EQ(pazaakCardValue(kPazaakCardPlus1, true), 1);
	EXPECT_EQ(pazaakCardValue(kPazaakCardInvalid), 0);

	EXPECT_TRUE(isPazaakPlusMinusCard(kPazaakCardPlusMinus1 + 5));
	EXPECT_FALSE(isPazaakPlusMinusCard(kPazaakCardMinus1 + 5));
}

TEST(KotORPazaakCards, OpponentDeckFromPazaakDecks) {
	std::unique_ptr<Aurora::TwoDAFile> decks(makeTwoDA(
		"2DA V2.0\n"
		"\n"
		"   deckname card0 card1 card2 card3 card4 card5 card6 card7 card8 card9\n"
		"0  first    +1    +2    +3    +4    +5    +6    -1    -2    -3    -4\n"
		"1  second   *1    *2    -6    $$    ****  +2    +2    +2    +2    +-3\n"));

	const std::vector<int> first = pazaakOpponentDeck(decks.get(), 0, firstChoice);
	EXPECT_EQ(first, (std::vector<int>{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 }));

	// Invalid and empty cards become +1
	const std::vector<int> second = pazaakOpponentDeck(decks.get(), 1, firstChoice);
	EXPECT_EQ(second, (std::vector<int>{ 12, 13, 11, 0, 0, 1, 1, 1, 1, 14 }));

	// A negative deck picks a row at random, one past the end falls back to the first
	EXPECT_EQ(pazaakOpponentDeck(decks.get(), -1, lastChoice), second);
	EXPECT_EQ(pazaakOpponentDeck(decks.get(), 5, lastChoice), first);

	EXPECT_EQ(pazaakOpponentDeck(nullptr, 0, firstChoice), std::vector<int>(10, kPazaakCardPlus1));
}

TEST(KotORPazaakWager, NeverMoreThanTheCredits) {
	EXPECT_EQ(clampPazaakMaxWager(500, 200), 200u);
	EXPECT_EQ(clampPazaakMaxWager(50, 200), 50u);
	EXPECT_EQ(clampPazaakMaxWager(0, 200), 0u);
	EXPECT_EQ(clampPazaakMaxWager(-10, 200), 0u);
	EXPECT_EQ(clampPazaakMaxWager(100, 0), 0u);

	EXPECT_EQ(pazaakWinnings(true, 100, 50), 100);
	EXPECT_EQ(pazaakWinnings(false, 100, 50), -50);
	EXPECT_EQ(pazaakWinnings(false, 100, 300), -100);
	EXPECT_EQ(pazaakWinnings(true, 0, 300), 0);
}

TEST(KotORPazaakMessages, SetAndMatch) {
	EXPECT_EQ(pazaakSetResultMessage(PazaakGame::kResultPlayer, 1), kPazaakMsgWinSet);
	EXPECT_EQ(pazaakSetResultMessage(PazaakGame::kResultPlayer, 3), kPazaakMsgWinMatch);
	EXPECT_EQ(pazaakSetResultMessage(PazaakGame::kResultOpponent, 2), kPazaakMsgLoseSet);
	EXPECT_EQ(pazaakSetResultMessage(PazaakGame::kResultOpponent, 3), kPazaakMsgLoseMatch);
	EXPECT_EQ(pazaakSetResultMessage(PazaakGame::kResultTied, 0), kPazaakMsgTied);

	EXPECT_EQ(kPazaakMsgWinSet, 32334u);
	EXPECT_EQ(kPazaakMsgTied, 32338u);
}

TEST(KotORPazaakGame, DealsFourCardsOfTheSideDeck) {
	const std::vector<int> side = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };

	PazaakGame first(firstChoice);
	first.start(side, side);
	EXPECT_EQ(first.getTable(PazaakGame::kSidePlayer).hand, (std::vector<int>{ 0, 1, 2, 3 }));

	PazaakGame last(lastChoice);
	last.start(side, side);
	EXPECT_EQ(last.getTable(PazaakGame::kSideOpponent).hand, (std::vector<int>{ 9, 8, 7, 6 }));

	// Too few cards leave empty slots
	PazaakGame few(firstChoice);
	few.start({ 5 }, {});
	EXPECT_EQ(few.getTable(PazaakGame::kSidePlayer).hand, (std::vector<int>{ 5, -1, -1, -1 }));
	EXPECT_EQ(few.getTable(PazaakGame::kSideOpponent).hand, std::vector<int>(4, -1));
}

TEST(KotORPazaakGame, PlayerOpensWithADraw) {
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 5 }));
	game.start({}, {});

	const PazaakGame::Table &player = game.getTable(PazaakGame::kSidePlayer);
	EXPECT_EQ(game.getState(), PazaakGame::kStatePlayerTurn);
	EXPECT_EQ(game.getTurn(), PazaakGame::kSidePlayer);
	ASSERT_EQ(player.board.size(), 1u);
	EXPECT_EQ(player.board[0].value, 5);
	EXPECT_EQ(player.points, 5);

	const std::vector<Common::UString> sounds = game.takeSounds();
	EXPECT_EQ(sounds, (std::vector<Common::UString>{ "mgs_startturn", "mgs_drawmain" }));
	EXPECT_TRUE(game.takeSounds().empty());
	EXPECT_EQ(game.getPlayerDraws(), 1);

	// Each of the player's turns opens with a draw; a new match starts over.
	game.endTurn();
	EXPECT_EQ(game.getPlayerDraws(), 2);

	game.start({}, {});
	EXPECT_EQ(game.getPlayerDraws(), 1);
}

TEST(KotORPazaakGame, MainDeckReshufflesWhenEmpty) {
	PazaakGame game(firstChoice);
	game.start({}, {});

	const int points = game.getTable(PazaakGame::kSidePlayer).points;
	EXPECT_GE(points, 1);
	EXPECT_LE(points, 10);
}

TEST(KotORPazaakGame, OneSideCardATurn) {
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 5 }));
	game.start({ 0, 0, 0, 0 }, {});

	EXPECT_TRUE(game.playHandCard(0));
	EXPECT_FALSE(game.playHandCard(1));
	EXPECT_FALSE(game.playHandCard(0));

	const PazaakGame::Table &player = game.getTable(PazaakGame::kSidePlayer);
	EXPECT_EQ(player.points, 6);
	EXPECT_EQ(player.hand, (std::vector<int>{ -1, 0, 0, 0 }));
	ASSERT_EQ(player.board.size(), 2u);
	EXPECT_EQ(player.board[1].card, 0);
}

TEST(KotORPazaakGame, PlusMinusCardsPlayEitherWay) {
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 8 }));
	game.start({ kPazaakCardPlusMinus1 + 2 }, {});

	EXPECT_TRUE(game.playHandCard(0, true));

	const PazaakGame::Table &player = game.getTable(PazaakGame::kSidePlayer);
	EXPECT_EQ(player.points, 5);
	EXPECT_TRUE(player.board[1].negative);
	EXPECT_EQ(player.board[1].value, -3);
}

TEST(KotORPazaakGame, MinusCardSavesABust) {
	// Player 10, 6, 8 (bust at 24, saved to 20); the opponent, without side
	// cards, passes on 2 and 4, then 14 and 19 behind a standing 20, and busts.
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 10, 2, 6, 2, 8, 10, 5, 3 }));
	game.start({ kPazaakCardMinus1 + 3, 0, 0, 0 }, {});

	game.endTurn();
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).points, 2);
	game.endTurn();
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).points, 4);

	// The bust isn't final until the turn ends
	EXPECT_EQ(game.getTable(PazaakGame::kSidePlayer).points, 24);
	EXPECT_EQ(game.getState(), PazaakGame::kStatePlayerTurn);
	game.takeSounds();

	EXPECT_TRUE(game.playHandCard(0));

	// Reaching 20 stands; the opponent plays the rest of the set
	const PazaakGame::Table &player   = game.getTable(PazaakGame::kSidePlayer);
	const PazaakGame::Table &opponent = game.getTable(PazaakGame::kSideOpponent);
	EXPECT_EQ(player.points, 20);
	EXPECT_TRUE(player.stand);
	EXPECT_EQ(opponent.points, 22);

	EXPECT_EQ(game.getState(), PazaakGame::kStateSetOver);
	EXPECT_EQ(game.getSetResult(), PazaakGame::kResultPlayer);
	EXPECT_EQ(game.getSetMessage(), kPazaakMsgWinSet);
	EXPECT_EQ(player.wins, 1);
	EXPECT_EQ(opponent.wins, 0);

	const std::vector<Common::UString> sounds = game.takeSounds();
	ASSERT_FALSE(sounds.empty());
	EXPECT_EQ(sounds.front(), "mgs_playside");
	EXPECT_EQ(sounds.back(), "mgs_winset");
}

TEST(KotORPazaakGame, BustAtTheEndOfTheTurnLosesTheSet) {
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 10, 2, 6, 2, 8 }));
	game.start({ kPazaakCardMinus1 + 3 }, {});

	game.endTurn();
	game.endTurn();
	game.endTurn();

	EXPECT_EQ(game.getState(), PazaakGame::kStateSetOver);
	EXPECT_EQ(game.getSetResult(), PazaakGame::kResultOpponent);
	EXPECT_EQ(game.getSetMessage(), kPazaakMsgLoseSet);
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).wins, 1);
}

TEST(KotORPazaakGame, EqualTotalsTie) {
	// Player 10 + 7 stands on 17; the opponent passes on 7 and stands on 17.
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 10, 7, 7, 10 }));
	game.start({}, {});

	game.endTurn();
	game.stand();

	EXPECT_EQ(game.getState(), PazaakGame::kStateSetOver);
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).points, 17);
	EXPECT_EQ(game.getSetResult(), PazaakGame::kResultTied);
	EXPECT_EQ(game.getSetMessage(), kPazaakMsgTied);
	EXPECT_EQ(game.getTable(PazaakGame::kSidePlayer).wins, 0);
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).wins, 0);
}

TEST(KotORPazaakGame, OpponentPlaysASideCardToReachTwenty) {
	// Player 10, 5; the opponent passes on 7, draws 10 to 17 and plays its +3.
	PazaakGame game(firstChoice);
	game.setMainDeck(dealing({ 10, 7, 5, 10 }));
	game.start({}, { kPazaakCardPlus1 + 2 });

	game.endTurn();
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).points, 7);
	game.endTurn();

	const PazaakGame::Table &opponent = game.getTable(PazaakGame::kSideOpponent);
	EXPECT_EQ(opponent.points, 20);
	EXPECT_TRUE(opponent.stand);
	ASSERT_EQ(opponent.board.size(), 3u);
	EXPECT_EQ(opponent.board[2].card, kPazaakCardPlus1 + 2);
	EXPECT_EQ(opponent.hand[0], kPazaakCardInvalid);

	// Back to the player, who still has to beat 20
	EXPECT_EQ(game.getState(), PazaakGame::kStatePlayerTurn);
}

TEST(KotORPazaakGame, FirstToThreeSetsWinsTheMatch) {
	// Each set: the player draws 10 and 10 (standing on 20); the opponent
	// passes on 6 and 16, then busts on 26.
	std::vector<int> sets;
	for (int i = 0; i < 3; i++)
		sets.insert(sets.end(), { 10, 6, 10, 10, 10 });

	PazaakGame game(firstChoice);
	game.setMainDeck(dealing(sets));
	game.start({}, {});

	for (int set = 1; set <= 3; set++) {
		game.endTurn();

		EXPECT_EQ(game.getTable(PazaakGame::kSidePlayer).wins, set);
		if (set < 3) {
			EXPECT_EQ(game.getState(), PazaakGame::kStateSetOver);
			EXPECT_EQ(game.getSetMessage(), kPazaakMsgWinSet);
			EXPECT_FALSE(game.playerWon());

			game.nextSet();
			EXPECT_EQ(game.getTable(PazaakGame::kSidePlayer).points, 10);
			EXPECT_TRUE(game.getTable(PazaakGame::kSideOpponent).board.empty());
		}
	}

	EXPECT_EQ(game.getState(), PazaakGame::kStateMatchOver);
	EXPECT_EQ(game.getSetMessage(), kPazaakMsgWinMatch);
	EXPECT_TRUE(game.playerWon());

	// Nothing more happens
	game.nextSet();
	game.endTurn();
	EXPECT_EQ(game.getState(), PazaakGame::kStateMatchOver);
	EXPECT_EQ(game.takeSounds().back(), "mgs_winmatch");
}

TEST(KotORPazaakGame, NineCardsStand) {
	PazaakGame game(firstChoice);
	game.setMainDeck(std::vector<int>(18, 1));
	game.start({}, {});

	// The opponent passes below 16 too, so both draw ones
	for (int i = 0; i < 8; i++)
		game.endTurn();

	EXPECT_EQ(game.getTable(PazaakGame::kSidePlayer).board.size(), 9u);
	EXPECT_TRUE(game.getTable(PazaakGame::kSidePlayer).stand);

	// A full board doesn't win by itself in KotOR I
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).board.size(), 9u);
	EXPECT_EQ(game.getState(), PazaakGame::kStateSetOver);
	EXPECT_EQ(game.getSetResult(), PazaakGame::kResultTied);
}

TEST(KotORPazaakGame, PacedOpponentTakesItsTime) {
	// As OpponentPlaysASideCardToReachTwenty, step by step.
	PazaakGame game(firstChoice);
	game.setPaced(true);
	game.setMainDeck(dealing({ 10, 7, 5, 10 }));
	game.start({}, { kPazaakCardPlus1 + 2 });

	const PazaakGame::Table &opponent = game.getTable(PazaakGame::kSideOpponent);

	game.endTurn();
	EXPECT_EQ(game.getState(), PazaakGame::kStateOpponentTurn);
	EXPECT_EQ(game.getTurn(), PazaakGame::kSideOpponent);

	// The player can't act meanwhile
	game.stand();
	EXPECT_FALSE(game.getTable(PazaakGame::kSidePlayer).stand);

	game.update(0.49f); // Turn start: 0.5 s
	game.update(0.02f); // It will draw: 0.4 s
	game.update(0.38f);
	EXPECT_TRUE(opponent.board.empty());
	game.update(0.02f);
	ASSERT_EQ(opponent.board.size(), 1u);
	EXPECT_EQ(opponent.points, 7);

	game.update(0.98f); // After the card: 1 s
	EXPECT_EQ(game.getState(), PazaakGame::kStateOpponentTurn);
	game.update(0.02f); // It passes
	EXPECT_EQ(game.getState(), PazaakGame::kStatePlayerTurn);

	// The second turn ends with the +3: 0.5 + 0.4 + 1 + 0.4 s in
	game.endTurn();
	game.update(2.28f);
	EXPECT_EQ(opponent.points, 17);
	game.update(0.04f);
	EXPECT_EQ(opponent.points, 20);
	EXPECT_EQ(game.getState(), PazaakGame::kStateOpponentTurn);

	game.update(1.0f);
	EXPECT_TRUE(opponent.stand);
	EXPECT_EQ(game.getState(), PazaakGame::kStatePlayerTurn);
}

TEST(KotORPazaakGame, PacedOpponentCatchesUpOnALongFrame) {
	PazaakGame game(firstChoice);
	game.setPaced(true);
	game.setMainDeck(dealing({ 10, 7, 5, 10 }));
	game.start({}, { kPazaakCardPlus1 + 2 });

	game.endTurn();
	game.update(100.0f);
	EXPECT_EQ(game.getState(), PazaakGame::kStatePlayerTurn);
	EXPECT_EQ(game.getTable(PazaakGame::kSideOpponent).points, 7);
}
