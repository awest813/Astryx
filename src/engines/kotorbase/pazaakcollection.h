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
 *  The pazaak side cards a KotOR player owns, and the side deck built from them.
 */

#ifndef ENGINES_KOTORBASE_PAZAAKCOLLECTION_H
#define ENGINES_KOTORBASE_PAZAAKCOLLECTION_H

#include <vector>

#include "src/common/ustring.h"

#include "src/aurora/types.h"

#include "src/engines/kotorbase/pazaak.h"

namespace Aurora {
	class GFF3WriterStruct;
}

namespace Engines {

namespace KotORBase {

/** baseitems.2da: pazaak side cards (as KotOR.js identifies them). */
static const int kBaseItemPazaakCard = 86;

/** How a side card is labelled: "+3", "-2", "+/-4". */
Common::UString pazaakCardName(int card);

/** The wager after a BTN_LESS / BTN_MORE step: within [1, max], or 0
 *  without a wager. */
uint32_t stepPazaakWager(uint32_t wager, int step, uint32_t maxWager);

/** The cards of the party table (KotOR.js PazaakManager): how many of each
 *  card the player has besides those in the side deck, and the ten-card side
 *  deck. Saved as PT_PAZAAKCARDS / PT_PAZSIDELIST. */
class PazaakCollection {
public:
	static const int kSideDeckSize = 10;

	/** A new game's cards: two each of +1 to +5, an empty side deck. */
	PazaakCollection();

	void reset();

	/** Cards owned and not in the side deck. */
	int getCount(int card) const;
	void addCards(int card, int count = 1);

	/** The card in a side deck slot, kPazaakCardInvalid if empty. */
	int getSideDeckCard(size_t slot) const;
	/** Move one card into the first empty slot. False if there is none, or
	 *  no such card is left. */
	bool addToSideDeck(int card);
	/** Put the card of this slot back with the others. */
	void removeFromSideDeck(size_t slot);
	void clearSideDeck();

	bool isSideDeckComplete() const;
	/** The cards in the side deck. */
	std::vector<int> getSideDeck() const;

	void save(Aurora::GFF3WriterStruct &partyTable) const;
	/** Read the party table's cards; fields it lacks keep a new game's. */
	void load(const Aurora::GFF3Struct &partyTable);

private:
	int _counts[kPazaakCardCount];
	int _sideDeck[kSideDeckSize];
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_PAZAAKCOLLECTION_H
