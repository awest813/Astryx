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
 *  The ingame map menu.
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_MENU_MAP_H
#define ENGINES_KOTOR_GUI_INGAME_MENU_MAP_H

#include <memory>

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {
namespace KotOR {
class Minimap;
}
}

namespace Engines {

namespace KotORBase {
class Module;
}

namespace KotOR {

class MenuMap : public KotORBase::GUI {
public:
	MenuMap(::Engines::Console *console = 0);
	~MenuMap() override;

	void setModule(KotORBase::Module *module);
	void setReturnStrref(uint32_t id);
	void setReturnQueryStrref(uint32_t id);
	void setReturnEnabled(bool enabled);

	void show() override;

private:
	Common::UString _returnQueryMessage;
	KotORBase::Module *_module { nullptr };
	std::unique_ptr<Minimap> _areaMap;
	int _selectedMapNote { 0 };
	bool _scriptReturnEnabled { true };
	bool _canLeave { true };
	bool _canReturn { true };

	void refreshAreaMap();
	void updateMapNoteLabel();
	void updateLeaveState();

protected:
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_MENU_MAP_H
