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
 *  The status summary panel of Star Wars: Knights of the Old Republic.
 *
 *  Widget names as in KotOR.js (MenuStatusSummary.ts).
 */

#include <algorithm>

#include "src/engines/odyssey/widget.h"
#include "src/engines/odyssey/panel.h"

#include "src/engines/kotor/gui/ingame/statussummary.h"

namespace Engines {

namespace KotOR {

/** Icon and text of each row, in KotORBase::StatusRow order. */
static const char * const kRowWidgets[KotORBase::kStatusRowCount][2] = {
	{ "LBL_JOURNAL"  , "LBL_JOURNAL_DESC"   },
	{ "LBL_CREDITS"  , "LBL_CREDITS_DESC"   },
	{ "LBL_XP"       , "LBL_XP_DESC"        },
	{ "LBL_STEALTH"  , "LBL_STEALTH_DESC"   },
	{ "LBL_DARKSIDE" , "LBL_DARKSIDE_DESC"  },
	{ "LBL_LIGHTSIDE", "LBL_LIGHTSIDE_DESC" },
	{ "LBL_NETSHIFT" , "LBL_NETSHIFT_DESC"  },
	{ "LBL_RECEIVED" , "LBL_RECEIVED_DESC"  },
	{ "LBL_LOST"     , "LBL_LOST_DESC"      }
};

StatusSummaryMenu::StatusSummaryMenu(const std::vector<KotORBase::StatusSummaryRow> &rows, Console *console) :
		KotORBase::GUI(console) {

	load("statussummary");

	if (Odyssey::WidgetPanel *panel = getPanel("TGuiPanel"))
		panel->setPosition(-panel->getWidth() / 2.0f, -panel->getHeight() / 2.0f, 0.0f);

	// Where the layout's rows are, top first
	struct Slot {
		float iconX, iconY, descX, descY;
	};

	std::vector<Slot> slots;
	for (const auto &row : kRowWidgets) {
		Odyssey::Widget *icon = dynamic_cast<Odyssey::Widget *>(getWidget(row[0]));
		Odyssey::Widget *desc = dynamic_cast<Odyssey::Widget *>(getWidget(row[1]));
		if (!icon || !desc)
			continue;

		Slot slot;
		float z;
		icon->getPosition(slot.iconX, slot.iconY, z);
		desc->getPosition(slot.descX, slot.descY, z);
		slots.push_back(slot);
	}

	std::sort(slots.begin(), slots.end(), [](const Slot &a, const Slot &b) { return a.iconY > b.iconY; });

	// Hide the rows with nothing to report; stack the others from the top
	std::vector<bool> shown(KotORBase::kStatusRowCount, false);
	for (const KotORBase::StatusSummaryRow &row : rows)
		shown[row.row] = true;

	size_t next = 0;
	for (size_t i = 0; i < KotORBase::kStatusRowCount; i++) {
		Odyssey::Widget *icon = dynamic_cast<Odyssey::Widget *>(getWidget(kRowWidgets[i][0]));
		Odyssey::Widget *desc = dynamic_cast<Odyssey::Widget *>(getWidget(kRowWidgets[i][1]));
		if (!icon || !desc)
			continue;

		if (!shown[i]) {
			icon->setInvisible(true);
			desc->setInvisible(true);
			continue;
		}

		for (const KotORBase::StatusSummaryRow &row : rows)
			if ((static_cast<size_t>(row.row) == i) && !row.text.empty())
				desc->setText(row.text);

		if (next < slots.size()) {
			float x, y, z;
			icon->getPosition(x, y, z);
			icon->setPosition(slots[next].iconX, slots[next].iconY, z);
			desc->getPosition(x, y, z);
			desc->setPosition(slots[next].descX, slots[next].descY, z);
			next++;
		}
	}
}

void StatusSummaryMenu::callbackActive(Widget &widget) {
	if (widget.getTag() == "BTN_OK")
		_returnCode = 1;
}

void StatusSummaryMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if ((type == Events::kEventKeyDown) &&
	    ((key == Events::kKeyReturn) || (key == Events::kKeyEscape) || (key == Events::kKeySpace)))
		_returnCode = 1;
}

} // End of namespace KotOR

} // End of namespace Engines
