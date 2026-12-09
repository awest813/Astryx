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
 *  The movies menu.
 */

#include "src/common/configman.h"
#include "src/common/filelist.h"
#include "src/common/filepath.h"

#include "src/engines/aurora/util.h"
#include "src/engines/aurora/widget.h"

#include "src/engines/odyssey/listbox.h"

#include "src/engines/kotor/gui/main/movies.h"

namespace Engines {

namespace KotOR {

MoviesMenu::MoviesMenu(::Engines::Console *console) : KotORBase::GUI(console) {
	load("titlemovie");

	addBackground(KotORBase::kBackgroundTypeMenu);

	populateMovies();
}

MoviesMenu::~MoviesMenu() {
}

void MoviesMenu::populateMovies() {
	Odyssey::WidgetListBox *lbMovies = getListBox("LB_MOVIES");
	if (!lbMovies)
		return;

	lbMovies->setItemSelectionEnabled(true);
	lbMovies->setHideScrollbar(false);
	lbMovies->setPadding(3);
	lbMovies->setItemBorderColor(0.0f, 0.667969f, 0.988281f, 1.0f);
	lbMovies->setSoundSelectItem("gui_actscroll");
	lbMovies->createItemWidgets(8);
	lbMovies->removeAllItems();
	_movies.clear();

	Common::FileList files;
	const Common::UString moviesDir = Common::FilePath::normalize(ConfigMan.getString("path") + "/movies");
	files.addDirectory(moviesDir);
	files.sort(true);

	for (Common::FileList::const_iterator it = files.begin(); it != files.end(); ++it) {
		const Common::UString ext = Common::FilePath::getExtension(*it).toLower();
		if (ext != ".bik" && ext != ".mve" && ext != ".wmv")
			continue;

		const Common::UString stem = Common::FilePath::getStem(*it);
		if (stem.empty())
			continue;

		_movies.push_back(stem);
		lbMovies->addItem(stem);
	}

	lbMovies->refreshItemWidgets();
}

void MoviesMenu::playSelectedMovie() {
	Odyssey::WidgetListBox *lbMovies = getListBox("LB_MOVIES");
	if (!lbMovies)
		return;

	const int idx = lbMovies->getSelectedIndex();
	if (idx < 0 || static_cast<size_t>(idx) >= _movies.size())
		return;

	hide();
	try {
		playVideo(_movies[idx]);
	} catch (...) {
	}
	show();
}

void MoviesMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();
	if (tag == "BTN_BACK") {
		_returnCode = 1;
		return;
	}

	if (tag == "LB_MOVIES" || tag.beginsWith("LB_MOVIES_ITEM")) {
		playSelectedMovie();
		return;
	}
}

void MoviesMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	Odyssey::WidgetListBox *lbMovies = getListBox("LB_MOVIES");
	switch (key) {
		case Events::kKeyUp:
			if (lbMovies)
				lbMovies->selectPreviousItem();
			break;
		case Events::kKeyDown:
			if (lbMovies)
				lbMovies->selectNextItem();
			break;
		case Events::kKeyReturn:
			playSelectedMovie();
			break;
		case Events::kKeyEscape:
			_returnCode = 1;
			break;
		default:
			break;
	}
}

} // End of namespace KotOR

} // End of namespace Engines

