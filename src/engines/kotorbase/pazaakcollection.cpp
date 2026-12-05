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

#include <algorithm>

#include "src/common/strutil.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"

#include "src/engines/kotorbase/pazaakcollection.h"

namespace Engines {

namespace KotORBase {

/** PT_PAZAAKCARDS has one entry per card, and a 19th, a byte, always 0. */
static const int kSavedCardEntries = kPazaakCardCount + 1;

static bool isValidCard(int card) {
	return (card >= 0) && (card < kPazaakCardCount);
}

Common::UString pazaakCardName(int card) {
	if (!isValidCard(card))
		return "";

	const int value = (card % 6) + 1;
	if (isPazaakPlusMinusCard(card))
		return "+/-" + Common::composeString(value);

	return ((card < kPazaakCardMinus1) ? "+" : "-") + Common::composeString(value);
}

uint32_t stepPazaakWager(uint32_t wager, int step, uint32_t maxWager) {
	if (maxWager == 0)
		return 0;

	int64_t next = static_cast<int64_t>(wager) + step;
	if (next < 1)
		next = 1;
	if (next > maxWager)
		next = maxWager;

	return static_cast<uint32_t>(next);
}

PazaakCollection::PazaakCollection() {
	reset();
}

void PazaakCollection::reset() {
	for (int i = 0; i < kPazaakCardCount; i++)
		_counts[i] = (i < 5) ? 2 : 0;

	for (int i = 0; i < kSideDeckSize; i++)
		_sideDeck[i] = kPazaakCardInvalid;
}

int PazaakCollection::getCount(int card) const {
	return isValidCard(card) ? _counts[card] : 0;
}

void PazaakCollection::addCards(int card, int count) {
	if (isValidCard(card))
		_counts[card] = std::max(_counts[card] + count, 0);
}

int PazaakCollection::getSideDeckCard(size_t slot) const {
	return (slot < kSideDeckSize) ? _sideDeck[slot] : kPazaakCardInvalid;
}

bool PazaakCollection::addToSideDeck(int card) {
	if (getCount(card) <= 0)
		return false;

	for (int i = 0; i < kSideDeckSize; i++) {
		if (_sideDeck[i] != kPazaakCardInvalid)
			continue;

		_sideDeck[i] = card;
		_counts[card]--;
		return true;
	}

	return false;
}

void PazaakCollection::removeFromSideDeck(size_t slot) {
	if (slot >= kSideDeckSize)
		return;

	addCards(_sideDeck[slot], 1);
	_sideDeck[slot] = kPazaakCardInvalid;
}

void PazaakCollection::clearSideDeck() {
	for (size_t i = 0; i < kSideDeckSize; i++)
		removeFromSideDeck(i);
}

bool PazaakCollection::isSideDeckComplete() const {
	for (int i = 0; i < kSideDeckSize; i++)
		if (!isValidCard(_sideDeck[i]))
			return false;

	return true;
}

std::vector<int> PazaakCollection::getSideDeck() const {
	std::vector<int> deck;
	for (int i = 0; i < kSideDeckSize; i++)
		if (isValidCard(_sideDeck[i]))
			deck.push_back(_sideDeck[i]);

	return deck;
}

void PazaakCollection::save(Aurora::GFF3WriterStruct &partyTable) const {
	Aurora::GFF3WriterListPtr cards = partyTable.addList("PT_PAZAAKCARDS");
	for (int i = 0; i < kSavedCardEntries; i++) {
		Aurora::GFF3WriterStructPtr entry = cards->addStruct();
		if (i < kPazaakCardCount)
			entry->addSint32("PT_PAZAAKCOUNT", _counts[i]);
		else
			entry->addByte("PT_PAZAAKCOUNT", 0);
	}

	Aurora::GFF3WriterListPtr side = partyTable.addList("PT_PAZSIDELIST");
	for (int i = 0; i < kSideDeckSize; i++)
		side->addStruct()->addSint32("PT_PAZSIDECARD", _sideDeck[i]);
}

void PazaakCollection::load(const Aurora::GFF3Struct &partyTable) {
	reset();

	if (partyTable.hasField("PT_PAZAAKCARDS")) {
		int i = 0;
		for (const Aurora::GFF3Struct *entry : partyTable.getList("PT_PAZAAKCARDS")) {
			if (i >= kPazaakCardCount)
				break;

			_counts[i++] = entry ? std::max<int>(entry->getSint("PT_PAZAAKCOUNT", 0), 0) : 0;
		}
	}

	if (partyTable.hasField("PT_PAZSIDELIST")) {
		int i = 0;
		for (const Aurora::GFF3Struct *entry : partyTable.getList("PT_PAZSIDELIST")) {
			if (i >= kSideDeckSize)
				break;

			const int card = entry ? static_cast<int>(entry->getSint("PT_PAZSIDECARD", kPazaakCardInvalid))
			                       : kPazaakCardInvalid;
			_sideDeck[i++] = isValidCard(card) ? card : kPazaakCardInvalid;
		}
	}
}

} // End of namespace KotORBase

} // End of namespace Engines
