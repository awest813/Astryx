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
 *  KotOR's Feedback options (optfeedback): what the player is told, and how.
 */

#include "src/common/configman.h"

#include "src/engines/kotorbase/feedbackoptions.h"

namespace Engines {

namespace KotORBase {

const std::vector<FeedbackOption> &getFeedbackOptions() {
	static const std::vector<FeedbackOption> kOptions = {
		{ kFeedbackHideUnequippable, 42279, 42286, "hideunequippable", false },
		{ kFeedbackTutorialPopups  , 42280, 42287, "tutorialpopups"  , true  },
		{ kFeedbackSubtitles       , 42281, 42288, "subtitles"       , true  },
		{ kFeedbackMiniMap         , 42283, 42289, "minimap"         , true  },
		{ kFeedbackFloatingNumbers , 42285, 42291, "floatingnumbers" , true  },
		{ kFeedbackStatusSummary   , 42450, 42451, "statussummary"   , true  },
		{ kFeedbackHideInGameGUI   , 49061, 49065, "hideingamegui"   , false },
		{ kFeedbackSmallFonts      , 49062, 49066, "smallfonts"      , false },
		{ kFeedbackToolTips        , 49115, 49114, "tooltips"        , true  }
	};

	return kOptions;
}

static const FeedbackOption *findFeedbackOption(FeedbackOptionID id) {
	for (const FeedbackOption &option : getFeedbackOptions())
		if (option.id == id)
			return &option;

	return nullptr;
}

bool isFeedbackEnabled(FeedbackOptionID id) {
	const FeedbackOption *option = findFeedbackOption(id);
	if (!option)
		return false;

	return ConfigMan.getBool(option->configKey, option->defaultOn);
}

void setFeedbackEnabled(FeedbackOptionID id, bool enabled) {
	const FeedbackOption *option = findFeedbackOption(id);
	if (option)
		ConfigMan.setBool(option->configKey, enabled, true);
}

bool showsSpeakerLine(bool subtitles, bool voiced) {
	return subtitles || !voiced;
}

void registerFeedbackDefaults() {
	for (const FeedbackOption &option : getFeedbackOptions())
		ConfigMan.setBool(Common::kConfigRealmDefault, option.configKey, option.defaultOn);
}

} // End of namespace KotORBase

} // End of namespace Engines
