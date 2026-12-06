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
 *  A list box row that is a check box, as in KotOR's optfeedback.
 */

#include "src/aurora/gff3file.h"

#include "src/graphics/aurora/guiquad.h"
#include "src/graphics/aurora/text.h"
#include "src/graphics/aurora/texture.h"
#include "src/graphics/aurora/textureman.h"

#include "src/engines/odyssey/checkboxitem.h"

namespace Engines {

namespace Odyssey {

static const char * const kCheckedPrefix   = "[x] ";
static const char * const kUncheckedPrefix = "[ ] ";

WidgetCheckBoxItem::WidgetCheckBoxItem(GUI &gui, const Common::UString &tag, WidgetListBox *parentList) :
		WidgetProtoItem(gui, tag, parentList) {
}

Common::UString WidgetCheckBoxItem::makeContents(const Common::UString &text, bool checked) {
	return Common::UString(checked ? kCheckedPrefix : kUncheckedPrefix) + text;
}

bool WidgetCheckBoxItem::parseContents(const Common::UString &contents, Common::UString &text) {
	const bool checked = contents.beginsWith(kCheckedPrefix);
	if (checked || contents.beginsWith(kUncheckedPrefix))
		text = contents.substr(contents.getPosition(4), contents.end());
	else
		text = contents;

	return checked;
}

static Common::UString getFill(const Aurora::GFF3Struct &gff, const char *field) {
	if (!gff.hasField(field))
		return "";

	return gff.getStruct(field).getString("FILL");
}

void WidgetCheckBoxItem::load(const Aurora::GFF3Struct &gff) {
	WidgetProtoItem::load(gff);

	// As Odyssey::WidgetCheckBox: the box's textures, the box square at the
	// left of the row and the text right of it.
	_unselected            = getFill(gff, "BORDER");
	_selected              = getFill(gff, "SELECTED");
	_unselectedHighlighted = getFill(gff, "HILIGHT");
	_selectedHighlighted   = getFill(gff, "HILIGHTSELECTED");

	_hasBox = !_selected.empty() && !_unselected.empty() && _quad;
	if (!_hasBox)
		return;

	const float squareLength = _quad->getHeight();

	try {
		Graphics::Aurora::TextureHandle texture = TextureMan.get(_unselected);
		const float boxHeight = texture.getTexture().getHeight() * 0.625f;
		const float boxWidth  = texture.getTexture().getWidth()  * 0.625f;

		_boxOffset = (squareLength - boxHeight) / 2;
		_quad->setHeight(boxHeight);
		_quad->setWidth(boxWidth);
	} catch (...) {
		_boxOffset = 0.0f;
		_quad->setHeight(squareLength);
		_quad->setWidth(squareLength);
	}

	if (_text) {
		float x, y, z;
		_text->getPosition(x, y, z);
		_text->setPosition(x + squareLength, y, z);
		_text->setSize(_text->getWidth() - squareLength, _text->getHeight());
	}

	float x, y, z;
	getPosition(x, y, z);
	setPosition(x, y, z);
}

void WidgetCheckBoxItem::setPosition(float x, float y, float z) {
	WidgetProtoItem::setPosition(x, y, z);

	if (_hasBox && _quad)
		_quad->setPosition(x + _boxOffset, y + _boxOffset, z);
}

void WidgetCheckBoxItem::setContents(const Common::UString &contents) {
	if (!_hasBox) {
		WidgetProtoItem::setContents(contents);
		return;
	}

	Common::UString text;
	const bool checked = parseContents(contents, text);

	WidgetProtoItem::setContents(text);
	setState(checked);
}

bool WidgetCheckBoxItem::getState() const {
	return _state;
}

void WidgetCheckBoxItem::setState(bool state) {
	_state = state;

	if (!_hasBox)
		return;

	setFill(_state ? _selected : _unselected);

	const Common::UString &highlight = _state ? _selectedHighlighted : _unselectedHighlighted;
	if (!highlight.empty())
		setHighlight(highlight);
}

} // End of namespace Odyssey

} // End of namespace Engines
