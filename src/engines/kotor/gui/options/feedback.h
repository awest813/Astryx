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
 *  The feedback menu.
 */

#ifndef ENGINES_KOTOR_GUI_OPTIONS_FEEDBACK_H
#define ENGINES_KOTOR_GUI_OPTIONS_FEEDBACK_H

#include "src/engines/kotorbase/feedbackoptions.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotOR {

/** The feedback options (optfeedback): a check box list, each option's
 *  description shown while it's hovered. Changes are kept on Back. */
class OptionsFeedbackMenu : public KotORBase::GUI {
public:
	OptionsFeedbackMenu(::Engines::Console *console = 0);
	~OptionsFeedbackMenu();

	void show() override;

protected:
	void callbackActive(Widget &widget) override;
	void callbackRun() override;

private:
	bool _enabled[KotORBase::kFeedbackOptionCount] {};
	int _description { -1 }; ///< The option whose description shows.

	void readConfig();
	void setDefault();
	void adoptChanges();

	void displayOptions();
	void showDescription(int option);
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_OPTIONS_FEEDBACK_H
