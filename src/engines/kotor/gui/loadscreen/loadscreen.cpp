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
 *  The loading screen gui
 */

#include "src/common/random.h"

#include "src/aurora/2dareg.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/resman.h"
#include "src/aurora/talkman.h"

#include "src/engines/odyssey/panel.h"
#include "src/engines/odyssey/progressbar.h"
#include "src/engines/odyssey/label.h"

#include "src/engines/kotor/gui/loadscreen/loadscreen.h"

namespace Engines {

namespace KotOR {

LoadScreen::LoadScreen(const Common::UString &loadScreenName, Console *console) :
		KotORBase::LoadScreen(loadScreenName, console) {

	load("loadscreen");

	const Common::UString fillName = "load_" + loadScreenName;
	if (ResMan.hasResource(fillName, Aurora::kResourceImage))
		getPanel("TGuiPanel")->setFill(fillName);
	else
		getPanel("TGuiPanel")->setFill("load_default");

	Common::UString hintText;
	try {
		const Aurora::TwoDAFile &hints = TwoDAReg.get2DA("loadscreenhints");
		if (hints.getRowCount() > 0) {
			const size_t row = static_cast<size_t>(RNG.getNext(0, static_cast<int>(hints.getRowCount())));
			const int strRef = hints.getRow(row).getInt("gameplayhint");
			if (strRef >= 0)
				hintText = TalkMan.getString(static_cast<uint32_t>(strRef));
		}
	} catch (...) {
	}
	if (Odyssey::WidgetLabel *hintLabel = getLabel("LBL_HINT"))
		hintLabel->setText(hintText);

	addBackground(KotORBase::kBackgroundTypeLoad);

	_progressBar = getProgressbar("PB_PROGRESS");
	_progressBar->setCurrentValue(0);
}

} // End of namespace KotOR

} // End of namespace Engines
