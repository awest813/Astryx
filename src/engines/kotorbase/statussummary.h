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
 *  The status summary of KotOR games: what a conversation or script gave
 *  or took (journal entries, credits, experience, alignment, items),
 *  shown once play resumes.
 *
 *  Ported from KotOR.js (engine/rules/statusSummary.ts,
 *  engine/managers/StatusSummaryManager.ts), KotOR I's rows only.
 */

#ifndef ENGINES_KOTORBASE_STATUSSUMMARY_H
#define ENGINES_KOTORBASE_STATUSSUMMARY_H

#include <functional>
#include <vector>

#include "src/common/types.h"
#include "src/common/ustring.h"

namespace Engines {

namespace KotORBase {

/** The panel's rows, top to bottom. */
enum StatusRow {
	kStatusRowJournal      = 0,
	kStatusRowCredits      = 1,
	kStatusRowXP           = 2,
	kStatusRowStealthXP    = 3,
	kStatusRowDarkSide     = 4,
	kStatusRowLightSide    = 5,
	kStatusRowNetShift     = 6,
	kStatusRowItemReceived = 7,
	kStatusRowItemLost     = 8,
	kStatusRowCount
};

/** TLK strings of the rows; <CUSTOM0> is the amount or the item list. */
static const uint32_t kStrRefStatusCreditsReceived = 42437;
static const uint32_t kStrRefStatusCreditsLost     = 42627;
static const uint32_t kStrRefStatusNetChange       = 47933;
static const uint32_t kStrRefStatusXPReceived      = 42438;
static const uint32_t kStrRefStatusStealthXP       = 42439;
static const uint32_t kStrRefStatusNetDarkShift    = 47934;
static const uint32_t kStrRefStatusNetLightShift   = 47935;
static const uint32_t kStrRefStatusItemsReceived   = 42442;

/** guisounds.2da rows played with a journal update or an alignment shift. */
static const int kGUISoundNewQuest      = 13;
static const int kGUISoundQuestComplete = 14;
static const int kGUISoundDarkSide      = 17;
static const int kGUISoundLightSide     = 18;

/** visualeffects.2da: what the player shows after an alignment shift. */
static const int kVisualEffectDarkSide  = 9014;
static const int kVisualEffectLightSide = 9015;

struct StatusSummaryRow {
	StatusRow row { kStatusRowJournal };
	Common::UString text; ///< Empty: the GUI's own text.
};

class StatusSummary {
public:
	/** Seconds play must be free before the summary shows. */
	static constexpr float kShowDelay = 0.25f;

	typedef std::function<Common::UString(uint32_t)> GetString;

	void addJournalEntry();
	/** Credits gained (positive) or lost (negative) by the party. */
	void addCredits(int amount);
	void addXP(int amount);
	void addStealthXP(int amount);
	/** A shift of the player's alignment: positive towards the light side. */
	void addAlignmentShift(int shift);
	void addItemReceived(const Common::UString &name);
	void addItemLost();
	/** A journal update's sound: a new quest step, or the quest completed.
	 *  Like any entry, it can be suppressed. */
	void addQuestSound(bool completed);

	/** SuppressStatusSummaryEntry: ignore the next @p count entries. */
	void suppress(int count);

	/** Is there anything to show or play? */
	bool isPending() const;

	/** The rows with something to report. */
	std::vector<StatusSummaryRow> getRows(const GetString &getString) const;

	/** The guisounds.2da rows to play. */
	std::vector<int> getPendingSounds() const;
	/** The visualeffects.2da row the player shows for the alignment shift,
	 *  -1 if none. */
	int getPendingAlignmentEffect() const;

	/** All has been shown: start over. Suppression carries on. */
	void reset();

	/** Replace <CUSTOM0> in @p text. */
	static Common::UString fillToken(const Common::UString &text, const Common::UString &token);

private:
	bool _pending { false };
	bool _journal { false };
	bool _itemLost { false };
	bool _itemReceived { false }; ///< Also items without a name.
	bool _creditsNet { false }; ///< Credits were both gained and lost.
	bool _newQuestSound { false };
	bool _questCompleteSound { false };

	int _credits { 0 };
	int _xp { 0 };
	int _stealthXP { 0 };
	int _lightShift { 0 };
	int _darkShift { 0 };

	int _suppressed { 0 };

	std::vector<Common::UString> _itemsReceived;

	bool consumeSuppression();
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_STATUSSUMMARY_H
