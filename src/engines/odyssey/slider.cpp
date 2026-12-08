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
 *  Slider widget for the Odyssey engine.
 */

#include <SDL_mouse.h>

#include "src/common/util.h"
#include "src/engines/odyssey/slider.h"

namespace Engines {

namespace Odyssey {

WidgetSlider::WidgetSlider(GUI &gui, const Common::UString &tag) : Widget(gui, tag) {
}

void WidgetSlider::setValue(float value) {
	_value = CLIP(value, 0.0f, 1.0f);
}

void WidgetSlider::updateFromCursor(float x) {
	float wx, wy, wz;
	getPosition(wx, wy, wz);
	const float w = getWidth();
	if (w <= 0.0f)
		return;
	_value = CLIP((x - wx) / w, 0.0f, 1.0f);
	setActive(true);
}

void WidgetSlider::mouseDown(uint8_t state, float x, float y) {
	(void)y;
	if (isDisabled())
		return;
	if (state == SDL_BUTTON_LMASK)
		updateFromCursor(x);
}

void WidgetSlider::mouseMove(uint8_t state, float x, float y) {
	(void)y;
	if (isDisabled())
		return;
	if (state & SDL_BUTTON_LMASK)
		updateFromCursor(x);
}

} // End of namespace Odyssey

} // End of namespace Engines
