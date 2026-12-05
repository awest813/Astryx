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
 *  The status summary of KotOR games.
 */

#include <string>

#include "src/common/util.h"
#include "src/common/strutil.h"

#include "src/engines/kotorbase/statussummary.h"

namespace Engines {

namespace KotORBase {

bool StatusSummary::consumeSuppression() {
	if (_suppressed <= 0)
		return false;

	_suppressed--;
	return true;
}

void StatusSummary::suppress(int count) {
	_suppressed = MAX(count, 0);
}

void StatusSummary::addJournalEntry() {
	if (consumeSuppression())
		return;

	_journal = true;
	_pending = true;
}

void StatusSummary::addCredits(int amount) {
	if ((amount == 0) || consumeSuppression())
		return;

	// A gain after a loss, or a loss after a gain, is a net change
	if (((_credits > 0) && (amount < 0)) || ((_credits < 0) && (amount > 0)))
		_creditsNet = true;

	_credits += amount;
	_pending = true;
}

void StatusSummary::addXP(int amount) {
	if ((amount == 0) || consumeSuppression())
		return;

	_xp += amount;
	_pending = true;
}

void StatusSummary::addStealthXP(int amount) {
	if ((amount == 0) || consumeSuppression())
		return;

	_stealthXP += amount;
	_pending = true;
}

void StatusSummary::addAlignmentShift(int shift) {
	if ((shift == 0) || consumeSuppression())
		return;

	// Each side's points wrap at a byte, as in the original
	if (shift > 0)
		_lightShift = (_lightShift + shift) & 0xFF;
	else
		_darkShift = (_darkShift - shift) & 0xFF;

	_pending = true;
}

void StatusSummary::addItemReceived(const Common::UString &name) {
	if (consumeSuppression())
		return;

	if (!name.empty())
		_itemsReceived.push_back(name);

	_itemReceived = true;

	_pending = true;
}

void StatusSummary::addItemLost() {
	if (consumeSuppression())
		return;

	_itemLost = true;
	_pending = true;
}

void StatusSummary::addQuestSound(bool completed) {
	if (consumeSuppression())
		return;

	if (completed)
		_questCompleteSound = true;
	else
		_newQuestSound = true;

	_pending = true;
}

bool StatusSummary::isPending() const {
	return _pending;
}

Common::UString StatusSummary::fillToken(const Common::UString &text, const Common::UString &token) {
	static const std::string kToken = "<CUSTOM0>";

	std::string filled = text.c_str();
	for (size_t at = filled.find(kToken); at != std::string::npos; at = filled.find(kToken, at + token.size()))
		filled.replace(at, kToken.size(), token.c_str());

	return Common::UString(filled);
}

std::vector<StatusSummaryRow> StatusSummary::getRows(const GetString &getString) const {
	std::vector<StatusSummaryRow> rows;

	auto add = [&rows](StatusRow row, const Common::UString &text) {
		StatusSummaryRow entry;
		entry.row  = row;
		entry.text = text;
		rows.push_back(entry);
	};

	auto string = [&getString](uint32_t strRef, const Common::UString &token) {
		return fillToken(getString ? getString(strRef) : Common::UString(), token);
	};

	if (_journal)
		add(kStatusRowJournal, "");

	if ((_credits != 0) || _creditsNet) {
		Common::UString text = (_credits >= 0) ?
			string(kStrRefStatusCreditsReceived, Common::composeString(_credits)) :
			string(kStrRefStatusCreditsLost, Common::composeString(-_credits));

		if (_creditsNet)
			text = string(kStrRefStatusNetChange, "") + text;

		add(kStatusRowCredits, text);
	}

	if (_xp != 0)
		add(kStatusRowXP, string(kStrRefStatusXPReceived, Common::composeString(_xp)));
	if (_stealthXP != 0)
		add(kStatusRowStealthXP, string(kStrRefStatusStealthXP, Common::composeString(_stealthXP)));

	if (_darkShift != 0)
		add(kStatusRowDarkSide, "");
	if (_lightShift != 0)
		add(kStatusRowLightSide, "");

	if ((_lightShift != 0) && (_darkShift != 0) && (_lightShift != _darkShift))
		add(kStatusRowNetShift, string((_darkShift < _lightShift) ? kStrRefStatusNetLightShift :
		                                                            kStrRefStatusNetDarkShift, ""));

	if (!_itemsReceived.empty()) {
		Common::UString list;
		for (const Common::UString &name : _itemsReceived)
			list += name + "\n";

		add(kStatusRowItemReceived, string(kStrRefStatusItemsReceived, list));
	} else if (_itemReceived)
		add(kStatusRowItemReceived, ""); // Only nameless items: the GUI's own text

	if (_itemLost)
		add(kStatusRowItemLost, "");

	return rows;
}

std::vector<int> StatusSummary::getPendingSounds() const {
	std::vector<int> sounds;

	if (_newQuestSound)
		sounds.push_back(kGUISoundNewQuest);
	if (_questCompleteSound)
		sounds.push_back(kGUISoundQuestComplete);

	// The larger total of the two picks the alignment sound; none if even
	if (_darkShift > _lightShift)
		sounds.push_back(kGUISoundDarkSide);
	else if (_lightShift > _darkShift)
		sounds.push_back(kGUISoundLightSide);

	return sounds;
}

int StatusSummary::getPendingAlignmentEffect() const {
	if (_darkShift > _lightShift)
		return kVisualEffectDarkSide;
	if (_lightShift > _darkShift)
		return kVisualEffectLightSide;

	return -1;
}

void StatusSummary::reset() {
	_pending      = false;
	_journal      = false;
	_itemLost     = false;
	_itemReceived = false;
	_creditsNet   = false;

	_newQuestSound      = false;
	_questCompleteSound = false;

	_credits    = 0;
	_xp         = 0;
	_stealthXP  = 0;
	_lightShift = 0;
	_darkShift  = 0;

	_itemsReceived.clear();
}

} // End of namespace KotORBase

} // End of namespace Engines
