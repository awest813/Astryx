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
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_STATUSSUMMARY_H
#define ENGINES_KOTOR_GUI_INGAME_STATUSSUMMARY_H

#include <vector>

#include "src/engines/kotorbase/statussummary.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotOR {

/** The statussummary GUI: the rows with something to report, top to
 *  bottom, and an OK button. */
class StatusSummaryMenu : public KotORBase::GUI {
public:
	StatusSummaryMenu(const std::vector<KotORBase::StatusSummaryRow> &rows, Console *console = nullptr);

protected:
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_STATUSSUMMARY_H
