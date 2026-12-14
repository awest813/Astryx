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
 *  The context needed to run a Star Wars: Knights of the Old Republic module.
 */

#include <algorithm>

#include "src/common/strutil.h"
#include "src/common/error.h"

#include "src/engines/kotor/module.h"
#include "src/engines/kotor/game.h"
#include "src/engines/kotor/creature.h"
#include "src/engines/kotorbase/creature.h"

#include "src/common/debug.h"

#include "src/aurora/2dareg.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/talkman.h"

#include "src/engines/kotorbase/feedbackoptions.h"
#include "src/engines/kotor/gui/saveload.h"
#include "src/engines/kotor/gui/dialogs/confirm.h"
#include "src/engines/kotor/gui/dialog.h"

#include "src/engines/kotor/gui/ingame/ingame.h"
#include "src/engines/kotor/gui/ingame/partyselection.h"

#include "src/engines/kotor/gui/loadscreen/loadscreen.h"

#include "src/engines/kotor/gui/chargen/chargeninfo.h"

#include "src/engines/kotor/gui/ingame/menu_jou.h"
#include "src/engines/kotor/gui/ingame/galaxymap.h"
#include "src/engines/kotor/gui/ingame/workbench.h"
#include "src/engines/kotor/encounters_end.h"
#include "src/engines/kotorbase/pazaak.h"
#include "src/engines/kotor/gui/ingame/pazaak.h"
#include "src/engines/kotor/gui/ingame/pazaaksetup.h"
#include "src/engines/kotor/gui/ingame/credits.h"
#include "src/engines/kotor/gui/ingame/statussummary.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotor/gui/ingame/menu.h"

#include "src/graphics/graphics.h"

#include "src/events/events.h"

#include "src/sound/sound.h"

#include "src/engines/aurora/util.h"

namespace Engines {

namespace KotOR {

Module::Module(Game &game, ::Engines::Console &console) : KotORBase::Module(game, console) {
	_ingame = std::make_unique<IngameGUI>(*this);
	_dialog = std::make_unique<DialogGUI>(*this);

	// Computer terminals; without the GUI they run in the normal dialog GUI.
	try {
		_computer = std::make_unique<ComputerGUI>(*this);
	} catch (...) {
		Common::exceptionDispatcherWarning("No computer terminal GUI");
		_computer.reset();
	}
	_partySelection = std::make_unique<PartySelectionGUI>();
}

KotORBase::LoadScreen *Module::createLoadScreen(const Common::UString &name) const {
	return new LoadScreen(name);
}

KotORBase::Creature *Module::createCreature(const Aurora::GFF3Struct &creature) const {
	return new Creature(creature);
}

KotORBase::Creature *Module::createCreature() const {
	return new Creature();
}

KotORBase::Creature *Module::createCreature(const Common::UString &resRef) const {
	return new Creature(resRef);
}

KotORBase::CharacterGenerationInfo *Module::createCharGenInfo(const KotORBase::CharacterGenerationInfo &info) const {
	return new CharacterGenerationInfo(info);
}

void Module::showMenu() {
	showIngameOptionsMenu();
}

/** The death message shown when the whole party has fallen (KotOR.js). */
static const uint32_t kStrRefDeathMessage = 42351;

void Module::showDeathGUI() {
	if (_inDialog || !_ingame || !_running)
		return;

	_cameraController.stopMovement();
	_partyLeaderController.clearUserInput();
	_partyLeaderController.stopMovement();
	_ingame->hideSelection();

	// KotOR I tells the player the party has fallen (TLK 42351, as in KotOR.js).
	const Common::UString message = TalkMan.getString(kStrRefDeathMessage);
	if (!message.empty()) {
		ConfirmDialog dialog(_console);
		dialog.setText(message);
		dialog.show();
		dialog.run();
		dialog.hide();
	}

	// A defeated party can only load a game or quit; no saving, and no
	// returning to the dead party.
	SaveLoadMenu menu(*this, _console, kSaveLoadMenuTypeLoad, true);
	menu.show();

	updateFrameTimestamp();
	const uint32_t ret = menu.run();
	menu.hide();

	if (ret == 2)
		GfxMan.unlockFrame();
	else
		_exit = true;

	updateFrameTimestamp();
}

/** KotOR I's ShowTutorialWindow numbers aren't tutorial.2da rows: the engine
 *  maps them. Only these two are known (from KotOR.js); others are used as
 *  the row directly. */
static int getTutorialRow(int index) {
	switch (index) {
		case 0:
			return 9;  // Start_Swoop_Race (tar_m03mg)
		case 1:
			return 40; // Return_To_Base (tar_m03aa/tar_m04aa, k_ptar_transhelp)
		case 2:
			return 42; // Movement_Keys (end_m01aa, k_pend_pctut)
		default:
			return index;
	}
}

void Module::showTutorialWindow(int index) {
	if (!_ingame || !_running || std::getenv("ASTRYX_SCREENSHOT_TOUR"))
		return;

	// tutorial.2da: one row per tutorial, the text as a talk table strref.
	// KotOR I keeps it in "message0", KotOR II in "message_pc0".
	Common::UString text;
	try {
		const Aurora::TwoDARow &row = TwoDAReg.get2DA("tutorial").getRow(getTutorialRow(index));
		for (const char *column : { "message0", "message_pc0", "message_pc", "message", "messagepc", "strref" }) {
			const int strRef = row.getInt(column);
			if (strRef > 0) {
				text = TalkMan.getString(strRef);
				break;
			}
		}
	} catch (...) {
	}

	if (text.empty()) {
		debugC(Common::kDebugEngineLogic, 1, "Tutorial window %d has no text", index);
		return;
	}

	ConfirmDialog dialog(_console);
	dialog.setText(text);
	dialog.show();
	dialog.run();
	dialog.hide();
}

void Module::showGUIPanel(int panel) {
	switch (panel) {
	case 4: { // GUI_PANEL_INVENTORY
		Menu menu(*this, _console);
		menu.show();
		menu.showMenu("BTN_INV");
		menu.run();
		break;
	}
	case 6: // GUI_PANEL_JOURNAL
		showJournal();
		break;
	case 9: // GUI_PANEL_LEVELUP
		getGame().showLevelUpGUI();
		break;
	default:
		warning("Module::showGUIPanel(%d): unhandled panel", panel);
		break;
	}
}

void Module::showIngameOptionsMenu() {
	if (_inDialog || !_ingame || !_running)
		return;

	_cameraController.stopMovement();
	_partyLeaderController.clearUserInput();
	_partyLeaderController.stopMovement();
	_ingame->hideSelection();

	Menu menu(*this, _console);
	menu.show();
	menu.showMenu("BTN_OPT");

	updateFrameTimestamp();
	// Closing the menu just returns to the game: "Exit Game" leaves the module
	// itself, and loading a game already balanced its frame lock in Menu.
	menu.run();
	menu.hide();

	updateFrameTimestamp();
}

void Module::showGalaxyMap() {
	GalaxyMapMenu gui(*this, _console);
	gui.show();
	gui.run();
	gui.hide();
}

void Module::showWorkbench() {
	WorkbenchMenu gui(*this, _console);
	gui.show();
	gui.run();
	gui.hide();
}

void Module::signalEncounter(const Common::UString &id) {
	if (id == "end_opening") {
		KotOR::performEndarSpireOpening(*this);
	}
}

void Module::showStatusSummary() {
	KotORBase::StatusSummary &summary = getStatusSummary();

	// The alignment sound, from guisounds.2da
	for (int row : summary.getPendingSounds()) {
		try {
			const Common::UString &sound = TwoDAReg.get2DA("guisounds").getRow(row).getString("soundresref");
			if (!sound.empty())
				::Engines::playSound(sound, Sound::kSoundTypeSFX);
		} catch (...) {
			Common::exceptionDispatcherWarning("No guisounds.2da row %d", row);
		}
	}

	// The player glows with the side it moved towards
	const int alignmentEffect = summary.getPendingAlignmentEffect();
	if ((alignmentEffect >= 0) && getPC())
		getPC()->playVisualEffect(alignmentEffect);

	const std::vector<KotORBase::StatusSummaryRow> rows =
		summary.getRows([](uint32_t strRef) { return TalkMan.getString(strRef); });
	if (rows.empty() || !_ingame)
		return;

	// Feedback's Status Summary option: off, only the sounds, the effect
	// and the HUD icons tell (as KotOR.js).
	if (!KotORBase::isFeedbackEnabled(KotORBase::kFeedbackStatusSummary) ||
	    std::getenv("ASTRYX_SCREENSHOT_TOUR"))
		return;

	_partyLeaderController.clearUserInput();
	_partyLeaderController.stopMovement();

	try {
		StatusSummaryMenu menu(rows, _console);
		menu.show();

		updateFrameTimestamp();
		menu.run();
		menu.hide();
		updateFrameTimestamp();
	} catch (...) {
		Common::exceptionDispatcherWarning("Failed to show the status summary");
	}
}

void Module::showCredits(bool transparentBackground) {
	_partyLeaderController.stopMovement();

	// The credits music replaces the area's while they roll.
	if (getCurrentArea())
		getCurrentArea()->stopAmbientMusic();

	const bool hudWasVisible = !transparentBackground && _ingame && _ingame->isVisible();
	if (hudWasVisible)
		_ingame->hide();

	// Clear any black fade-out left by an ending cutscene so credits stay visible.
	if (!transparentBackground) {
		Graphics::Aurora::FadeQuad &fade = getFadeQuad();
		fade.setWaitTime(0.0f);
		fade.setRunTime(0.0f);
		fade.fadeIn();
	}

	CreditsMenu credits(transparentBackground, _console);
	credits.show();
	updateFrameTimestamp();
	credits.run();
	credits.hide();
	updateFrameTimestamp();

	if (hudWasVisible && isRunning() && !_inDialog)
		_ingame->show();

	if (getCurrentArea() && isRunning())
		getCurrentArea()->playAmbientMusic();
}

bool Module::playPazaak(int opponentDeck, int maxWager, bool showTutorial, KotORBase::Object *opponent) {
	KotORBase::Creature *pc = getPC();
	KotORBase::Inventory *inventory = pc ? &getInventoryOf(*pc) : nullptr;

	// Never more than the player has; without credits, there's no wager.
	const uint32_t gold     = inventory ? inventory->getGold() : 0;
	const uint32_t maxStake = KotORBase::clampPazaakMaxWager(maxWager, gold);

	// Cards picked up this frame aren't in the collection yet.
	collectPazaakCards();

	// Quitting before the match counts as a loss, with nothing wagered (KotOR.js).
	uint32_t wager = 0;
	if (maxStake > 0) {
		PazaakWagerMenu wagerMenu(maxStake, gold, _console);
		wagerMenu.show();
		const uint32_t code = wagerMenu.run();
		wagerMenu.hide();

		if (code != PazaakWagerMenu::kReturnCodeWager)
			return false;

		wager = wagerMenu.getWager();
	}

	KotORBase::PazaakTutorial tutorial;
	tutorial.setEnabled(showTutorial);

	{
		PazaakSetupMenu setup(getPazaakCollection(), _console);
		setup.show();
		showPazaakHelp(tutorial, tutorial.beginSetup(), _console);
		const uint32_t code = setup.run();
		setup.hide();

		if ((code != PazaakSetupMenu::kReturnCodeStart) || !getPazaakCollection().isSideDeckComplete())
			return false;
	}

	const Aurora::TwoDAFile *decks = nullptr;
	try {
		decks = &TwoDAReg.get2DA("pazaakdecks");
	} catch (...) {
		Common::exceptionDispatcherWarning("No pazaakdecks.2da");
	}

	KotORBase::PazaakGame game;
	game.setPaced(true);
	game.start(getPazaakCollection().getSideDeck(),
	           KotORBase::pazaakOpponentDeck(decks, opponentDeck, KotORBase::PazaakRandom()));

	PazaakGUI gui(game, pc ? pc->getName() : "", opponent ? opponent->getName() : "", _console);
	gui.setTutorial(&tutorial);
	gui.show();

	bool forfeit = false;
	while (!EventMan.quitRequested()) {
		const uint32_t code = gui.run();
		if (code != PazaakGUI::kReturnCodeSetOver) {
			forfeit = code == PazaakGUI::kReturnCodeForfeit;
			break;
		}

		ConfirmDialog dialog(_console);
		dialog.setText(TalkMan.getString(game.getSetMessage()));
		dialog.show();
		dialog.run();
		dialog.hide();

		if (game.getState() != KotORBase::PazaakGame::kStateSetOver) {
			showPazaakHelp(tutorial, tutorial.beginMatchOver(), _console);
			break;
		}

		showPazaakHelp(tutorial, tutorial.beginNextSet(), _console);

		game.nextSet();
		gui.update();
	}

	gui.hide();

	const bool won = !forfeit && game.playerWon();

	if (inventory) {
		const int winnings = KotORBase::pazaakWinnings(won, wager, inventory->getGold());
		if (winnings > 0)
			inventory->addGold(static_cast<uint32_t>(winnings));
		else if (winnings < 0)
			inventory->removeGold(static_cast<uint32_t>(-winnings));

		getStatusSummary().addCredits(winnings);
	}

	return won;
}

void Module::showJournal() {
	MenuJournal gui(_console);
	gui.setModule(this);
	gui.show();
	gui.run();
}

} // End of namespace KotOR

} // End of namespace Engines
