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

	const Common::UString lowerName = loadScreenName.toLower();
	Common::UString fillName = lowerName.beginsWith("load_") ? lowerName : ("load_" + lowerName);
	if (!ResMan.hasResource(fillName, Aurora::kResourceImage)) {
		static const struct {
			const char *prefix;
			const char *fallback;
		} kPlanetFallbacks[] = {
			{ "end_",  "load_end_m01aa"  },
			{ "tar_",  "load_tar_m02aa"  },
			{ "dan",   "load_danm13"     },
			{ "ebo_",  "load_ebo_m12aa"  },
			{ "m12",   "load_ebo_m12aa"  },
			{ "tat_",  "load_tat_m17aa"  },
			{ "kas_",  "load_kas_m22aa"  },
			{ "man",   "load_manm26aa"   },
			{ "korr_", "load_korr_m33aa" },
			{ "lev_",  "load_lev_m40aa"  },
			{ "unk_",  "load_unk_m41aa"  },
			{ "sta_",  "load_sta_m45aa"  },
			{ "liv_",  "load_liv_m99aa"  }
		};
		for (size_t i = 0; i < ARRAYSIZE(kPlanetFallbacks); ++i) {
			if (lowerName.beginsWith(kPlanetFallbacks[i].prefix) &&
			    ResMan.hasResource(kPlanetFallbacks[i].fallback, Aurora::kResourceImage)) {
				fillName = kPlanetFallbacks[i].fallback;
				break;
			}
		}
	}
	if (Odyssey::WidgetPanel *panel = getPanel("TGuiPanel")) {
		if (ResMan.hasResource(fillName, Aurora::kResourceImage))
			panel->setFill(fillName);
		else
			panel->setFill("load_default");
	}

	Common::UString hintText;
	try {
		const Aurora::TwoDAFile &hints = TwoDAReg.get2DA("loadscreenhints");
		std::vector<uint32_t> validStrRefs;
		validStrRefs.reserve(hints.getRowCount());
		for (size_t i = 0; i < hints.getRowCount(); ++i) {
			if (hints.getRow(i).empty("gameplayhint"))
				continue;
			const int strRef = hints.getRow(i).getInt("gameplayhint");
			if (strRef > 0)
				validStrRefs.push_back(static_cast<uint32_t>(strRef));
		}
		if (!validStrRefs.empty()) {
			const size_t pick = static_cast<size_t>(RNG.getNext(0, static_cast<int>(validStrRefs.size())));
			hintText = TalkMan.getString(validStrRefs[pick]);
		}
	} catch (...) {
	}
	if (Odyssey::WidgetLabel *hintLabel = getLabel("LBL_HINT"))
		hintLabel->setText(hintText);

	addBackground(KotORBase::kBackgroundTypeLoad);

	_progressBar = getProgressbar("PB_PROGRESS");
	if (_progressBar)
		_progressBar->setCurrentValue(0);
}

} // End of namespace KotOR

} // End of namespace Engines
