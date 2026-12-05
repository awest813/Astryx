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
 */

#include <cmath>
#include <string>

#include "src/common/util.h"
#include "src/common/strutil.h"

#include "src/aurora/types.h"
#include "src/aurora/2dafile.h"

#include "src/engines/kotorbase/creditssequence.h"

namespace Engines {

namespace KotORBase {

/** Blank lines before and after the scrolling credits. */
static const size_t kScrollPadding = 8;

std::vector<uint32_t> getCreditsSections(const Aurora::TwoDAFile &credits) {
	std::vector<uint32_t> sections;

	const size_t column = credits.headerToColumn("name");
	if (column == static_cast<size_t>(Aurora::kFieldIDInvalid))
		return sections;

	for (size_t i = 0; i < credits.getRowCount(); i++) {
		const int32_t strRef = credits.getRow(i).getInt(column);
		if (strRef > 0)
			sections.push_back(static_cast<uint32_t>(strRef));
	}

	return sections;
}

std::vector<Common::UString> getCreditsScrollLines(const std::vector<Common::UString> &sections) {
	std::vector<Common::UString> lines(kScrollPadding, " ");

	for (const Common::UString &section : sections) {
		if (section.empty())
			continue;

		// One line each, without the carriage returns of CR/LF
		std::string text = section.c_str();
		size_t start = 0;
		while (start <= text.size()) {
			size_t end = text.find('\n', start);
			if (end == std::string::npos)
				end = text.size();

			Common::UString line(text.substr(start, end - start));
			line.trimRight();
			lines.push_back(line.empty() ? Common::UString(" ") : line);

			start = end + 1;
		}

		lines.push_back(" ");
	}

	lines.insert(lines.end(), kScrollPadding, " ");
	return lines;
}

void CreditsSequence::start(size_t sections, size_t scrollLines, size_t visibleLines, float listHeight) {
	_sections = sections;
	_next = 0;
	_section = 0;

	_fadingUp = true;
	_fadeTimer = 0.0f;
	_alpha = 0.0f;

	_scroll = 0;
	_maxScroll = (scrollLines > visibleLines) ? (scrollLines - visibleLines) : 0;
	_scrollTimer = 0.0f;
	_scrollInterval = kScrollFactor / MAX(listHeight, 1.0f);

	if (sections == 0) {
		_mode = kModeDone;
		return;
	}

	// With a single section, there's nothing to fade
	if (sections < 2) {
		_mode = kModeScroll;
		_alpha = 1.0f;
		return;
	}

	_mode = kModeFade;
	showNext();
}

void CreditsSequence::showNext() {
	if (_next + 1 >= _sections) {
		_mode = kModeScroll;
		_alpha = 1.0f;
		_scroll = 0;
		_scrollTimer = 0.0f;
		_next = _sections;
		return;
	}

	_section = _next++;
	_alpha = 0.0f;
}

void CreditsSequence::update(float delta, bool musicPlaying) {
	if (_mode == kModeFade) {
		_fadeTimer += delta;

		if (_fadeTimer < kFadeTime) {
			_alpha = _fadingUp ? _fadeTimer : (1.0f - _fadeTimer);
			return;
		}

		if (_fadingUp) {
			_alpha = 1.0f;
			if (_fadeTimer >= kHoldEndTime) {
				_fadeTimer = std::fmod(_fadeTimer, kHoldEndTime);
				_fadingUp = false;
			}
			return;
		}

		_alpha = 0.0f;
		if (_fadeTimer >= kNextTime) {
			_fadeTimer = std::fmod(_fadeTimer - kNextTime, kNextTime);
			_fadingUp = true;
			showNext();
		}

		return;
	}

	if (_mode == kModeScroll) {
		if (_scroll >= _maxScroll) {
			if (!musicPlaying)
				_mode = kModeDone;
			return;
		}

		_scrollTimer += delta;
		while ((_scrollTimer >= _scrollInterval) && (_scroll < _maxScroll)) {
			_scrollTimer -= _scrollInterval;
			_scroll++;
		}
	}
}

void CreditsSequence::finish() {
	_mode = kModeDone;
}

CreditsSequence::Mode CreditsSequence::getMode() const {
	return _mode;
}

bool CreditsSequence::isDone() const {
	return _mode == kModeDone;
}

size_t CreditsSequence::getSection() const {
	return _section;
}

float CreditsSequence::getAlpha() const {
	return _alpha;
}

size_t CreditsSequence::getScroll() const {
	return _scroll;
}

size_t CreditsSequence::getMaxScroll() const {
	return _maxScroll;
}

float CreditsSequence::getScrollInterval() const {
	return _scrollInterval;
}

} // End of namespace KotORBase

} // End of namespace Engines
