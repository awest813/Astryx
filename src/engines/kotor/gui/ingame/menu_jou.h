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
 *  The ingame journal menu.
 */

#ifndef ENGINES_KOTOR_GUI_INGAME_MENU_JOU_H
#define ENGINES_KOTOR_GUI_INGAME_MENU_JOU_H

#include <vector>

#include "src/common/ustring.h"

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotOR {

class MenuJournal : public KotORBase::GUI {
public:
	MenuJournal(::Engines::Console *console = 0);
	
	void setModule(KotORBase::Module *module);

	void show();

protected:
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;

private:
	void fillJournal();
	void showQuestDescription(int index);
	void setQuestPortrait(const Common::UString &portrait);

	enum Category {
		kCategoryActive,
		kCategoryCompleted
	};

	Category _category;

	KotORBase::Module *_module { nullptr };
	std::vector<Common::UString> _questTags;
	std::vector<Common::UString> _worldTags;
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_MENU_JOU_H
