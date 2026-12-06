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

#ifndef ENGINES_ODYSSEY_CHECKBOXITEM_H
#define ENGINES_ODYSSEY_CHECKBOXITEM_H

#include "src/engines/odyssey/protoitem.h"

namespace Engines {

namespace Odyssey {

/** A check box row. The list box holds only text, so the row's contents
 *  carry its state: makeContents() builds them. Without check box
 *  textures in the proto item, the state shows as text ("[x] ..."). */
class WidgetCheckBoxItem : public WidgetProtoItem {
public:
	WidgetCheckBoxItem(GUI &gui, const Common::UString &tag, WidgetListBox *parentList = 0);

	void load(const Aurora::GFF3Struct &gff) override;

	void setContents(const Common::UString &contents) override;
	void setPosition(float x, float y, float z) override;

	bool getState() const;

	/** A row's contents: its text, checked or not. */
	static Common::UString makeContents(const Common::UString &text, bool checked);
	/** Split a row's contents; returns the state. */
	static bool parseContents(const Common::UString &contents, Common::UString &text);

private:
	Common::UString _selected;
	Common::UString _unselected;
	Common::UString _selectedHighlighted;
	Common::UString _unselectedHighlighted;

	bool _hasBox { false };
	float _boxOffset { 0.0f }; ///< The box, centred in the row's square.

	bool _state { false };

	void setState(bool state);
};

} // End of namespace Odyssey

} // End of namespace Engines

#endif // ENGINES_ODYSSEY_CHECKBOXITEM_H
