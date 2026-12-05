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
 *  The timing of the end credits in KotOR games.
 *
 *  As KotOR.js has it (engine/games/kotor/menu/MenuCredits.ts): each
 *  section of credits.2da fades in for a second, stays until three
 *  seconds, fades out for a second and stays dark for another before the
 *  next. The last one is not faded: instead, all sections scroll up, one
 *  line each 305 / (list height) seconds, and the credits end once the
 *  scroll and the music have.
 */

#ifndef ENGINES_KOTORBASE_CREDITSSEQUENCE_H
#define ENGINES_KOTORBASE_CREDITSSEQUENCE_H

#include <vector>

#include "src/common/types.h"
#include "src/common/ustring.h"

namespace Aurora {
	class TwoDAFile;
}

namespace Engines {

namespace KotORBase {

/** The strrefs of the credits' sections: credits.2da's Name column. */
std::vector<uint32_t> getCreditsSections(const Aurora::TwoDAFile &credits);

/** The lines that scroll at the end: all sections, a blank line after each,
 *  with eight blank lines before and after. */
std::vector<Common::UString> getCreditsScrollLines(const std::vector<Common::UString> &sections);

class CreditsSequence {
public:
	static constexpr float kFadeTime     = 1.0f; ///< Seconds a section fades in or out.
	static constexpr float kHoldEndTime  = 3.0f; ///< A section is shown until this.
	static constexpr float kNextTime     = 2.0f; ///< After fading out, the next section starts then.
	static constexpr float kScrollFactor = 305.0f; ///< Seconds per line, times the list height.

	enum Mode {
		kModeFade,
		kModeScroll,
		kModeDone
	};

	/** Begin with this many sections, scrolling @p scrollLines lines of which
	 *  @p visibleLines fit into a list @p listHeight high. */
	void start(size_t sections, size_t scrollLines, size_t visibleLines, float listHeight);

	/** Advance by @p delta seconds. @p musicPlaying keeps the finished
	 *  scroll on screen until the music ends. */
	void update(float delta, bool musicPlaying);

	/** End the credits now (a click). */
	void finish();

	Mode getMode() const;
	bool isDone() const;

	/** The section fading in or out. */
	size_t getSection() const;
	/** The opacity of the fading section. */
	float getAlpha() const;
	/** The first line of the scroll that is shown. */
	size_t getScroll() const;
	size_t getMaxScroll() const;

	/** Seconds between two scroll steps. */
	float getScrollInterval() const;

private:
	Mode _mode { kModeDone };

	size_t _sections { 0 };
	size_t _next { 0 };    ///< The next section to show.
	size_t _section { 0 }; ///< The section shown.

	bool _fadingUp { true };
	float _fadeTimer { 0.0f };
	float _alpha { 0.0f };

	size_t _scroll { 0 };
	size_t _maxScroll { 0 };
	float _scrollTimer { 0.0f };
	float _scrollInterval { 0.5f };

	void showNext();
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_CREDITSSEQUENCE_H
