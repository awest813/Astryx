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
 *  KotOR journal catalog backed by global.jrl when available.
 */

#ifndef ENGINES_KOTORBASE_JOURNAL_H
#define ENGINES_KOTORBASE_JOURNAL_H

#include <map>

#include "src/common/ustring.h"

namespace Engines {

namespace KotORBase {

/** Lookup quest titles and entry text from global.jrl. */
class JournalCatalog {
public:
	static JournalCatalog &get();

	Common::UString getQuestTitle(const Common::UString &questTag) const;
	Common::UString getQuestEntryText(const Common::UString &questTag, uint32_t state) const;
	bool isQuestCompleted(const Common::UString &questTag, uint32_t state) const;

	/** The quest's plot.2da row (its PlotIndex), -1 if none. */
	int getQuestPlotIndex(const Common::UString &questTag) const;
	/** Does the quest's entry for this state have an XP_Percentage? Get it. */
	bool getQuestEntryXPPercentage(const Common::UString &questTag, uint32_t state, float &percentage) const;

private:
	JournalCatalog();

	struct QuestEntry {
		Common::UString text;
		bool end { false };
		bool hasXPPercentage { false };
		float xpPercentage { 0.0f };
	};

	struct QuestInfo {
		Common::UString title;
		int plotIndex { -1 };
		std::map<uint32_t, QuestEntry> entries;
	};

	void load();

	bool _loaded { false };
	std::map<Common::UString, QuestInfo> _quests;
};

/** AddJournalQuestEntry, as KotOR.js has it: does the quest move to this
 *  state? Without @p allowOverrideHigher, only forwards from the current
 *  state (0 for a quest not in the journal). */
bool journalAcceptsState(bool known, uint32_t current, uint32_t state, bool allowOverrideHigher);

/** The XP a quest's journal entry is worth: its plot.2da XP times the
 *  entry's XP_Percentage (a fraction), rounded. */
int getQuestEntryXP(int plotXP, float percentage);

/** GiveDialogPlotXP: a conversation line's PlotIndex XP times its
 *  PlotXPPercentage (a fraction, rounded up to a whole percent), rounded down. */
int getDialogPlotXP(int plotXP, float percentage);

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_JOURNAL_H
