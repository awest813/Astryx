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
 *
 *  As KotOR.js (engine/games/kotor/menu/MenuFeedback.ts): each option's
 *  label and description from the TLK, and its default. They're saved
 *  in the config.
 */

#ifndef ENGINES_KOTORBASE_FEEDBACKOPTIONS_H
#define ENGINES_KOTORBASE_FEEDBACKOPTIONS_H

#include <vector>

#include "src/common/types.h"

namespace Engines {

namespace KotORBase {

enum FeedbackOptionID {
	kFeedbackHideUnequippable = 0,
	kFeedbackTutorialPopups,
	kFeedbackSubtitles,
	kFeedbackMiniMap,
	kFeedbackFloatingNumbers,
	kFeedbackStatusSummary,
	kFeedbackHideInGameGUI,
	kFeedbackSmallFonts,
	kFeedbackToolTips,
	kFeedbackOptionCount
};

struct FeedbackOption {
	FeedbackOptionID id;
	uint32_t label;        ///< TLK string of the option's name.
	uint32_t description;  ///< TLK string shown while it's hovered.
	const char *configKey;
	bool defaultOn;
};

/** The options, in the menu's order. */
const std::vector<FeedbackOption> &getFeedbackOptions();

/** Is the option on? The config's value, or the default. */
bool isFeedbackEnabled(FeedbackOptionID id);
void setFeedbackEnabled(FeedbackOptionID id, bool enabled);

/** Is the speaker's line written out in a conversation? With Subtitles off,
 *  not if it's heard. (KotOR.js hides every line; an unvoiced one stays
 *  here, or there'd be nothing to read.) */
bool showsSpeakerLine(bool subtitles, bool voiced);

/** Register the defaults in the config's default realm. */
void registerFeedbackDefaults();

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_FEEDBACKOPTIONS_H
