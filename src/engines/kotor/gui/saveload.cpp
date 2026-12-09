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
 *  Load/save game menu.
 */

#include <filesystem>
#include <memory>

#include "src/aurora/talkman.h"

#include "src/common/error.h"
#include "src/common/string.h"
#include "src/common/configman.h"
#include "src/common/filelist.h"
#include "src/common/filepath.h"
#include "src/common/strutil.h"
#include "src/common/util.h"

#include "src/graphics/graphics.h"

#include "src/engines/aurora/widget.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/label.h"
#include "src/engines/odyssey/listbox.h"
#include "src/engines/odyssey/scrollbar.h"

#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/area.h"

#include "src/engines/kotor/savedgame.h"

#include "src/engines/kotor/gui/saveload.h"

namespace Engines {

namespace KotOR {

SaveLoadMenu::SaveLoadMenu(KotORBase::Module &module,
                           ::Engines::Console *console,
                           uint8_t type,
                           bool frontBackground) :
		KotORBase::GUI(console),
		_module(&module),
		_type(type) {

	load("saveload");
	addBackground(KotORBase::kBackgroundTypeMenu, frontBackground);

	Odyssey::WidgetListBox *lbGames = getListBox("LB_GAMES");
	if (!lbGames)
		throw Common::Exception("SaveLoadMenu: No games listbox");

	lbGames->setItemSelectionEnabled(true);
	lbGames->setHideScrollbar(false);
	lbGames->setPadding(3);
	lbGames->setItemBorderColor(0.0f, 0.667969f, 0.988281f, 1.0f);
	lbGames->setSoundSelectItem("gui_actscroll");
	lbGames->createItemWidgets(6);

	if (_type == kSaveLoadMenuTypeLoad) {
		Odyssey::WidgetLabel *panelName = getLabel("LBL_PANELNAME");
		if (panelName)
			panelName->setText(TalkMan.getString(1585)); // Load Game

		Odyssey::WidgetLabel *planetName = getLabel("LBL_PLANETNAME");
		if (planetName)
			planetName->setText("");

		Odyssey::WidgetLabel *areaName = getLabel("LBL_AREANAME");
		if (areaName)
			areaName->setText("");

		Odyssey::WidgetButton *saveLoad = getButton("BTN_SAVELOAD");
		if (saveLoad)
			saveLoad->setText(TalkMan.getString(1589)); // Load

	}

	fillSavedGames();
}

void SaveLoadMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();
	if (tag == "BTN_SAVELOAD") {
		confirmSelectedSlot();
	} else if (tag == "BTN_DELETE") {
		deleteSelectedSlot();
	} else if (tag == "LB_GAMES" || tag.beginsWith("LB_GAMES_ITEM")) {
		updateSelectionDetails();
	} else if (tag == "BTN_BACK") {
		_returnCode = 1;
	}
}

void SaveLoadMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type == Events::kEventKeyDown) {
		Odyssey::WidgetListBox *lbGames = getListBox("LB_GAMES");
		if (!lbGames)
			return;
		switch (key) {
			case Events::kKeyUp:
				lbGames->selectPreviousItem();
				updateSelectionDetails();
				break;
			case Events::kKeyDown:
				lbGames->selectNextItem();
				updateSelectionDetails();
				break;
			case Events::kKeyReturn:
				confirmSelectedSlot();
				break;
			case Events::kKeyEscape:
				_returnCode = 1;
				break;
			default:
				break;
		}
	}
}

void SaveLoadMenu::confirmSelectedSlot() {
	Odyssey::WidgetListBox *lbGames = getListBox("LB_GAMES");
	if (!lbGames)
		return;
	const int selectedIndex = lbGames->getSelectedIndex();
	if (selectedIndex < 0)
		return;
	switch (_type) {
		case kSaveLoadMenuTypeLoad:
			if (static_cast<size_t>(selectedIndex) < _saves.size())
				tryLoadGame(_saves[selectedIndex].dir);
			break;
		case kSaveLoadMenuTypeSave:
			if (selectedIndex == 0)
				trySaveGame(getNewSaveDirectory());
			else if (static_cast<size_t>(selectedIndex - 1) < _saves.size())
				trySaveGame(_saves[selectedIndex - 1].dir);
			break;
		default:
			break;
	}
}

void SaveLoadMenu::deleteSelectedSlot() {
	Odyssey::WidgetListBox *lbGames = getListBox("LB_GAMES");
	if (!lbGames)
		return;
	const int selectedIndex = lbGames->getSelectedIndex();
	if (selectedIndex < 0)
		return;

	const int saveIdx = (_type == kSaveLoadMenuTypeSave) ? (selectedIndex - 1) : selectedIndex;
	if (saveIdx < 0 || static_cast<size_t>(saveIdx) >= _saves.size())
		return;

	const Common::UString targetDir = _saves[saveIdx].dir;
	try {
		std::error_code ec;
		std::filesystem::remove_all(std::filesystem::u8path(targetDir.c_str()), ec);
		if (ec)
			warning("Failed to delete save directory \"%s\": %s", targetDir.c_str(), ec.message().c_str());
	} catch (...) {
		warning("Failed to delete save directory \"%s\"", targetDir.c_str());
	}

	fillSavedGames();
}

void SaveLoadMenu::updateSelectionDetails() {
	Odyssey::WidgetListBox *lbGames = getListBox("LB_GAMES");
	Odyssey::WidgetLabel *planetName = getLabel("LBL_PLANETNAME");
	Odyssey::WidgetLabel *areaName   = getLabel("LBL_AREANAME");
	if (!lbGames)
		return;

	const int selectedIndex = lbGames->getSelectedIndex();
	const int saveIdx = (_type == kSaveLoadMenuTypeSave) ? (selectedIndex - 1) : selectedIndex;
	if (saveIdx >= 0 && static_cast<size_t>(saveIdx) < _saves.size()) {
		const SaveEntry &entry = _saves[saveIdx];
		if (planetName)
			planetName->setText(entry.name);
		if (areaName)
			areaName->setText(entry.areaName);
	} else {
		if (planetName)
			planetName->setText((_type == kSaveLoadMenuTypeSave && selectedIndex == 0) ? "New Save Slot" : "");
		if (areaName)
			areaName->setText("");
	}
}

void SaveLoadMenu::show() {
	// The menu can outlive saves made since it was built (the HUD keeps one).
	fillSavedGames();
	KotORBase::GUI::show();
}

void SaveLoadMenu::fillSavedGames() {
	Odyssey::WidgetListBox *lbGames = getListBox("LB_GAMES");
	if (!lbGames)
		return;

	lbGames->removeAllItems();
	_saves.clear();

	if (_type != kSaveLoadMenuTypeLoad)
		lbGames->addItem(TalkMan.getString(1590)); // New save

	addSavedGameItems(lbGames);
	lbGames->refreshItemWidgets();
	updateSelectionDetails();
}

void SaveLoadMenu::addSavedGameItems(Odyssey::WidgetListBox *listBox) {
	Common::FileList dirs;
	Common::UString savesDir = Common::FilePath::normalize(ConfigMan.getString("path") + "/saves");
	dirs.addSubDirectories(savesDir);
	Common::UString slotTextFormat = TalkMan.getString(1594);

	dirs.sort(true);
	for (Common::FileList::const_iterator it = dirs.begin(); it != dirs.end(); ++it) {
		Common::UString saveDir = *it;
		Common::UString baseName;

		try {
			baseName = getBaseNameFromDirectory(saveDir);
		} catch (Common::Exception &e) {
			e.add("Failed to get save base name from directory \"%s\"", saveDir.c_str());

			printException(e, "WARNING: ");
			continue;
		}

		if (_type == kSaveLoadMenuTypeSave && !baseName.contains("Game"))
			continue;

		std::unique_ptr<KotORBase::SavedGame> save;
		try {
			save = std::make_unique<SavedGame>(saveDir);
		} catch (Common::Exception &e) {
			// A broken or half-written save must not take the whole menu down.
			e.add("Failed to read saved game \"%s\"", saveDir.c_str());
			printException(e, "WARNING: ");
			continue;
		}

		SaveEntry entry;
		entry.dir        = saveDir;
		entry.name       = save->getName();
		entry.areaName   = save->getAreaName().empty() ? save->getModuleName() : save->getAreaName();
		entry.timePlayed = save->getTimePlayed();
		_saves.push_back(entry);

		uint32_t timePlayed = entry.timePlayed;
		Common::UString slotText(slotTextFormat);

		slotText.replaceAll("Game <CUSTOM0>", baseName);
		slotText.replaceAll("<CUSTOM1>", Common::composeString(timePlayed / 3600));
		slotText.replaceAll("<CUSTOM2>", Common::composeString(timePlayed % 3600 / 60));

		if (baseName.contains("Game"))
			slotText += "\r\n" + save->getName();

		listBox->addItem(slotText);
	}
}

void SaveLoadMenu::tryLoadGame(const Common::UString &dir) {
	try {
		hide();
		std::unique_ptr<KotORBase::SavedGame> save = std::make_unique<SavedGame>(dir, true);
		_module->loadSavedGame(save.get());
		GfxMan.lockFrame();
		_returnCode = 2;
	} catch (Common::Exception &e) {
		warning("Failed to load saved game: %s %s", dir.c_str(), e.what());
		show(); // Stay usable: the menu was hidden for the load.
	}
}

void SaveLoadMenu::trySaveGame(const Common::UString &dir) {
	try {
		// Name the save after where it was made, so saves can be told apart.
		Common::UString saveName;
		if (KotORBase::Area *area = _module->getCurrentArea())
			saveName = area->getName();
		if (saveName.empty())
			saveName = _module->getName();
		if (saveName.empty())
			saveName = "Saved Game";

		_module->saveGame(dir, saveName);
		
		_returnCode = 1; // Return to the previous menu
	} catch (Common::Exception &e) {
		warning("Failed to save game: %s (%s)", dir.c_str(), e.what());
	}
}

Common::UString SaveLoadMenu::getNewSaveDirectory() const {
	Common::UString savesDir = Common::FilePath::normalize(ConfigMan.getString("path") + "/saves");
	Common::FilePath::createDirectories(savesDir);
	Common::FileList dirs;
	dirs.addSubDirectories(savesDir);

	// Slot 0 is QUICKSAVE, slot 1 is AUTOSAVE; manual saves start at 000002 (displayed as Game 1).
	int nextSlot = 2;
	for (Common::FileList::const_iterator it = dirs.begin(); it != dirs.end(); ++it) {
		Common::UString relativeDir(Common::FilePath::getFile(*it));
		if (!relativeDir.contains("Game"))
			continue;

		Common::UString::iterator spaceIt = relativeDir.findFirst(' ');
		if (spaceIt == relativeDir.end())
			continue;

		Common::UString prefix = relativeDir.substr(relativeDir.begin(), spaceIt);
		int slotNumber = 0;
		try {
			Common::parseString(prefix, slotNumber);
		} catch (Common::Exception &) {
			continue;
		}

		nextSlot = MAX(nextSlot, slotNumber + 1);
	}

	return Common::FilePath::normalize(savesDir + "/" +
		Common::UString(Common::String::format("%06d - Game%d", nextSlot, nextSlot)));
}

Common::UString SaveLoadMenu::getBaseNameFromDirectory(const Common::UString &dir) const {
	Common::UString result;
	Common::UString relativeDir(Common::FilePath::getFile(dir));

	if (relativeDir.contains("QUICKSAVE"))
		result = "Quick Save";
	else if (relativeDir.contains("AUTOSAVE"))
		result = "Auto Save";
	else if (relativeDir.contains("Game")) {
		/* The format of a normal save directory is something like "000043 - Game42".
		 * The original game seems to ignore the GameXX part, and instead parses
		 * the first number, and then substracts 1 from the result.
		 *
		 * I.e. "000062 - Game42" will appears as "Game 61".
		 *
		 * Directories that fail this parsing, for example "abc - Game 42", simply
		 * won't appear in the save list.
		 */

		Common::UString::iterator it = relativeDir.begin();
		while ((it != relativeDir.end()) && (*it == '0'))
			++it;

		Common::UString tmp(it, relativeDir.end());
		tmp.truncate(tmp.findFirst(' '));

		int gameIndex = -1;

		Common::parseString(tmp, gameIndex);
		gameIndex--;

		if (gameIndex < 0)
			throw Common::Exception("Game index is negative (%d)", gameIndex);

		result = "Game " + Common::composeString(gameIndex);

	} else
		throw Common::Exception("Unknown save type");

	return result;
}

} // End of namespace KotOR

} // End of namespace Engines
