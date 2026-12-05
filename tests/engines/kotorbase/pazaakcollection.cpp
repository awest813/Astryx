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
 *  Unit tests for the pazaak cards a KotOR player owns.
 */

#include <cstring>

#include "gtest/gtest.h"

#include "src/common/memreadstream.h"
#include "src/common/memwritestream.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"

#include "src/engines/kotorbase/pazaakcollection.h"

using namespace Engines::KotORBase;

static Aurora::GFF3File roundTrip(Aurora::GFF3Writer &writer) {
	Common::MemoryWriteStreamDynamic out(true);
	writer.write(out);

	const size_t size = out.size();
	byte *copy = new byte[size];
	std::memcpy(copy, out.getData(), size);
	return Aurora::GFF3File(new Common::MemoryReadStream(copy, size, true));
}

TEST(KotORPazaakCollection, NewGameCards) {
	PazaakCollection cards;
	for (int i = 0; i < kPazaakCardCount; i++)
		EXPECT_EQ(cards.getCount(i), (i < 5) ? 2 : 0) << i;

	for (int i = 0; i < PazaakCollection::kSideDeckSize; i++)
		EXPECT_EQ(cards.getSideDeckCard(i), kPazaakCardInvalid);

	EXPECT_FALSE(cards.isSideDeckComplete());
	EXPECT_TRUE(cards.getSideDeck().empty());
}

TEST(KotORPazaakCollection, BuildSideDeck) {
	PazaakCollection cards;

	EXPECT_FALSE(cards.addToSideDeck(kPazaakCardMinus1)); // Not owned

	for (int card = 0; card < 5; card++) {
		EXPECT_TRUE(cards.addToSideDeck(card));
		EXPECT_TRUE(cards.addToSideDeck(card));
		EXPECT_FALSE(cards.addToSideDeck(card)) << card; // None left
		EXPECT_EQ(cards.getCount(card), 0);
	}

	EXPECT_TRUE(cards.isSideDeckComplete());
	EXPECT_EQ(cards.getSideDeck().size(), 10u);
	EXPECT_EQ(cards.getSideDeckCard(2), 1);

	// A full deck takes no more.
	cards.addCards(kPazaakCardPlusMinus1 + 2, 1);
	EXPECT_FALSE(cards.addToSideDeck(kPazaakCardPlusMinus1 + 2));

	// Taking a card out frees its slot, which the next card fills.
	cards.removeFromSideDeck(2);
	EXPECT_EQ(cards.getCount(1), 1);
	EXPECT_FALSE(cards.isSideDeckComplete());
	EXPECT_TRUE(cards.addToSideDeck(kPazaakCardPlusMinus1 + 2));
	EXPECT_EQ(cards.getSideDeckCard(2), kPazaakCardPlusMinus1 + 2);

	cards.clearSideDeck();
	EXPECT_TRUE(cards.getSideDeck().empty());
	EXPECT_EQ(cards.getCount(0), 2);
	EXPECT_EQ(cards.getCount(kPazaakCardPlusMinus1 + 2), 1);
}

TEST(KotORPazaakCollection, SaveAndLoad) {
	PazaakCollection cards;
	cards.addCards(kPazaakCardMinus1 + 3, 4);
	cards.addToSideDeck(0);
	cards.addToSideDeck(kPazaakCardMinus1 + 3);

	Aurora::GFF3Writer writer(MKTAG('P', 'T', 'A', 'B'));
	cards.save(*writer.getTopLevel());
	Aurora::GFF3File gff = roundTrip(writer);

	const Aurora::GFF3Struct &root = gff.getTopLevel();
	EXPECT_EQ(root.getList("PT_PAZAAKCARDS").size(), 19u);
	EXPECT_EQ(root.getList("PT_PAZSIDELIST").size(), 10u);

	PazaakCollection loaded;
	loaded.addCards(kPazaakCardPlusMinus1, 3); // Replaced by the save's
	loaded.load(root);

	for (int i = 0; i < kPazaakCardCount; i++)
		EXPECT_EQ(loaded.getCount(i), cards.getCount(i)) << i;
	for (int i = 0; i < PazaakCollection::kSideDeckSize; i++)
		EXPECT_EQ(loaded.getSideDeckCard(i), cards.getSideDeckCard(i)) << i;
}

TEST(KotORPazaakCollection, LoadWithoutCardsIsANewGame) {
	Aurora::GFF3Writer writer(MKTAG('P', 'T', 'A', 'B'));
	writer.getTopLevel()->addUint32("PT_GOLD", 5);
	Aurora::GFF3File gff = roundTrip(writer);

	PazaakCollection cards;
	cards.addCards(kPazaakCardPlusMinus1, 3);
	cards.load(gff.getTopLevel());
	EXPECT_EQ(cards.getCount(kPazaakCardPlusMinus1), 0);
	EXPECT_EQ(cards.getCount(0), 2);
}

TEST(KotORPazaakCollection, CardNames) {
	EXPECT_STREQ(pazaakCardName(0).c_str(), "+1");
	EXPECT_STREQ(pazaakCardName(5).c_str(), "+6");
	EXPECT_STREQ(pazaakCardName(kPazaakCardMinus1 + 1).c_str(), "-2");
	EXPECT_STREQ(pazaakCardName(kPazaakCardPlusMinus1 + 3).c_str(), "+/-4");
	EXPECT_STREQ(pazaakCardName(kPazaakCardInvalid).c_str(), "");
}

TEST(KotORPazaakCollection, WagerSteps) {
	EXPECT_EQ(stepPazaakWager(100, 1, 100), 100u);
	EXPECT_EQ(stepPazaakWager(100, -1, 100), 99u);
	EXPECT_EQ(stepPazaakWager(1, -1, 100), 1u);
	EXPECT_EQ(stepPazaakWager(500, 0, 100), 100u);
	EXPECT_EQ(stepPazaakWager(5, -1, 0), 0u);
}
