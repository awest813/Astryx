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
 *  The context needed to run a module in KotOR games.
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "src/common/util.h"
#include "src/common/maths.h"
#include "src/common/random.h"
#include "src/common/error.h"
#include "src/common/ustring.h"
#include "src/common/readfile.h"
#include "src/common/filepath.h"

#include "src/aurora/resman.h"
#include "src/common/filelist.h"
#include "src/common/writefile.h"
#include "src/common/memreadstream.h"
#include "src/common/memwritestream.h"
#include "src/common/configman.h"
#include "src/common/debug.h"

#include "src/aurora/types.h"
#include "src/aurora/rimfile.h"
#include "src/aurora/gff3file.h"
#include "src/aurora/dlgfile.h"
#include "src/aurora/erfwriter.h"
#include "src/aurora/gff3writer.h"
#include "src/aurora/2dareg.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/talkman.h"
#include "src/aurora/nwscript/objectman.h"

#include "src/graphics/camera.h"

#include "src/graphics/aurora/model.h"
#include "src/graphics/aurora/textureman.h"

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"
#include "src/engines/aurora/model.h"
#include "src/engines/aurora/resources.h"
#include "src/engines/aurora/console.h"
#include "src/engines/aurora/flycamera.h"

#include "src/engines/kotorbase/feedbackoptions.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/effect.h"
#include "src/engines/kotorbase/item.h"
#include "src/engines/kotorbase/placeable.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/game.h"
#include "src/engines/kotorbase/journal.h"
#include "src/engines/kotorbase/reputation.h"
#include "src/engines/kotorbase/itemupgrades.h"
#include "src/engines/kotorbase/itemactions.h"
#include "src/engines/kotorbase/levelup.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/minigameruntime.h"
#include "src/engines/kotorbase/swoopminigame.h"
#include "src/engines/kotorbase/waypoint.h"

#include "src/engines/kotorbase/gui/partyselection.h"

#include "src/engines/kotor/gui/dialog.h"

#include "src/engines/kotor/gui/ingame/ingame.h"

#include "src/engines/kotor/gui/loadscreen/loadscreen.h"

#include "src/engines/kotor/gui/chargen/chargeninfo.h"

namespace Engines {

namespace KotORBase {

static std::map<int, Common::UString> sCustomDialogTokens;

static void copyObjectSaveFields(const Aurora::GFF3Struct &src, Aurora::GFF3WriterStruct &dst,
                                 const char *skipField = nullptr);

const std::map<int, Common::UString> &Module::getCustomDialogTokens() {
	return sCustomDialogTokens;
}

void Module::setCustomDialogToken(int id, const Common::UString &value) {
	sCustomDialogTokens[id] = value;
}

bool Module::Action::operator<(const Action &s) const {
	return timestamp < s.timestamp;
}

Module::DelayedConversation::DelayedConversation(const Common::UString &_name, Aurora::NWScript::Object *_owner) :
		name(_name),
		owner(_owner) {
}


Module::Module(Game &game, ::Engines::Console &console) :
		Object(kObjectTypeModule),
		_game(game),
		_console(&console),
		_hasModule(false),
		_running(false),
		_pc(0),
		_currentTexturePack(-1),
		_exit(false),
		_entryLocationType(kObjectTypeAll),
		_fade(new Graphics::Aurora::FadeQuad()),
		_partyLeaderController(this),
		_partyController(this),
		_cameraController(this),
		_roundController(this),
		_prevTimestamp(0),
		_frameTime(0),
		_inDialog(false),
		_runScriptVar(-1),
		_soloMode(false) {

	loadSurfaceTypes();
}

Module::~Module() {
	try {
		clear();
	} catch (...) {
	}
}

void Module::clear() {
	unload(true);
}

Creature *Module::createPartyNPC(int npc, const Common::UString &templ) {
	Creature *creature = createCreature(templ);

	auto state = _npcStates.find(npc);
	if (state != _npcStates.end())
		creature->applyCreatureInfo(state->second);

	// Match retail KotOR: benched and late-joining optional companions (Juhani,
	// HK-47, Jolee, etc.) catch up to the PC's XP so they can level up.
	if (_pc && creature) {
		const int pcXP = _pc->getCreatureInfo().getExperience();
		if (pcXP > creature->getCreatureInfo().getExperience())
			creature->getCreatureInfo().setExperience(pcXP);
	}

	// Don't spawn a previously fallen benched companion dead.
	if (creature && creature->getCurrentHitPoints() <= 0) {
		creature->setCurrentHitPoints(creature->getMaxHitPoints());
		creature->setForcePoints(creature->getMaxForcePoints());
	}

	return creature;
}

void Module::rememberNPCState(int npc, const Creature &creature) {
	if (npc >= 0)
		_npcStates[npc] = creature.buildSavedState();
}

void Module::resetSessionState() {
	// Everything a new game or a loaded save must not inherit from the
	// previous session (globals and party are handled by the callers).
	_areaObjectSaves.clear();
	_exploredMaps.clear();
	_messages.clear();
	_dialogMessages.clear();
	_pazaakCollection.reset();
	_journal.clear();
	_journalQuestXP.clear();
	_journalWorld.clear();
	_journalQuestPictures.clear();
	_planetSelectable.clear();
	_planetAvailable.clear();
	_selectedPlanet = -1;
	ReputationMan.reset();
	_returnDestinationModule = "ebo_m12aa";
	_playTime = 0.0f;
	_playerInputEnabled = true;
	_cutsceneMode = false;
	_noClicksUntil = 0;
	_soloMode = false;
	_movieQueue.clear();
	_npcStates.clear();
	_temporaryPartyMembers.clear();
	_autoSavePending = false;
	_hasSavedPCPosition = false;
	_pendingTutorialWindows.clear();
	_tutorialWindowsEnabled = true;
	_workbenchRequested = false;
	_statusSummary.reset();
	_statusSummaryWait = 0.0f;
	_hudNotifications.reset();
	_creditsRequested = false;
	_creditsRunning = false;
	_creditsTransparent = false;
	_holdWorldFadeInForDialog = false;
	_delayedConversation.reset();
	_delayedContainer = nullptr;
	_lastConversation.clear();
	_lastAoECreator = nullptr;
	_lastAcquiredItem = nullptr;
	_forceNextLevelUp = false;
	_grenadeTargetingActive = false;
	_grenadeItemTag.clear();
	_queuedUserDefinedEvents.clear();
	_conversationPausedSince = 0;
	_revivalTimer.reset();
	_deathSequence.stop();
}

void Module::load(const Common::UString &module, const Common::UString &entryLocation,
                  ObjectType entryLocationType) {

	if (isRunning() || _hasModule) {
		// We are currently running (or still entering, e.g. a StartNewModule
		// from an OnEnter script) a module. Schedule a safe change instead

		changeModule(module, entryLocation, entryLocationType);
		return;
	}

	// We are not currently running a module. Directly load the new module
	loadModule(module, entryLocation, entryLocationType);
}

void Module::loadModule(const Common::UString &module, const Common::UString &entryLocation,
                        ObjectType entryLocationType) {
	_ingame->hide();

	std::unique_ptr<KotORBase::LoadScreen> loadScreen;
	if (module.endsWith("mg"))
		loadScreen.reset(createLoadScreen("swoop"));
	else
		loadScreen.reset(createLoadScreen(module));
	loadScreen->show();
	loadScreen->setLoadingProgress(10);

	unload(false);
	loadScreen->setLoadingProgress(30);

	_module = module;

	_entryLocation     = entryLocation;
	_entryLocationType = entryLocationType;

	try {

		load();
		loadScreen->setLoadingProgress(85);

	} catch (Common::Exception &e) {
		_module.clear();
		warning("Failed loading module \"%s\": %s", module.c_str(), e.what());
		
		unload(true); // Ensure clean state
		loadScreen->hide();
		
		// Leave the engine in a handled but unloaded state, allowing menu fallback
		return;
	}

	initMinimap();
	loadScreen->setLoadingProgress(100);

	_newModule.clear();

	_hasModule = true;

	loadScreen->hide();

	_ingame->show();
}

void Module::usePC(const CharacterGenerationInfo &info) {
	_chargenInfo.reset(createCharGenInfo(info));
	_pcInfo = CreatureInfo(info);
}

Creature *Module::getPC() {
	return _pc;
}

Game &Module::getGame() const {
	return _game;
}

const std::vector<bool> &Module::getWalkableSurfaces() const {
	return _walkableSurfaces;
}

Graphics::Aurora::FadeQuad &Module::getFadeQuad() {
	return *_fade;
}

void Module::holdWorldFadeInForDialog() {
	_holdWorldFadeInForDialog = true;
	_fade->setHoldFadeIn(true);
}

void Module::startModuleFadeIn() {
	// A module comes up from black. A fade-out the previous module's scripts
	// left behind (SetGlobalFadeOut, then StartNewModule) must not keep the new
	// one dark; its OnEnter scripts run after this and may fade as they like.
	_holdWorldFadeInForDialog = false;
	_fade->setHoldFadeIn(false);

	_fade->setColor(0.0f, 0.0f, 0.0f);
	_fade->setWaitTime(0.0f);
	_fade->setRunTime(kModuleFadeInTime);
	_fade->fadeIn();
}

bool Module::getAreaUnescapable() const {
	if (!_area)
		return false;

	// SetAreaUnescapable() overrides the area file's flag for that area only
	const int override = getGlobalNumber("__area_unescapable_" + _area->getResRef());
	if (override != 0)
		return override == 2;

	return _area->isUnescapable();
}

void Module::setAreaUnescapable(bool unescapable) {
	if (_area)
		setGlobalNumber("__area_unescapable_" + _area->getResRef(), unescapable ? 2 : 1);
}

void Module::releaseWorldFadeInForDialog() {
	if (!_holdWorldFadeInForDialog)
		return;

	_holdWorldFadeInForDialog = false;
	_fade->setHoldFadeIn(false);
}

void Module::removeObject(Object &object) {
	if (_ingame->getHoveredObject() == &object)
		_ingame->setHoveredObject(0);

	if (_ingame->getTargetObject() == &object)
		_ingame->setTargetObject(0);

	// Nothing may keep pointing at the object once it is deleted.
	_cameraController.forgetObject(&object);

	if (_delayedContainer == &object)
		_delayedContainer = nullptr;
	if (_delayedConversation && _delayedConversation->owner == &object)
		_delayedConversation.reset();
	if (_lastAcquiredItem == &object)
		_lastAcquiredItem = nullptr;
	if (_spellScriptCaster == &object)
		_spellScriptCaster = nullptr;
	if (_spellScriptTarget == &object)
		_spellScriptTarget = nullptr;
	if (_spellScriptCastItem == &object)
		_spellScriptCastItem = nullptr;
	if (_lastAoECreator == &object)
		_lastAoECreator = nullptr;

	ObjectContainer::removeObject(object);
}

bool Module::isLoaded() const {
	return _hasModule && _area && _pc;
}

bool Module::isMinigameRunning() const {
	return _minigame != nullptr;
}

bool Module::isRunning() const {
	return !EventMan.quitRequested() && _running && !_exit;
}

void Module::exit() {
	_exit = true;
}

void Module::showMenu() {
	// TODO: Module::showMenu()
}

void Module::showGUIPanel(int UNUSED(panel)) {
	// TODO: Module::showGUIPanel()
}

void Module::showDeathGUI() {
	// TODO: Module::showDeathGUI()
}

void Module::load() {
	loadTexturePack();
	loadResources();
	loadIFO();
	loadArea();
	loadPC();
	loadParty();

	if (_pc)
		refreshCreatureEquipmentUpgrades(*_pc, *this);

	for (int i = 0; i < static_cast<int>(_partyController.getPartyMemberCount()); ++i) {
		Creature *member = _partyController.getPartyMemberByIndex(i).second;
		if (member && member != _pc)
			refreshCreatureEquipmentUpgrades(*member, *this);
	}
}

void Module::loadResources() {
	// Add all available resource files for the module.
	// Apparently, the original game prefers ERFs over RIMs. This is
	// exploited by the KotOR2 TSL Restored Content Mod.

	// General module resources
	_resources.push_back(Common::ChangeID());
	if (!indexOptionalArchive (_module + ".erf", 1000, &_resources.back()))
		   indexMandatoryArchive(_module + ".rim", 1000, &_resources.back());

	// Scripts
	_resources.push_back(Common::ChangeID());
	if (!indexOptionalArchive (_module + "_s.erf", 1001, &_resources.back()))
		   indexMandatoryArchive(_module + "_s.rim", 1001, &_resources.back());

	// Dialogs, KotOR2 only
	_resources.push_back(Common::ChangeID());
	if (!indexOptionalArchive(_module + "_dlg.erf", 1002, &_resources.back()))
		   indexOptionalArchive(_module + "_dlg.rim", 1002, &_resources.back());

	// Layouts, Xbox only
	_resources.push_back(Common::ChangeID());
	indexOptionalArchive(_module + "_a.rim"  , 1003, &_resources.back());

	// Textures, Xbox only
	_resources.push_back(Common::ChangeID());
	indexOptionalArchive(_module + "_adx.rim", 1004, &_resources.back());
}

void Module::loadIFO() {
	_ifo.load();

	_tag  = _ifo.getTag();
	_name = _ifo.getName().getString();

	readScripts(*_ifo.getGFF());
}

void Module::loadArea() {
	_area = std::make_unique<Area>(*this, _ifo.getEntryArea());
	_cameraController.updateCameraStyle();

	auto it = _exploredMaps.find(_area->getResRef());
	if (it != _exploredMaps.end())
		_area->setMapExplored(it->second);
}

void Module::loadPC() {
	_pc = createCreature();

	if (_chargenInfo)
		_pc->initAsPC(*_chargenInfo.get(), _pcInfo);
	else
		_pc->initAsFakePC();

	_area->addCreature(_pc);
}

void Module::loadParty() {
	if (_hasSavedPartyState) {
		_partyController.clearCurrentParty();
		_partyController.clearAvailableParty();

		for (const auto &entry : _savedAvailableNPCs)
			_partyController.addAvailableNPCByTemplate(entry.first, entry.second);

		for (const SavedPartyMemberState &member : _savedPartyMembers) {
			if (member.npcSlot == -1) {
				_partyController.addPartyMember(-1, _pc);
				continue;
			}

			if (member.templateResRef.empty())
				continue;

			try {
				Creature *creature = createCreature(member.templateResRef);
				creature->applyCreatureInfo(member.info);
				_partyController.addPartyMember(member.npcSlot, creature);
				refreshCreatureEquipmentUpgrades(*creature, *this);
			} catch (Common::Exception &e) {
				e.add("Failed to restore saved party member \"%s\"", member.templateResRef.c_str());
				printException(e, "WARNING: ");
			}
		}

		if (_savedPartyLeaderIndex > 0 &&
		    _savedPartyLeaderIndex < static_cast<int>(_partyController.getPartyMemberCount()))
			_partyController.setPartyLeaderByIndex(_savedPartyLeaderIndex);

		_hasSavedPartyState = false;
		updateCurrentPartyGUI();
		return;
	}

	std::vector<int> partyMembers = _partyController.getPartyMembers();

	if (partyMembers.empty()) {
		_partyController.addPartyMember(-1, _pc);
	} else {
		_partyController.clearCurrentParty();

		for (auto npc : partyMembers) {
			if (npc == PartyController::kPCSlot) {
				_partyController.addPartyMember(PartyController::kPCSlot, _pc);
				continue;
			}

			if (npc == PartyController::kTemporarySlot)
				continue; // Rebuilt below from their templates.

			// One broken companion must not abort the whole module load.
			try {
				Common::UString templ = _partyController.getAvailableNPCTemplate(npc);

				// Special case: Trask exists only on the Endar Spire
				if (templ == "end_trask")
					continue;

				_partyController.addPartyMember(npc, createPartyNPC(npc, templ));
			} catch (Common::Exception &e) {
				e.add("Failed to restore party member %d", npc);
				printException(e, "WARNING: ");
			}
		}
	}

	for (const auto &member : _temporaryPartyMembers) {
		if (member.first.empty())
			continue;

		try {
			Creature *creature = createCreature(member.first);
			creature->applyCreatureInfo(member.second);
			_partyController.addPartyMember(PartyController::kTemporarySlot, creature);
		} catch (Common::Exception &e) {
			e.add("Failed to restore party member \"%s\"", member.first.c_str());
			printException(e, "WARNING: ");
		}
	}
	_temporaryPartyMembers.clear();

	updateCurrentPartyGUI();
}

void Module::loadSurfaceTypes() {
	_walkableSurfaces.clear();

	const Aurora::TwoDAFile &surfacematTwoDA = TwoDAReg.get2DA("surfacemat");
	for (size_t s = 0; s < surfacematTwoDA.getRowCount(); ++s) {
		const Aurora::TwoDARow &row = surfacematTwoDA.getRow(s);
		_walkableSurfaces.push_back(static_cast<bool>(row.getInt("Walk")));
	}
}

static const char * const texturePacks[3] = {
	"swpc_tex_tpc.erf", // Worst
	"swpc_tex_tpb.erf", // Medium
	"swpc_tex_tpa.erf"  // Best
};

void Module::loadTexturePack() {
	int level = ConfigMan.getInt("texturepack");
	if (level < 0 || level >= static_cast<int>(ARRAYSIZE(texturePacks))) {
		warning("Invalid texture pack level %d; falling back to highest quality pack", level);
		level = static_cast<int>(ARRAYSIZE(texturePacks)) - 1;
		ConfigMan.setInt("texturepack", level);
	}
	if (_currentTexturePack == level)
		// Nothing to do
		return;

	const int oldTexturePack = _currentTexturePack;

	unloadTexturePack();

	status("Loading texture pack %d", level);
	indexOptionalArchive(texturePacks[level], 400, &_textures);

	// If we already had a texture pack loaded, reload all textures
	if (oldTexturePack != -1)
		TextureMan.reloadAll();

	_currentTexturePack = level;
}

void Module::unload(bool completeUnload) {
	_ingame->resetSelection();
	_ingame->hideSelection();

	// A dialog script may have changed the module mid-conversation; its owner
	// and the cinematic camera targets are about to be destroyed.
	if (_inDialog) {
		getConversationGUI().stopConversation();
		getConversationGUI().hide();
		_inDialog = false;
	}
	_conversationPausedSince = 0;
	_pause.unpause(EventMan.getTimestamp());
	GfxMan.setAnimationTimeFrozen(false);
	_unpauseCommands.clear();
	_autoPauseMonitor.reset();
	_pendingTutorialWindows.clear();
	_workbenchRequested = false;
	_creditsRequested = false;
	_revivalTimer.reset();
	_deathSequence.stop();
	GfxMan.setAnimationTimeScale(1.0f);
	_hudNotifications.reset();
	if (_area) // The party (used to re-target the camera) dies with the area.
		_cameraController.resetToOrbit();
	_delayedConversation.reset();
	_delayedContainer = nullptr;

	if (_pc) {
		// buildSavedState() also captures HP, Force points and XP, which live
		// outside the CreatureInfo; otherwise they reset on every transition.
		_pcInfo = _pc->buildSavedState();
		_pc = nullptr;
	}

	// Companions are rebuilt from their templates in the next module; keep
	// their progression (levels, XP, gear, HP) across the transition. Only
	// while the area (which owns them) is alive: a transition unloads twice.
	if (!completeUnload && _area) {
		for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
			const std::pair<int, Creature *> &member = _partyController.getPartyMemberByIndex(static_cast<int>(i));
			if (!member.second)
				continue;

			if (member.first == PartyController::kTemporarySlot)
				_temporaryPartyMembers.emplace_back(member.second->getTemplateResRef(),
				                                    member.second->buildSavedState());
			else if (member.first != PartyController::kPCSlot)
				rememberNPCState(member.first, *member.second);
		}

		// Also persist progression/repair upgrades made to roster-spawned companions
		// (e.g. HK-47 repaired on the Ebon Hawk while not in the active party).
		for (Creature *c : _area->getCreatures()) {
			if (!c || !c->isRosterSpawn() || _partyController.isObjectPartyMember(c))
				continue;
			const Common::UString &resRef = c->getTemplateResRef();
			for (const auto &avail : _partyController.getAvailableNPCs()) {
				if (avail.second.equalsIgnoreCase(resRef) && !isNPCPartyMember(avail.first)) {
					rememberNPCState(avail.first, *c);
					break;
				}
			}
		}
	}

	GfxMan.pauseAnimations();

	leaveArea();
	unloadArea();

	if (completeUnload) {
		unloadTexturePack();

		_statusSummary.reset();
		_statusSummary.suppress(0);

		// No minigame script objects may outlive the game (and ObjectMan).
		SwoopMinigame::get().reset();

		_globalNumbers.clear();
		_globalBooleans.clear();
		_globalStrings.clear();
		_globalLocations.clear();
		_loadedFromSaveGame = false;
		resetSessionState();
		_queuedUserDefinedEvents.clear();

		_partyController.clearCurrentParty();
		_partyController.clearAvailableParty();
	}

	unloadIFO();
	unloadResources();

	_eventQueue.clear();
	_delayedActions.clear();

	_newModule.clear();
	_hasModule = false;

	_module.clear();

	_entryLocation.clear();
	_entryLocationType = kObjectTypeAll;
}

void Module::unloadResources() {
	std::list<Common::ChangeID>::reverse_iterator r;
	for (r = _resources.rbegin(); r != _resources.rend(); ++r)
		deindexResources(*r);

	_resources.clear();
}

void Module::unloadIFO() {
	_ifo.unload();
}

void Module::unloadArea() {
	_minigame.reset(); // It refers to the area.
	_area.reset();
	_stuntModels.clear(); // After the creatures that may play their animations.
}

Graphics::Aurora::Model *Module::getStuntModel(const Common::UString &resRef) {
	auto it = _stuntModels.find(resRef);
	if (it != _stuntModels.end())
		return it->second.get();

	std::unique_ptr<Graphics::Aurora::Model> model;
	try {
		model.reset(loadModelObject(resRef));
	} catch (...) {
		Common::exceptionDispatcherWarning("Failed to load stunt model \"%s\"", resRef.c_str());
	}

	Graphics::Aurora::Model *stunt = model.get();
	_stuntModels[resRef] = std::move(model);
	return stunt;
}

void Module::unloadTexturePack() {
	deindexResources(_textures);
	_currentTexturePack = -1;
}

void Module::changeModule(const Common::UString &module, const Common::UString &entryLocation,
                          ObjectType entryLocationType) {

	_newModule = module;

	_entryLocation     = entryLocation;
	_entryLocationType = entryLocationType;
}

void Module::replaceModule(const Common::UString &module) {
	_newModule = module;
	replaceModule();
}

void Module::replaceModule() {
	if (_newModule.empty())
		return;

	_console->hide();

	const Common::UString newModule         = _newModule;
	const Common::UString entryLocation     = _entryLocation;
	const ObjectType      entryLocationType = _entryLocationType;

	_newModule.clear();

	const bool loadingSave = _loadingSavedGame;
	_loadingSavedGame = false;

	try {
		// When loading a save, the current area's state must not overwrite
		// the state that was just loaded from it.
		if (_area && !loadingSave) {
			_area->savePersistence();
			setMapExplored(_area->getResRef(), _area->getMapExplored());
		}

		// Leaving the old area runs OnExit scripts and saves its state; when
		// loading a save, none of that may leak into the state just loaded.
		const CreatureInfo savedPCInfo = _pcInfo;
		const auto savedNPCStates       = _npcStates;
		const auto savedAreaObjectSaves = _areaObjectSaves;
		const auto savedExploredMaps    = _exploredMaps;
		const auto savedBooleans        = _globalBooleans;
		const auto savedNumbers         = _globalNumbers;
		const auto savedStrings         = _globalStrings;
		const auto savedLocations       = _globalLocations;
		const auto savedJournal         = _journal;
		const auto savedPazaakCards     = _pazaakCollection;
		const auto savedJournalQuestXP  = _journalQuestXP;
		const auto savedJournalWorld    = _journalWorld;
		const auto savedQuestPictures   = _journalQuestPictures;
		const auto savedPlanetSelect    = _planetSelectable;
		const auto savedPlanetAvailable = _planetAvailable;
		const int  savedSelectedPlanet  = _selectedPlanet;
		const auto savedReputations     = ReputationMan.getChanges();

		unload(false);
		_exit = true;
		_loadedFromSaveGame = loadingSave;

		if (loadingSave) {
			_pcInfo               = savedPCInfo;
			_npcStates            = savedNPCStates;
			_areaObjectSaves      = savedAreaObjectSaves;
			_exploredMaps         = savedExploredMaps;
			_globalBooleans       = savedBooleans;
			_globalNumbers        = savedNumbers;
			_globalStrings        = savedStrings;
			_globalLocations      = savedLocations;
			_journal              = savedJournal;
			_pazaakCollection     = savedPazaakCards;
			_journalQuestXP       = savedJournalQuestXP;
			_journalWorld         = savedJournalWorld;
			_journalQuestPictures = savedQuestPictures;
			_planetSelectable     = savedPlanetSelect;
			_planetAvailable      = savedPlanetAvailable;
			_selectedPlanet       = savedSelectedPlanet;
			ReputationMan.setChanges(savedReputations);
			_temporaryPartyMembers.clear();
			_queuedUserDefinedEvents.clear();
		}

		loadModule(newModule, entryLocation, entryLocationType);
		enter();
	} catch (const std::exception &e) {
		warning("Transition/Save loading failed (Missing Assets or Exception): %s", e.what());
		unload(true);
		_exit = true;
		_hasModule = false;
	} catch (...) {
		warning("Transition/Save loading failed with an unknown error.");
		unload(true);
		_exit = true;
		_hasModule = false;
	}
}

void Module::enter() {
	if (!_hasModule)
		throw Common::Exception("Module::enter(): Lacking a module?!?");

	_console->printf("Entering module \"%s\"", _name.c_str());

	// The IFO start movie plays the first time the module is entered in a
	// game, not again when coming back or loading a save made in it.
	const Common::UString startMovie = _ifo.getStartMovie();
	const Common::UString startMoviePlayed = "__startmovie_" + _module;
	if (!startMovie.empty() && !getGlobalBoolean(startMoviePlayed)) {
		// A save made in the module (even by an older build without this
		// flag) is past the movie.
		setGlobalBoolean(startMoviePlayed, true);
		if (!_loadedFromSaveGame)
			playMovie(startMovie);
	}

	float entryX, entryY, entryZ, _;
	if (!getEntryObjectLocation(entryX, entryY, entryZ, _))
		getEntryIFOLocation(entryX, entryY, entryZ, _);

	// A loaded save resumes where the PC stood, not at the module entry.
	if (_hasSavedPCPosition && _loadedFromSaveGame) {
		entryX = _savedPCPosition.x;
		entryY = _savedPCPosition.y;
		entryZ = _savedPCPosition.z;
	}
	const bool resumingSave = _hasSavedPCPosition && _loadedFromSaveGame;
	_hasSavedPCPosition = false;

	if (_loadedFromSaveGame && _pc)
		_pc->setMinOneHitPoints(getGlobalBoolean("__pc_min1hp"));

	moveParty(entryX, entryY, entryZ, _);

	// Boarding the Ebon Hawk (ebo_m12aa / m12aa) restores party vitality/Force and clears combat.
	if (!resumingSave &&
	    (_module.toLower().beginsWith("ebo_m12") ||
	     (_area && _area->getResRef().toLower().beginsWith("m12aa")))) {
		for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
			Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
			if (!member)
				continue;
			member->cancelCombat();
			if (member->isDead())
				member->resurrect(member->getMaxHitPoints());
			member->restoreFully();
		}
	}

	startModuleFadeIn();

	// A loaded save resumes inside the triggers it was saved in: their
	// OnEnter already ran before the save.
	if (resumingSave && _area)
		_area->seedTriggerOccupants();

	enterArea();

	GfxMan.resumeAnimations();

	_running = true;
	_exit    = false;

	if (!deferIngameHUDOnEnter() && !_minigame)
		_ingame->show();

	// Loading took a while; don't feed that time into the first frame.
	updateFrameTimestamp();
}

bool Module::getObjectLocation(const Common::UString &object, ObjectType location,
                               float &entryX, float &entryY, float &entryZ, float &entryAngle) {

	if (object.empty())
		return false;

	std::unique_ptr<Aurora::NWScript::ObjectSearch> search(findObjectsByTag(object));


	Object *kotorObject = 0;
	while (!kotorObject && search->get()) {
		kotorObject = ObjectContainer::toObject(search->next());
		if (!kotorObject || !(kotorObject->getType() & location))
			kotorObject = 0;
	}

	if (!kotorObject)
		return false;

	float orientationX, orientationY, orientationZ;
	kotorObject->getPosition(entryX, entryY, entryZ);
	kotorObject->getOrientation(orientationX, orientationY, orientationZ, entryAngle);

	return true;
}

bool Module::getEntryObjectLocation(float &entryX, float &entryY, float &entryZ, float &entryAngle) {
	return getObjectLocation(_entryLocation, _entryLocationType, entryX, entryY, entryZ, entryAngle);
}

void Module::getEntryIFOLocation(float &entryX, float &entryY, float &entryZ, float &entryAngle) {
	_ifo.getEntryPosition(entryX, entryY, entryZ);

	float entryDirX, entryDirY;
	_ifo.getEntryDirection(entryDirX, entryDirY);

	entryAngle = -Common::rad2deg(atan2(entryDirX, entryDirY));
}

void Module::leave() {
	_ingame->hide();

	leaveArea();

	_running = false;
	_exit    = true;
}

void Module::enterArea() {
	// Creatures spawn (and set up their AI) before any OnEnter script runs.
	_area->runPendingSpawnEvents();

	lockFrame();

	_area->show();

	// Swoop race and turret areas run their minigame instead of the party.
	// Set it up before the module scripts, so their SWMG_* calls stick.
	if (_area->isMinigame()) {
		_minigame = std::make_unique<MinigameRuntime>(*this, *_area);
		if (_minigame->load())
			_ingame->hide();
		else
			_minigame.reset();
	}

	runScript(kScriptModuleLoad , this, _pc);
	runScript(kScriptModuleStart, this, _pc);
	runScript(kScriptEnter      , this, _pc);

	unlockFrame();

	if (_minigame)
		_minigame->start();

	_area->runScript(kScriptEnter, _area.get(), _pc);
}

void Module::leaveArea() {
	_minigame.reset();

	if (_area) {
		_area->runScript(kScriptExit, _area.get(), _pc);

		_area->hide();

		runScript(kScriptExit, this, _pc);

		// After the OnExit scripts, so what they set on the area, the module
		// or the area's objects is kept for the next visit.
		_area->savePersistence();
	}
}

void Module::clickObject(Object *object) {
	if (getGlobalNumber("__player_restrict_mode") != 0)
		return;

	Object *currentTarget = _ingame->getTargetObject();
	if (currentTarget != object) {
		_ingame->setTargetObject(object);
		return;
	}

	bool attack = currentTarget->isEnemy() && !currentTarget->isDead();

	KotORBase::Action action;
	if (attack) {
		action.type = kActionAttackObject;
		action.range = 1.0f;
	} else if (object->getType() & kObjectTypeItem) {
		action.type = kActionPickUpItem;
		action.range = 1.5f;
	} else {
		action.type = kActionUseObject;
		action.range = 1.0f;
	}
	action.object = object;

	Creature *partyLeader = getPartyLeader();
	if (!partyLeader) {
		warning("Module::clickObject(): missing party leader");
		return;
	}
	partyLeader->clearActions();
	partyLeader->addAction(action);
}

void Module::useActionMenuOption(const ActionMenuOption &option, Object *target) {
	if (getGlobalNumber("__player_restrict_mode") != 0)
		return;

	Creature *leader = getPartyLeader();
	if (!leader || leader->isDead())
		return;

	switch (option.type) {
		case kActionMenuAttack:
		case kActionMenuFeat: {
			if (!target || target->isDead())
				return;

			// As clicking a hostile target; the feat applies to the next combat round.
			KotORBase::Action action(kActionAttackObject);
			action.object = target;
			action.range = 1.0f;

			leader->clearActions();
			if (option.type == kActionMenuFeat) {
				leader->setLastCombatFeatUsed(option.id);
				leader->queueCombatFeat(option.id);
			}
			leader->addAction(action);
			break;
		}

		case kActionMenuPower: {
			KotORBase::Action action(kActionCastSpell, option.id);
			action.object = target ? target : leader;

			leader->clearActions();
			leader->addAction(action);
			break;
		}

		case kActionMenuItemPower: {
			// An equipped item's power: free, and the item stays.
			KotORBase::Action action(kActionCastSpell, option.id);
			action.object = leader;
			action.cheat  = true;
			action.item   = option.itemTag;

			leader->clearActions();
			leader->addAction(action);
			break;
		}

		case kActionMenuBash: {
			Situated *situated = ObjectContainer::toSituated(target);
			if (!situated || !situated->canBeBashed())
				return;

			// Break it open with melee or ranged rounds (Creature::executeAttack()).
			KotORBase::Action action(kActionAttackObject);
			action.object = target;
			action.range  = leader->getMaxAttackRange();

			leader->clearActions();
			leader->addAction(action);
			break;
		}

		case kActionMenuSetMine: {
			if (!getInventoryOf(*leader).hasItem(option.itemTag))
				return;

			// Laid just ahead of the leader (ActionExecutor::executeSetTrap()).
			KotORBase::Action action(kActionSetTrap);
			action.item = option.itemTag;

			leader->clearActions();
			leader->addAction(action);
			break;
		}

		case kActionMenuDisarmMine:
		case kActionMenuRecoverMine: {
			if (!target)
				return;

			KotORBase::Action action(option.type == kActionMenuDisarmMine ? kActionDisableTrap : kActionRecoverTrap);
			action.object = target;
			action.range  = 1.0f;

			leader->clearActions();
			leader->addAction(action);
			break;
		}

		case kActionMenuOpenLock: {
			if (!target)
				return;

			KotORBase::Action action(kActionOpenLock);
			action.object = target;
			action.range = 1.0f;

			leader->addAction(action);
			break;
		}

		case kActionMenuItem: {
			// Items are used at once, so they wait for the game to be unpaused.
			const Common::UString tag = option.itemTag;
			const uint32_t leaderID = leader->getID();
			const uint32_t targetID = target ? target->getID() : leaderID;

			runWhenUnpaused([this, tag, leaderID, targetID]() {
				useActionMenuItem(tag, leaderID, targetID);
			});
			break;
		}

		default:
			return;
	}

	pauseGame(kPauseReasonActionMenuUsed);
}

void Module::useActionMenuItem(const Common::UString &tag, uint32_t userID, uint32_t targetID) {
	// The party shares the PC's inventory (as the inventory menu does).
	Creature *user = ObjectContainer::toCreature(ObjectMan.findObject(userID));
	if (!_pc || !user || user->isDead() || !_pc->getInventory().hasItem(tag))
		return;

	Object *target = ObjectContainer::toObject(ObjectMan.findObject(targetID));

	ItemActionResult result;
	if (target && (target != user)) {
		// A grenade, thrown at the target.
		if (target->isDead())
			return;

		float x, y, z;
		target->getPosition(x, y, z);
		result = throwGrenadeAt(*_pc, tag, *this, x, y, z);
	} else
		result = useInventoryItem(*user, *_pc, tag, this);

	if (!result.success && !result.message.empty())
		showFloatingText(user, result.message, 3.0f);
}

void Module::enterObject(Object *object) {
	_ingame->setHoveredObject(object);
}

void Module::showWorkbench() {
}

void Module::showJournal() {
}

void Module::signalEncounter(const Common::UString &UNUSED(id)) {
}

void Module::requestCreditSequence(bool transparentBackground) {
	_creditsRequested = true;
	_creditsTransparent = transparentBackground;
}

bool Module::isCreditSequenceInProgress() const {
	return _creditsRequested || _creditsRunning;
}

void Module::updateStatusSummary() {
	// Once play has been free for a moment: no conversation, cutscene or minigame
	const bool free = !_inDialog && !_cutsceneMode && _playerInputEnabled && !_minigame &&
	                  !_deathSequence.isActive() && _running && !_exit;

	if (!_statusSummary.isPending() || !free) {
		_statusSummaryWait = 0.0f;
		return;
	}

	_statusSummaryWait += _frameTime;
	if (_statusSummaryWait < StatusSummary::kShowDelay)
		return;

	_statusSummaryWait = 0.0f;

	// The summary's rows light their HUD icons (as KotOR.js).
	_hudNotifications.enableForRows(_statusSummary.getRows([](uint32_t) { return Common::UString(); }));

	showStatusSummary();
	_statusSummary.reset();

	runAfterStatusSummary();
}

/** Run a script of the game's, if it has it. */
static void runGameScript(const Common::UString &script, Aurora::NWScript::Object *owner,
                          Aurora::NWScript::Object *triggerer) {
	if (ResMan.hasResource(script, Aurora::kFileTypeNCS))
		ScriptContainer::runScript(script, owner, triggerer);
}

/** Set once the level-up prompt has run. */
static const char * const kGlobalLevelDialogFired = "000_Level_Dlg_Fired";

void Module::runAfterStatusSummary() {
	if (!_area || !_pc)
		return;

	runGameScript("k_align_movie", _area.get(), _pc);

	if (!_pc || !canLevelUp(*_pc) || (getGlobalNumber(kGlobalLevelDialogFired) != 0))
		return;

	setGlobalNumber(kGlobalLevelDialogFired, 1);
	runGameScript("k_level_dlg", _area.get(), _pc);
}

void Module::updateHUDNotifications(float dt) {
	_hudNotifications.update(dt);

	if (_hudNotifications.takeSound())
		::Engines::playSound("gui_quest", Sound::kSoundTypeSFX);

	if (!_ingame)
		return;

	for (int i = 0; i < kHUDIconCount; i++) {
		const HUDIcon icon = static_cast<HUDIcon>(i);
		_ingame->getHUD().setNotificationIconShown(getHUDIconTag(icon), _hudNotifications.isShown(icon),
		                                           _hudNotifications.getPulseAlpha());
	}
}

void Module::showStatusSummary() {
	for (const StatusSummaryRow &row : _statusSummary.getRows(
			[](uint32_t strRef) { return TalkMan.getString(strRef); }))
		debugC(Common::kDebugEngineLogic, 1, "Status summary: row %d \"%s\"", (int)row.row, row.text.c_str());
}

void Module::processCreditSequence() {
	if (!_creditsRequested || _creditsRunning)
		return;

	_creditsRequested = false;

	if (EventMan.quitRequested())
		return;

	_creditsRunning = true;
	showCredits(_creditsTransparent);
	_creditsRunning = false;
}

void Module::shakeCamera(float duration, float intensity) {
	_cameraController.shake(duration, intensity);
}

void Module::runCinematicBeat(float duration) {
	if (duration <= 0.0f)
		return;

	updateFrameTimestamp();
	float elapsed = 0.0f;

	while (elapsed < duration && isRunning() && !EventMan.quitRequested()) {
		const uint32_t now = SDL_GetTicks();
		_frameTime = CLIP((now - _prevTimestamp) / 1000.f, 0.0f, 0.25f);
		_prevTimestamp = now;
		elapsed += _frameTime;

		lockFrame();

		if (_area)
			_area->processCreaturesActions(_frameTime);

		_cameraController.processRotation(_frameTime);
		_cameraController.processMovement(_frameTime);
		updateSoundListener();

		if (_ingame && !_inDialog)
			_ingame->getHUD().update(_frameTime);

		unlockFrame();
		EventMan.delay(10);
	}

	updateFrameTimestamp();
}

void Module::playMovie(const Common::UString &resRef, bool allowSkip) {
	if (resRef.empty())
		return;

	debugC(Common::kDebugEngineLogic, 1, "Playing Movie: %s (allowSkip: %d)", resRef.c_str(), allowSkip ? 1 : 0);

	// A script may start a movie while the world update holds the frame lock
	// (OnEnter scripts, actions). Release it, or the movie wouldn't advance.
	// The game thread waits for the movie, so nothing changes the world meanwhile.
	const uint32_t locksHeld = _frameLocksHeld;
	for (uint32_t i = 0; i < locksHeld; i++)
		GfxMan.unlockFrame();

	_moviePlaying = true;
	const int videoEffect = getGlobalNumber("__video_effect");
	try {
		::Engines::playVideo(resRef, allowSkip, videoEffect >= 0 ? videoEffect : -1);
	} catch (...) {
		_moviePlaying = false;
		for (uint32_t i = 0; i < locksHeld; i++)
			GfxMan.lockFrame();
		updateFrameTimestamp();
		throw;
	}
	_moviePlaying = false;

	for (uint32_t i = 0; i < locksHeld; i++)
		GfxMan.lockFrame();

	// The movie took a while; don't feed that time into the next frame.
	updateFrameTimestamp();
}

void Module::lockFrame() {
	GfxMan.lockFrame();
	_frameLocksHeld++;
}

void Module::unlockFrame() {
	assert(_frameLocksHeld > 0);
	_frameLocksHeld--;
	GfxMan.unlockFrame();
}

bool Module::isMoviePlaying() const {
	return _moviePlaying;
}

void Module::queueMovie(const Common::UString &resRef) {
	if (!resRef.empty())
		_movieQueue.push_back(resRef);
}

void Module::playMovieQueue(bool canSkip) {
	debugC(Common::kDebugEngineLogic, 1, "PlayMovieQueue (canSkip: %d, count: %zu)",
	       canSkip ? 1 : 0, _movieQueue.size());

	while (!_movieQueue.empty() && !EventMan.quitRequested()) {
		Common::UString movie = _movieQueue.front();
		_movieQueue.erase(_movieQueue.begin());
		playMovie(movie, canSkip);
	}
}

void Module::cameraTransitionToTarget(const Common::UString &tag, float duration) {
	Object *obj = _area ? _area->getObjectByTag(tag) : nullptr;
	if (!obj)
		return;

	_cameraController.enterCinematicMode();
	_cameraController.setCinematicFocus(obj);
	_cameraController.cameraTransitionToTarget(duration);
}

void Module::leaveObject(Object *UNUSED(object)) {
	_ingame->setHoveredObject(0);
}

void Module::addEvent(const Events::Event &event) {
	_eventQueue.push_back(event);
}

void Module::processEventQueue() {
	if (!isRunning())
		return;

	replaceModule();

	if (!isRunning())
		return;

	uint32_t now = SDL_GetTicks();
	_frameTime = CLIP((now - _prevTimestamp) / 1000.f, 0.0f, 0.25f);
	_prevTimestamp = now;

	// The party has fallen: the world slows down as the screen fades.
	_frameTime *= updateDeathSequence();

	// Keep the timer pending while a dialog or cutscene runs, so input is
	// restored once it ends instead of staying disabled for good.
	if (_noClicksUntil != 0 && EventMan.getTimestamp() >= _noClicksUntil &&
	    !_cutsceneMode && !_inDialog) {
		_noClicksUntil = 0;
		setPlayerInputEnabled(true);
	}

	handleEvents();

	// A save was just loaded from the menu: the old world must not run another
	// frame (scripts, deaths, destruction) on top of the loaded state.
	if (_loadingSavedGame && !_newModule.empty())
		return;

	// Conversations, cutscenes and minigames never run paused.
	const PauseBlockers pauseBlockers = getPauseBlockers();
	if (_pause.isPaused() && pauseBlockers.any())
		unpauseGame();

	// While paused, the world stands still: no actions, combat rounds,
	// heartbeats, effects, script timers or movement. The camera, the HUD
	// and the player's orders (queued for later) still work.
	const bool worldFrozen = _pause.isWorldFrozen(pauseBlockers);

	// The game clock (encounter timers, the saved play time) stands still too.
	if (!worldFrozen)
		_playTime += _frameTime;

	if (!worldFrozen) {
		runUnpauseCommands();
		handleActions();
		processQueuedUserDefinedEvents();

		_roundController.update();
		_area->handleCreaturesDeath();

		if (_deathSequence.isFadedOut() && !_inDialog) {
			finishDeathSequence();
			if (!isRunning() || (_loadingSavedGame && !_newModule.empty()))
				return;
		}

		// Run NPC and party combat AI before executing movement/actions.
		updateCombatAI();

		updatePartyRevival();
	}

	lockFrame();

	if (!worldFrozen) {
		_area->processCreaturesActions(_frameTime);
		_area->updateEncounters();
	}

	if (!_minigame) {
		_cameraController.processRotation(_frameTime);

		if (!_cameraController.isFlyCamera() && !worldFrozen)
			_partyLeaderController.processMovement(_frameTime);

		_cameraController.processMovement(_frameTime);
	}

	updateSoundListener();

	// Emit real-time colored point lights for visible creatures wielding ignited lightsabers.
	if (_area) {
		std::vector<Graphics::GraphicsManager::WorldPointLight> dynamicLights;
		for (Creature *c : _area->getCreatures()) {
			if (!c || c->isDead() || !c->isVisible() || !c->hasLightsaberEquipped())
				continue;

			const Item *saber = c->getEquipedItem(kInventorySlotRightWeapon);
			if (!saber || (saber->getBaseItem() != kBaseItemLightsaber &&
			               saber->getBaseItem() != kBaseItemDoubleLightsaber &&
			               saber->getBaseItem() != kBaseItemShortLightsaber)) {
				saber = c->getEquipedItem(kInventorySlotLeftWeapon);
			}

			float r = c->isEnemy() ? 0.90f : 0.25f;
			float g = c->isEnemy() ? 0.12f : 0.55f;
			float b = c->isEnemy() ? 0.12f : 0.95f;
			if (saber) {
				switch (saber->getModelVariation()) {
				case 1: r = 0.22f; g = 0.55f; b = 0.98f; break; // Blue
				case 2: r = 0.95f; g = 0.12f; b = 0.12f; break; // Red
				case 3: r = 0.18f; g = 0.92f; b = 0.28f; break; // Green
				case 4: r = 0.96f; g = 0.86f; b = 0.18f; break; // Yellow
				case 5: r = 0.72f; g = 0.25f; b = 0.96f; break; // Violet
				case 6: r = 0.98f; g = 0.48f; b = 0.12f; break; // Orange
				case 7: r = 0.20f; g = 0.92f; b = 0.95f; break; // Cyan
				case 8: r = 0.82f; g = 0.88f; b = 0.95f; break; // Silver
				default: break;
				}
			}

			float cx = 0.0f, cy = 0.0f, cz = 0.0f;
			c->getPosition(cx, cy, cz);
			Graphics::GraphicsManager::WorldPointLight pl;
			pl.x = cx;
			pl.y = cy;
			pl.z = cz + 1.25f;
			pl.r = r * 0.65f;
			pl.g = g * 0.65f;
			pl.b = b * 0.65f;
			pl.radius = 5.5f;
			dynamicLights.push_back(pl);
		}
		_area->collectDynamicVisualEffectLights(dynamicLights);
		GfxMan.setDynamicWorldPointLights(dynamicLights);
	}

	if (!_minigame) {
		updateSelection();

		if (!_inDialog) {
			_ingame->getHUD().update(_frameTime);
			updateHUDNotifications(_frameTime);
		}
	}

	unlockFrame();

	// The minigame drives the player and the camera (it runs scripts: outside the frame lock).
	if (_minigame && !_inDialog)
		_minigame->update(_frameTime);

	if (_workbenchRequested) {
		_workbenchRequested = false;
		showWorkbench();
	}

	processCreditSequence();
	collectPazaakCards();
	updateStatusSummary();

	if (!worldFrozen) {
		onFrameUpdate(_frameTime);

		handleDelayedInteractions();

		if (_area)
			_area->processPendingDestruction();

		updateAutoPause();
	}

	processTutorialWindows();
	processAutoSave();
}

void Module::requestAutoSave() {
	if (!ConfigMan.getBool("autosave", true))
		return;

	_autoSavePending = true;
}

void Module::processAutoSave() {
	// Scripts request autosaves while a transition, dialog or cutscene may
	// still be in progress; wait until the world is in a stable state.
	if (!_autoSavePending || !_area || !_pc || _inDialog || _cutsceneMode || isMoviePlaying())
		return;

	_autoSavePending = false;

	const Common::UString slot = Common::FilePath::normalize(
		ConfigMan.getString("path") + "/saves/000001 - AUTOSAVE");

	try {
		saveGame(slot, "Auto Save");
	} catch (Common::Exception &e) {
		e.add("Autosave failed");
		printException(e, "WARNING: ");
	}
}

void Module::setSavedNPCStates(const std::map<int, CreatureInfo> &states) {
	_npcStates = states;
}

void Module::setSavedPCInfo(const CreatureInfo &info) {
	_pcInfo = info;
}

void Module::setSavedPartyState(const std::map<int, Common::UString> &availableNPCs,
                                const std::vector<SavedPartyMemberState> &members,
                                int leaderIndex) {
	_savedAvailableNPCs = availableNPCs;
	_savedPartyMembers = members;
	_savedPartyLeaderIndex = leaderIndex;
	_hasSavedPartyState = !members.empty();
}

bool Module::isGrenadeTargeting() const {
	return _grenadeTargetingActive;
}

void Module::beginGrenadeTargeting(const Common::UString &itemTag) {
	_grenadeItemTag = itemTag;
	_grenadeTargetingActive = !itemTag.empty();
}

void Module::cancelGrenadeTargeting() {
	_grenadeTargetingActive = false;
	_grenadeItemTag.clear();
	_ingame->hideGrenadeReticle();
}

bool Module::handleGrenadeTargetingClick(int screenX, int screenY) {
	if (!_grenadeTargetingActive || _grenadeItemTag.empty() || !_area)
		return false;

	Creature *pc = getPC();
	if (!pc || !pc->getInventory().hasItem(_grenadeItemTag)) {
		cancelGrenadeTargeting();
		return true;
	}

	float x, y, z;
	if (!_area->getGroundPointAtScreen(screenX, screenY, x, y, z)) {
		playSound("gui_actuse");
		return true;
	}

	const ItemActionResult result = throwGrenadeAt(*pc, _grenadeItemTag, *this, x, y, z);
	cancelGrenadeTargeting();

	if (result.success)
		_area->addToObjectMap(getPartyLeader());

	return true;
}

void Module::saveGame(const Common::UString &slot, const Common::UString &name) {
	if (slot.empty())
		throw Common::Exception("Module::saveGame(): empty save slot path");

	if (_pc)
		_pcInfo = _pc->buildSavedState();

	if (_area) {
		setMapExplored(_area->getResRef(), _area->getMapExplored());
		_area->savePersistence();
	}

	Common::FilePath::createDirectories(slot);

	const Common::UString nfoPath = Common::FilePath::normalize(slot + "/savenfo.res");
	Aurora::GFF3Writer nfoWriter(MKTAG('N', 'F', 'O', ' '));
	Aurora::GFF3WriterStructPtr nfoRoot = nfoWriter.getTopLevel();
	nfoRoot->addExoString("SAVEGAMENAME", name);
	nfoRoot->addExoString("LASTMODULE", _module);
	nfoRoot->addUint32("TIMEPLAYED", static_cast<uint32_t>(_playTime));
	Common::UString areaLabel;
	if (_area) {
		areaLabel = _area->getName();
		if (areaLabel.empty())
			areaLabel = _area->getResRef();
	}
	nfoRoot->addExoString("AREANAME", areaLabel);

	Creature *pc = getPC();
	nfoRoot->addExoString("PCNAME", pc ? pc->getTag() : Common::UString(""));

	Common::WriteFile nfoFile(nfoPath);
	nfoWriter.write(nfoFile);

	// SetMinOneHP on the PC lasts while the save is in this module (the
	// Endar Spire keeps the PC alive this way). It isn't carried to other
	// modules: the PC is rebuilt from its character record there.
	setGlobalBoolean("__pc_min1hp", pc && pc->getMinOneHitPoints());

	Common::MemoryWriteStreamDynamic globalsMem(true);
	{
		Aurora::GFF3Writer globalsWriter(MKTAG('G', 'V', 'A', 'R'));
		saveState(*globalsWriter.getTopLevel());
		globalsWriter.write(globalsMem);
	}

	Common::MemoryWriteStreamDynamic partyMem(true);
	{
		Aurora::GFF3Writer partyWriter(MKTAG('P', 'T', 'A', 'B'));
		Aurora::GFF3WriterStructPtr partyRoot = partyWriter.getTopLevel();
		if (pc) {
			partyRoot->addExoString("PT_PCNAME", pc->getTag());
			partyRoot->addUint32("PT_GOLD", pc->getInventory().getGold());
			Aurora::GFF3WriterStructPtr pcState = partyRoot->addStruct("PT_PC_STATE");
			_pcInfo.save(*pcState);

			// Who the PC is (not stored in the CreatureInfo), so a load
			// rebuilds the same character rather than a random one.
			if (_chargenInfo) {
				Aurora::GFF3WriterStructPtr identity = partyRoot->addStruct("PT_PC_IDENTITY");
				identity->addExoString("Name", _chargenInfo->getName());
				identity->addUint32("Gender", static_cast<uint32_t>(_chargenInfo->getGender()));
				identity->addSint32("Class", static_cast<int32_t>(_chargenInfo->getClass()));
				identity->addSint32("Skin", static_cast<int32_t>(_chargenInfo->getSkin()));
				identity->addSint32("Face", static_cast<int32_t>(_chargenInfo->getFace()));
			}
		}

		Aurora::GFF3WriterListPtr availList = partyRoot->addList("PT_AVAIL_NPCS");
		for (const auto &entry : _partyController.getAvailableNPCs()) {
			Aurora::GFF3WriterStructPtr avail = availList->addStruct();
			avail->addSint32("Index", entry.first);
			avail->addResRef("NPCResRef", entry.second);
		}

		// Progression of every companion met so far, including benched and Ebon Hawk crew.
		for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
			const std::pair<int, Creature *> &member = _partyController.getPartyMemberByIndex(static_cast<int>(i));
			if (member.second)
				rememberNPCState(member.first, *member.second);
		}
		if (_area) {
			for (Creature *c : _area->getCreatures()) {
				if (!c || !c->isRosterSpawn() || _partyController.isObjectPartyMember(c))
					continue;
				const Common::UString &resRef = c->getTemplateResRef();
				for (const auto &avail : _partyController.getAvailableNPCs()) {
					if (avail.second.equalsIgnoreCase(resRef) && !isNPCPartyMember(avail.first)) {
						rememberNPCState(avail.first, *c);
						break;
					}
				}
			}
		}

		Aurora::GFF3WriterListPtr npcStates = partyRoot->addList("PT_NPC_STATES");
		for (const auto &entry : _npcStates) {
			Aurora::GFF3WriterStructPtr npcState = npcStates->addStruct();
			npcState->addSint32("Index", entry.first);
			entry.second.save(*npcState->addStruct("CreatureState"));
		}

		Aurora::GFF3WriterListPtr membersList = partyRoot->addList("PT_MEMBERS");
		for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
			const std::pair<int, Creature *> &member = _partyController.getPartyMemberByIndex(static_cast<int>(i));
			Aurora::GFF3WriterStructPtr memberStruct = membersList->addStruct();
			memberStruct->addSint32("NPCSlot", member.first);
			if (member.first != -1 && member.second) {
				memberStruct->addResRef("TemplateResRef", member.second->getTemplateResRef());
				Aurora::GFF3WriterStructPtr state = memberStruct->addStruct("CreatureState");
				member.second->buildSavedState().save(*state);
			}
		}
		partyRoot->addUint32("PT_LEADER_INDEX", 0);
		_pazaakCollection.save(*partyRoot);
		partyWriter.write(partyMem);
	}

	Common::MemoryWriteStreamDynamic moduleSavMem(true);
	{
		const uint32_t innerCount = _area ? 2U : 1U;
		Aurora::ERFWriter moduleErf(MKTAG('M', 'O', 'D', ' '), innerCount, moduleSavMem,
		                            Aurora::ERFWriter::kERFVersion22);

		Common::MemoryWriteStreamDynamic ifoMem(true);
		{
			Aurora::GFF3Writer ifoWriter(MKTAG('I', 'F', 'O', ' '));
			Aurora::GFF3WriterStructPtr ifoRoot = ifoWriter.getTopLevel();
			ifoRoot->addResRef("Mod_Tag", _tag);
			ifoRoot->addLocString("Mod_Name", _ifo.getName());
			ifoRoot->addResRef("Mod_Entry_Area", _ifo.getEntryArea());

			if (pc) {
				Aurora::GFF3WriterListPtr playerList = ifoRoot->addList("Mod_PlayerList");
				Aurora::GFF3WriterStructPtr player = playerList->addStruct();
				player->addUint32("Gender", static_cast<uint32_t>(pc->getGender()));
				float x = 0.0f, y = 0.0f, z = 0.0f;
				pc->getPosition(x, y, z);
				player->addDouble("XPosition", x);
				player->addDouble("YPosition", y);
				player->addDouble("ZPosition", z);
				player->addResRef("ObjectId", pc->getTag());
			}

			ifoWriter.write(ifoMem);
		}

		Common::MemoryReadStream ifoStream(ifoMem.getData(), ifoMem.size());
		moduleErf.add("Module", Aurora::kFileTypeIFO, ifoStream);

		if (_area) {
			// Every visited area's object state (the current one was refreshed
			// above), so containers, doors and object locals elsewhere survive.
			Common::MemoryWriteStreamDynamic areaMem(true);
			Aurora::GFF3Writer areaWriter(MKTAG('G', 'F', 'F', ' '));
			Aurora::GFF3WriterListPtr areaList = areaWriter.getTopLevel()->addList("AreaObjectList");
			for (const auto &entry : _areaObjectSaves) {
				if (!entry.second)
					continue;

				Aurora::GFF3WriterStructPtr areaEntry = areaList->addStruct();
				areaEntry->addExoString("Key", entry.first);
				copyObjectSaveFields(entry.second->getTopLevel(), *areaEntry);
			}
			areaWriter.write(areaMem);

			Common::MemoryReadStream areaStream(areaMem.getData(), areaMem.size());
			moduleErf.add("areastate", Aurora::kFileTypeRES, areaStream);
		}
	}

	const Common::UString savPath = Common::FilePath::normalize(slot + "/SAVEGAME.sav");
	Common::WriteFile savFile(savPath);
	Aurora::ERFWriter savErf(MKTAG('S', 'A', 'V', ' '), 4, savFile, Aurora::ERFWriter::kERFVersion22);

	Common::MemoryReadStream globalsStream(globalsMem.getData(), globalsMem.size());
	savErf.add("GLOBALVARS", Aurora::kFileTypeRES, globalsStream);

	Common::MemoryReadStream partyStream(partyMem.getData(), partyMem.size());
	savErf.add("partytable", Aurora::kFileTypeRES, partyStream);

	Common::MemoryReadStream moduleSavStream(moduleSavMem.getData(), moduleSavMem.size());
	savErf.add(_module, Aurora::kFileTypeSAV, moduleSavStream);

	// Faction reputations, in the original's REPUTE.fac format.
	Common::MemoryWriteStreamDynamic reputeMem(true);
	{
		Aurora::GFF3Writer reputeWriter(MKTAG('F', 'A', 'C', ' '));
		ReputationMan.save(*reputeWriter.getTopLevel());
		reputeWriter.write(reputeMem);
	}

	Common::MemoryReadStream reputeStream(reputeMem.getData(), reputeMem.size());
	savErf.add("repute", Aurora::kFileTypeFAC, reputeStream);

	info("Game saved to %s", slot.c_str());
}

void Module::updateFrameTimestamp() {
	_prevTimestamp = EventMan.getTimestamp();
}

void Module::handleEvents() {
	for (EventQueue::const_iterator event = _eventQueue.begin(); event != _eventQueue.end(); ++event) {
		// Handle console
		if (_console->isVisible()) {
			_console->processEvent(*event);
			continue;
		}

		// Conversation/cutscene
		if (_inDialog) {
			getConversationGUI().addEvent(*event);
			continue;
		}

		// The party has fallen: any key or click hurries the fade.
		if (_deathSequence.isActive()) {
			if ((event->type == Events::kEventKeyDown) || (event->type == Events::kEventMouseDown))
				if (_deathSequence.hurry())
					applyDeathFade();
			continue;
		}

		// Player input disabled (Cutscene mode)
		if (!_playerInputEnabled) {
			if (event->type == Events::kEventKeyDown && event->key.keysym.sym == SDLK_ESCAPE)
				showMenu();
			continue;
		}

		if (_grenadeTargetingActive) {
			if (event->type == Events::kEventMouseMove) {
				_ingame->updateGrenadeReticle(event->motion.x, event->motion.y);
				continue;
			}

			if (event->type == Events::kEventMouseUp &&
			    event->button.button == SDL_BUTTON_LMASK) {
				if (handleGrenadeTargetingClick(event->button.x, event->button.y))
					continue;
			}

			if (event->type == Events::kEventKeyDown &&
			    event->key.keysym.sym == SDLK_ESCAPE) {
				cancelGrenadeTargeting();
				continue;
			}
		}

		if (event->type == Events::kEventKeyDown) {
			// Quick Save (F4) & Quick Load (F5)
			if (event->key.keysym.sym == SDLK_F4) {
				if (_pc && !_inDialog && !_pc->isInCombat()) {
					const Common::UString slot = Common::FilePath::normalize(
						ConfigMan.getString("path") + "/saves/000000 - QUICKSAVE");
					try {
						saveGame(slot, "Quick Save");
						playSound("gui_actuse");
						showFloatingText(_pc, "Quick Saved");
					} catch (Common::Exception &e) {
						warning("Quick save failed: %s", e.what());
						showFloatingText(_pc, "Quick Save Failed");
					}
				} else if (_pc) {
					showFloatingText(_pc, "Cannot Save Now");
				}
				continue;
			}
			if (event->key.keysym.sym == SDLK_F5) {
				const Common::UString slot = Common::FilePath::normalize(
					ConfigMan.getString("path") + "/saves/000000 - QUICKSAVE");
				if (Common::FilePath::isDirectory(slot)) {
					_game.loadGame(slot);
				} else if (_pc) {
					showFloatingText(_pc, "No Quick Save");
				}
				continue;
			}

			// Menu
			if (event->key.keysym.sym == SDLK_ESCAPE) {
				showMenu();
				continue;
			}

			// Console
			if ((event->key.keysym.sym == SDLK_d) && (event->key.keysym.mod & KMOD_CTRL)) {
				_console->show();
				continue;
			}

			// Pause (the minigames use Space to fire)
			if ((event->key.keysym.sym == SDLK_SPACE) && !_minigame) {
				if (!event->key.repeat)
					toggleGamePaused();
				continue;
			}

			// Solo mode (V) and Stealth mode (G)
			if (!_minigame && !(event->key.keysym.mod & (KMOD_CTRL | KMOD_ALT))) {
				if (event->key.keysym.sym == SDLK_v) {
					if (!event->key.repeat)
						toggleSoloMode();
					continue;
				}
				if (event->key.keysym.sym == SDLK_g) {
					if (!event->key.repeat)
						toggleLeaderStealth();
					continue;
				}
			}
		}

		// A minigame takes all the input the menu and console don't.
		if (_minigame) {
			_minigame->handleEvent(*event);
			continue;
		}

		if (_partyController.handleEvent(*event))
			continue;

		// Camera runs before party leader movement so first-person mode exits
		// cleanly on W/S/Up/Down (returning false) and flycam captures WASD.
		if (_cameraController.handleEvent(*event))
			continue;

		if (_partyLeaderController.handleEvent(*event))
			continue;

		_area->addEvent(*event);
		_ingame->addEvent(*event);
	}

	_eventQueue.clear();

	if (_inDialog) {
		// A pause whose ActionResumeConversation never comes (the actor died,
		// got stuck, ...) must not hold the conversation forever.
		if (_conversationPausedSince != 0 &&
		    EventMan.getTimestamp() - _conversationPausedSince > 15000) {
			warning("Conversation paused for too long; resuming");
			_conversationPausedSince = 0;
		}

		DialogGUI &conversation = getConversationGUI();
		conversation.processEventQueue();
		if (_conversationPausedSince == 0)
			conversation.update(_frameTime);
		if (!conversation.isConversationActive()) {
			_conversationPausedSince = 0;
			conversation.hide();
			if (!_minigame)
				_ingame->show();
			_inDialog = false;
			resetToOrbit();
			updateFrameTimestamp();
		}
	} else {
		_area->processEventQueue();
		_ingame->processEventQueue();
	}
}

Common::UString Module::getMinimapMapId() const {
	if (_module.contains('_'))
		return _module.substr(++_module.findFirst("_"), _module.end());

	return _module.substr(_module.getPosition(3), _module.end());
}

void Module::initMinimap() {
	int northAxis = _area->getNorthAxis();

	float mapPt1X, mapPt1Y, mapPt2X, mapPt2Y;
	_area->getMapPoint1(mapPt1X, mapPt1Y);
	_area->getMapPoint2(mapPt2X, mapPt2Y);

	float worldPt1X, worldPt1Y, worldPt2X, worldPt2Y;
	_area->getWorldPoint1(worldPt1X, worldPt1Y);
	_area->getWorldPoint2(worldPt2X, worldPt2Y);

	_ingame->setMinimap(getMinimapMapId(), northAxis,
	                    worldPt1X, worldPt1Y, worldPt2X, worldPt2Y,
	                    mapPt1X, mapPt1Y, mapPt2X, mapPt2Y);
}

void Module::updateMinimap() {
	Creature *leader = _partyController.getPartyLeader();
	if (!leader)
		return;

	float x, y, _;
	leader->getPosition(x, y, _);

	if (_area && _area->revealMapNear(x, y))
		setMapExplored(_area->getResRef(), _area->getMapExplored());

	_ingame->setPosition(x, y);
	_ingame->setRotation(Common::rad2deg(_cameraController.getYaw()));

	if (_area)
		_ingame->updateMinimapExplored(_area->getMapExplored());

	_ingame->updateMinimapMapPins(collectMapPins());
}

std::vector<MapPin> Module::getMapPins() const {
	return collectMapPins();
}

std::vector<MapPin> Module::collectMapPins() const {
	std::vector<MapPin> pins;

	std::unique_ptr<Aurora::NWScript::ObjectSearch> search(findObjectsByType(kObjectTypeWaypoint));
	while (search->get()) {
		Waypoint *waypoint = ObjectContainer::toWaypoint(search->next());
		if (!waypoint || !waypoint->enabledMapNote())
			continue;

		float x = 0.0f;
		float y = 0.0f;
		float z = 0.0f;
		waypoint->getPosition(x, y, z);
		pins.push_back({ x, y, waypoint->getMapNote() });
	}

	return pins;
}

void Module::updateSoundListener() {
	const float *position = CameraMan.getPosition();
	SoundMan.setListenerPosition(position[0], position[1], position[2]);
	const float *orientation = CameraMan.getOrientation();
	SoundMan.setListenerOrientation(orientation[0], orientation[1], orientation[2], 0.0f, 1.0f, 0.0f);
}

void Module::updateSelection() {
	if (_inDialog)
		return;

	_ingame->updateSelection();
}

void Module::handleDelayedInteractions() {
	if (_delayedContainer) {
		Object *container = _delayedContainer;
		_delayedContainer = nullptr;
		openContainer(container);
	}
	if (_delayedConversation) {
		std::unique_ptr<DelayedConversation> conversation = std::move(_delayedConversation);
		startConversation(conversation->name, conversation->owner);
	}
}

void Module::openContainer(Object *container) {
	Placeable *placeable = ObjectContainer::toPlaceable(container);
	Creature *corpse = ObjectContainer::toCreature(container);
	if (!placeable && !corpse)
		return;

	_cameraController.stopMovement();
	_partyLeaderController.clearUserInput();
	_partyLeaderController.stopMovement();

	_ingame->hideSelection();

	// A corpse shows only its loot; what changed there is applied to it after.
	const Inventory lootBefore = corpse ? corpse->buildLoot() : Inventory();
	Inventory loot = lootBefore;

	const std::vector<InventoryDisturbance> moved =
		_ingame->showContainer(placeable ? placeable->getInventory() : loot);

	if (corpse)
		corpse->applyLootChanges(lootBefore, loot);

	// OnInventoryDisturbed for each item taken or given, then OnClosed.
	Object *owner = placeable ? static_cast<Object *>(placeable) : static_cast<Object *>(corpse);
	const uint32_t ownerID = owner->getID();
	for (const InventoryDisturbance &disturbance : moved) {
		// The script may destroy the container.
		if (ObjectMan.findObject(ownerID) != owner)
			break;

		signalInventoryDisturbed(*owner, disturbance);
	}

	if (placeable && (ObjectMan.findObject(ownerID) == owner))
		placeable->close(_pc);

	updateFrameTimestamp();
}

void Module::signalInventoryDisturbed(Object &container, const InventoryDisturbance &disturbance) {
	// The item object scripts see: where the item now is.
	Item *item = nullptr;
	if (disturbance.type == kInventoryDisturbTypeRemoved) {
		if (_pc)
			item = _pc->addScriptItem(disturbance.item);
	} else if (Placeable *placeable = ObjectContainer::toPlaceable(&container)) {
		item = placeable->addScriptItem(disturbance.item);
	} else if (Creature *creature = ObjectContainer::toCreature(&container)) {
		item = creature->addScriptItem(disturbance.item);
	}

	container.setInventoryDisturbance(disturbance.type, item);
	container.runScript(kScriptDisturbed, &container, _pc);
}

void Module::notifyCombatRoundBegan(int UNUSED(round)) {
	if (!_area)
		return;

	for (auto &c : _area->getCreatures()) {
		if (c->isDead())
			continue;

		// Stunned / paralysed / asleep / knocked down: no attack this round.
		if (c->isIncapacitated()) {
			c->setAttemptedAttackTarget(nullptr);
			continue;
		}

		if (!c->isPC())
			c->updateCombatAI();

		if (!c->isInCombat())
			continue;

		Object *target = c->getAttackTarget();
		if (target && target->isDead()) {
			// Never swing at a corpse; the AI picks a new target.
			c->cancelCombat();
			c->setAttemptedAttackTarget(nullptr);
			continue;
		}

		if (!target || c->getDistanceTo(target) > (c->getMaxAttackRange() +
		                (ObjectContainer::toSituated(target) ? BashRules::kExtraReach : 0.0f))) {
			// Still allow enemy Force users to heal or cast ranged Force powers even if out of melee reach.
			if (!c->isPC() && c->isEnemy() && !c->getCurrentAction() &&
			    c->getForcePoints() > 0 && !c->getCreatureInfo().getForcePowers().empty() &&
			    target && !target->isDead() && c->getDistanceTo(target) <= 18.0f &&
			    _area->hasLineOfSight(c, target)) {
				const int fp = c->getForcePoints();
				const bool wounded = (c->getMaxHitPoints() > 0) &&
				                     (c->getCurrentHitPoints() * 100 < c->getMaxHitPoints() * 45);
				int chosenSpell = -1;
				Object *spellTarget = target;
				try {
					const Aurora::TwoDAFile &spells = TwoDAReg.get2DA("spells");
					std::vector<int> offensive;
					for (uint32_t powerId : c->getCreatureInfo().getForcePowers()) {
						if (powerId >= spells.getRowCount())
							continue;
						const Aurora::TwoDARow &row = spells.getRow(powerId);
						if (row.getString("impactscript").empty())
							continue;
						const int cost = row.getInt("forcepoints");
						if (cost > fp)
							continue;
						const bool hostile = row.getInt("hostilesetting") != 0;
						const Common::UString lbl = row.getString("label").toLower();
						if (wounded && !hostile && (lbl.contains("heal") || lbl.contains("cure"))) {
							chosenSpell = static_cast<int>(powerId);
							spellTarget = c;
							break;
						}
						if (hostile)
							offensive.push_back(static_cast<int>(powerId));
					}
					if (chosenSpell < 0 && !offensive.empty() && RNG.getNext(0, 100) < 35)
						chosenSpell = offensive[RNG.getNext(0, static_cast<int>(offensive.size()))];
				} catch (...) {
				}
				if (chosenSpell >= 0) {
					::Engines::KotORBase::Action cast(kActionCastSpell, chosenSpell);
					cast.object = spellTarget;
					c->addAction(cast);
					c->setAttemptedAttackTarget(nullptr);
				}
			}
			continue;
		}

		// Enemy Force users in weapon range also weave Force healing and offensive powers between strikes.
		if (!c->isPC() && c->isEnemy() && !c->getCurrentAction() &&
		    c->getForcePoints() > 0 && !c->getCreatureInfo().getForcePowers().empty()) {
			const int fp = c->getForcePoints();
			const bool wounded = (c->getMaxHitPoints() > 0) &&
			                     (c->getCurrentHitPoints() * 100 < c->getMaxHitPoints() * 45);
			int chosenSpell = -1;
			Object *spellTarget = target;
			try {
				const Aurora::TwoDAFile &spells = TwoDAReg.get2DA("spells");
				std::vector<int> offensive;
				for (uint32_t powerId : c->getCreatureInfo().getForcePowers()) {
					if (powerId >= spells.getRowCount())
						continue;
					const Aurora::TwoDARow &row = spells.getRow(powerId);
					if (row.getString("impactscript").empty())
						continue;
					const int cost = row.getInt("forcepoints");
					if (cost > fp)
						continue;
					const bool hostile = row.getInt("hostilesetting") != 0;
					const Common::UString lbl = row.getString("label").toLower();
					if (wounded && !hostile && (lbl.contains("heal") || lbl.contains("cure"))) {
						chosenSpell = static_cast<int>(powerId);
						spellTarget = c;
						break;
					}
					if (hostile)
						offensive.push_back(static_cast<int>(powerId));
				}
				if (chosenSpell < 0 && !offensive.empty() && RNG.getNext(0, 100) < 28)
					chosenSpell = offensive[RNG.getNext(0, static_cast<int>(offensive.size()))];
			} catch (...) {
			}
			if (chosenSpell >= 0) {
				::Engines::KotORBase::Action cast(kActionCastSpell, chosenSpell);
				cast.object = spellTarget;
				c->addAction(cast);
				c->setAttemptedAttackTarget(nullptr);
				continue;
			}
		}

		c->setAttemptedAttackTarget(target);
		c->makeLookAt(target);
		c->playAttackAnimation();

		Creature *targetCreature = ObjectContainer::toCreature(target);
		if (targetCreature) {
			targetCreature->makeLookAt(c);
			targetCreature->playDodgeAnimation();
		}
	}
}

void Module::notifyCombatRoundEnded(int UNUSED(round)) {
	if (!_area)
		return;

	Creature *leader = getPartyLeader();
	if (leader && !leader->isDead() && leader->isInCombat())
		pauseGame(kPauseReasonCombatRoundEnd);

	for (auto &c : _area->getCreatures()) {
		if (c->isDead() || !c->isInCombat())
			continue;

		// OnEndCombatRound runs later, outside this iteration.
		c->queueEndRoundEvent();

		Object *target = c->getAttemptedAttackTarget();
		if (!target || target->isDead() || c->isIncapacitated()) {
			c->setAttemptedAttackTarget(nullptr);
			continue;
		}

		// -----------------------------------------------------------------
		// Determine feat-driven attack sequence for this round.
		// KOTOR uses the same d20/STAR WARS RPG rules:
		//   Primary attack at full BAB.
		//   BAB ≥  6 → second iterative attack at BAB-5
		//   BAB ≥ 11 → third  iterative attack at BAB-10
		//   BAB ≥ 16 → fourth iterative attack at BAB-15
		//   Flurry        → +1 attack (off-hand), all attacks at -4 penalty
		//   Improved Flurry → -2 penalty instead of -4
		//   Rapid Shot    → +1 ranged attack, all attacks at -2 penalty
		//   Improved Rapid Shot → no penalty
		//   Two-Weapon Fighting → off-hand at -2; without feat: -4
		// -----------------------------------------------------------------

		const CreatureInfo &info = c->getCreatureInfo();
		const Item *rightWeapon  = c->getEquipedItem(kInventorySlotRightWeapon);
		const Item *leftWeapon   = c->getEquipedItem(kInventorySlotLeftWeapon);
		bool ranged = (rightWeapon && rightWeapon->isRangedWeapon()) ||
		              (leftWeapon  && leftWeapon->isRangedWeapon());

		int activeFeat = c->consumeQueuedCombatFeat();
		if (activeFeat >= 0 && !info.hasFeat(static_cast<uint32_t>(activeFeat)))
			activeFeat = -1;

		// Tactical AI feat selection: NPC combatants with Power Attack/Flurry/Critical Strike
		// or Rapid Shot/Power Blast/Sniper Shot periodically use their highest-tier feat.
		if (activeFeat < 0 && !c->isPC() && RNG.getNext(0, 100) < 45) {
			std::vector<int> candidates;
			if (ranged) {
				if (info.hasFeat(kFeatMasterRapidShot))        candidates.push_back(kFeatMasterRapidShot);
				else if (info.hasFeat(kFeatImprovedRapidShot)) candidates.push_back(kFeatImprovedRapidShot);
				else if (info.hasFeat(kFeatRapidShot))         candidates.push_back(kFeatRapidShot);

				if (info.hasFeat(kFeatMasterPowerBlast))        candidates.push_back(kFeatMasterPowerBlast);
				else if (info.hasFeat(kFeatImprovedPowerBlast)) candidates.push_back(kFeatImprovedPowerBlast);
				else if (info.hasFeat(kFeatPowerBlast))         candidates.push_back(kFeatPowerBlast);

				if (info.hasFeat(kFeatMasterSniperShot))        candidates.push_back(kFeatMasterSniperShot);
				else if (info.hasFeat(kFeatImprovedSniperShot)) candidates.push_back(kFeatImprovedSniperShot);
				else if (info.hasFeat(kFeatSniperShot))         candidates.push_back(kFeatSniperShot);
			} else {
				if (info.hasFeat(kFeatMasterFlurry))        candidates.push_back(kFeatMasterFlurry);
				else if (info.hasFeat(kFeatImprovedFlurry)) candidates.push_back(kFeatImprovedFlurry);
				else if (info.hasFeat(kFeatFlurry))         candidates.push_back(kFeatFlurry);

				if (info.hasFeat(kFeatMasterPowerAttack))        candidates.push_back(kFeatMasterPowerAttack);
				else if (info.hasFeat(kFeatImprovedPowerAttack)) candidates.push_back(kFeatImprovedPowerAttack);
				else if (info.hasFeat(kFeatPowerAttack))         candidates.push_back(kFeatPowerAttack);

				if (info.hasFeat(kFeatMasterCriticalStrike))        candidates.push_back(kFeatMasterCriticalStrike);
				else if (info.hasFeat(kFeatImprovedCriticalStrike)) candidates.push_back(kFeatImprovedCriticalStrike);
				else if (info.hasFeat(kFeatCriticalStrike))         candidates.push_back(kFeatCriticalStrike);
			}

			if (!candidates.empty())
				activeFeat = candidates[RNG.getNext(0, static_cast<int>(candidates.size()))];
		}

		if (activeFeat >= 0)
			c->setLastCombatFeatUsed(activeFeat);

		int bab = c->getBAB();

		// Build the list of (babPenalty, damageMod) pairs for each swing this round.
		struct Swing { int babPenalty; int damageMod; };
		std::vector<Swing> swings;

		// Base iterative attacks from BAB. Everyone gets the primary swing,
		// even at BAB 0 (level-1 Scoundrels, Scouts and Jedi).
		swings.push_back({0, 0});
		for (int penalty = -5; bab + penalty > 0; penalty -= 5)
			swings.push_back({penalty, 0});

		// Feats: Flurry (melee) and Rapid Shot (ranged), all tiers: an extra
		// attack at full BAB, every attack of the round at the feat's penalty.
		// Every combat feat's Defense penalty lasts the round.
		const CombatFeatModifiers featMods = getCombatFeatModifiers(activeFeat);
		const bool featApplies = (activeFeat >= 0) && (ranged ? featMods.ranged : featMods.melee);
		if (featApplies && (featMods.extraAttacks > 0)) {
			for (auto &s : swings)
				s.babPenalty += featMods.attack;
			for (int i = 0; i < featMods.extraAttacks; ++i)
				swings.push_back({featMods.attack, 0});
		}
		if (featApplies && (featMods.armorClass < 0))
			c->applyEffect(Effect(kKotOREffectACDecrease, -featMods.armorClass), kCombatFeatPenaltyDuration);

		// Feat: Two-Weapon Fighting (off-hand attack when wielding two weapons, melee)
		if (!ranged && rightWeapon && leftWeapon) {
			int offHandPenalty = info.hasFeat(kFeatMasterTwoWeapon) ? 0
			                  : (info.hasFeat(kFeatImprovedTwoWeapon) ? -2
			                  : (info.hasFeat(kFeatTwoWeaponFighting)  ? -2 : -4));
			swings.push_back({offHandPenalty, 0});
		}

		// Execute all swings.
		for (const auto &s : swings) {
			if (target->isDead())
				break;
			c->executeAttack(target, s.babPenalty, s.damageMod, activeFeat, _area.get());
		}

		c->setAttemptedAttackTarget(nullptr);
	}

	// Award XP for any kills that occurred this round.
	updateXPOnKill();

	// Update battle music state.
	updateBattleMusic();
}

// ---------------------------------------------------------------------------
// NPC / Party AI
// ---------------------------------------------------------------------------

static const float kNPCNoticeRange       = 12.0f; // metres — generic perception radius
static const float kNPCEngageRange       = 20.0f; // metres — once aggro'd, keep attacking
static const float kNPCRetaliateRange    = 32.0f; // metres — retaliate if sniped from afar
static const float kNPCLeashNoLOSRange   = 32.0f; // metres — disengage if target fled out of sight
static const float kNPCLeashHardRange    = 45.0f; // metres — hard pursuit leash
static const float kNPCSocialAggroRange  =  8.0f; // metres — alert nearby squadmates

void Module::updateCombatAI() {
	if (!_area || !_pc)
		return;

	// Disambiguate from Module::Action (the delayed-script action struct).
	using CombatAction = ::Engines::KotORBase::Action;

	const std::vector<Creature *> &creatures = _area->getCreatures();

	// Build a list of active party members for fast lookup.
	std::vector<Creature *> partyMembers;
	int partySize = static_cast<int>(_partyController.getPartyMemberCount());
	for (int i = 0; i < partySize; ++i)
		partyMembers.push_back(_partyController.getPartyMemberByIndex(i).second);

	auto alertNearbyAllies = [&](Creature *caller, Object *target) {
		if (!caller || !target || target->isDead())
			return;
		for (auto *ally : creatures) {
			if (!ally || ally == caller || ally->isDead() || !ally->isCommandable() || ally->isIncapacitated())
				continue;
			if (ally->isInCombat())
				continue;
			bool allyIsParty = false;
			for (auto pm : partyMembers)
				if (pm == ally) { allyIsParty = true; break; }
			if (allyIsParty)
				continue;
			if (ally->isEnemy() != caller->isEnemy())
				continue;
			const CombatAction *allyAction = ally->getCurrentAction();
			if (allyAction && allyAction->type == kActionAttackObject)
				continue;
			if (caller->getDistanceTo(ally) > kNPCSocialAggroRange)
				continue;
			if (!_area->hasLineOfSight(caller, ally))
				continue;
			Creature *targetCreature = ObjectContainer::toCreature(target);
			if (targetCreature && !ReputationMan.isHostile(static_cast<int>(ally->getFaction()),
			                                               static_cast<int>(targetCreature->getFaction())))
				continue;

			ally->clearActions();
			CombatAction assist(kActionAttackObject);
			assist.object = target;
			assist.range  = ally->getMaxAttackRange();
			ally->addAction(assist);
		}
	};

	for (auto &c : creatures) {
		if (c->isDead() || !c->isCommandable() || c->isIncapacitated())
			continue;

		bool isPartyMember = false;
		for (auto pm : partyMembers)
			if (pm == c) { isPartyMember = true; break; }

		// ---------------------------------------------------------------
		// NPC enemy AI: hostile, non-party creatures auto-attack the
		// nearest party member they can perceive, retaliate against
		// long-range attackers, switch to immediate melee threats, and
		// disengage if the target flees beyond leash range.
		// ---------------------------------------------------------------
		if (!isPartyMember) {
			const CombatAction *currentAction = c->getCurrentAction();

			// If in combat, ensure we're either attacking or chasing the target.
			if (c->isInCombat()) {
				Object *t = c->getAttackTarget();

				// A target that turned invisible (or slipped into stealth) is lost.
				Creature *tc = ObjectContainer::toCreature(t);
				if (tc && !tc->isDead() && !c->canPerceive(*tc, c->getDistanceTo(tc))) {
					if (currentAction && (currentAction->type == kActionAttackObject) && (currentAction->object == t))
						c->clearActions();
					c->cancelCombat();
					continue;
				}

				if (t && !t->isDead()) {
					const float targetDist = c->getDistanceTo(t);

					// Pursuit leash: drop combat if target fled far away out of sight
					// so battle music and out-of-combat recovery aren't stuck forever.
					if (targetDist > kNPCLeashHardRange ||
					    (targetDist > kNPCLeashNoLOSRange && !_area->hasLineOfSight(c, t))) {
						c->clearActions();
						c->cancelCombat();
						continue;
					}

					// Melee threat switch: if current target is out of range (or > 5m),
					// switch to an immediate melee threat hacking at us within 3m.
					if (targetDist > c->getMaxAttackRange() || targetDist > 5.0f) {
						Creature *meleeThreat = nullptr;
						float closestThreat = 3.0f;
						for (auto pm : partyMembers) {
							if (!pm || pm == t || pm->isDead())
								continue;
							const float d = c->getDistanceTo(pm);
							if (d < closestThreat && _area->hasLineOfSight(c, pm) && c->canPerceive(*pm, d) &&
							    ReputationMan.isHostile(static_cast<int>(c->getFaction()),
							                            static_cast<int>(pm->getFaction()))) {
								closestThreat = d;
								meleeThreat = pm;
							}
						}
						if (meleeThreat) {
							c->clearActions();
							CombatAction switchAttack(kActionAttackObject);
							switchAttack.object = meleeThreat;
							switchAttack.range  = c->getMaxAttackRange();
							c->addAction(switchAttack);
							continue;
						}
					}

					// Target is alive — chase if out of range and idle.
					bool outOfRange = targetDist > c->getMaxAttackRange();
					bool idle = (!currentAction || currentAction->type == kActionFollowLeader);
					if (outOfRange && idle) {
						c->clearActions();
						CombatAction attack(kActionAttackObject);
						attack.object = t;
						attack.range  = c->getMaxAttackRange();
						c->addAction(attack);
					}
					continue;
				}
				// Target is dead or null — cancel combat and find a new one.
				c->cancelCombat();
			}

			// If already queued to attack, leave it alone.
			if (currentAction && currentAction->type == kActionAttackObject)
				continue;

			// Find nearest live party member within notice range.
			Creature *bestTarget = nullptr;
			float bestDist = kNPCNoticeRange;

			for (auto pm : partyMembers) {
				if (pm->isDead())
					continue;
				float dist = c->getDistanceTo(pm);
				if (dist > kNPCNoticeRange)
					continue;
				// Can't engage what it can't see (e.g. behind a closed door,
				// invisible or sneaking past).
				if (!_area->hasLineOfSight(c, pm) || !c->canPerceive(*pm, dist))
					continue;
				if (!ReputationMan.isHostile(static_cast<int>(c->getFaction()),
				                             static_cast<int>(pm->getFaction())))
					continue;
				if (dist < bestDist) {
					bestDist   = dist;
					bestTarget = pm;
				}
			}

			// Retaliation: if sniped or hit by a power from beyond notice range,
			// fight back instead of standing still.
			if (!bestTarget) {
				Creature *attacker = ObjectContainer::toCreature(c->getLastHostileActor());
				if (attacker && !attacker->isDead() &&
				    c->getDistanceTo(attacker) <= kNPCRetaliateRange &&
				    ReputationMan.isHostile(static_cast<int>(c->getFaction()),
				                            static_cast<int>(attacker->getFaction()))) {
					bestTarget = attacker;
				}
			}

			if (bestTarget) {
				c->clearActions();
				CombatAction attack(kActionAttackObject);
				attack.object = bestTarget;
				attack.range  = c->getMaxAttackRange();
				c->addAction(attack);
				alertNearbyAllies(c, bestTarget);
			}
			continue;
		}

		// ---------------------------------------------------------------
		// Party member auto-combat: non-leader party members auto-attack
		// whichever hostile NPC is currently attacking the party leader
		// (or any hostile within engage range if the leader is idle).
		// ---------------------------------------------------------------
		Creature *leader = getPartyLeader();
		if (!leader || c == leader)
			continue;

		// Never auto-break a companion's stealth mode.
		if (c->getStealthMode())
			continue;

		// Non-leader: if idle, mirror the leader's attack target. Following the
		// leader counts as idle, whether Astryx queued it or the party AI's
		// heartbeat did (ActionFollowLeader, ActionForceFollowObject).
		const CombatAction *ca = c->getCurrentAction();
		bool idle = (!ca || ca->type == kActionFollowLeader ||
		             (ca->type == kActionFollow && ca->object == leader));
		if (!idle)
			continue;

		// Jedi support healing: if any living party member is below 50% HP and
		// this companion knows a Force healing power, heal the most injured ally.
		if (c->getForcePoints() > 0 && !c->getCreatureInfo().getForcePowers().empty()) {
			Creature *injuredAlly = nullptr;
			float lowestRatio = 0.5f;
			for (Creature *pm : partyMembers) {
				if (!pm || pm->isDead())
					continue;
				const int maxHP = pm->getMaxHitPoints();
				if (maxHP <= 0)
					continue;
				const float ratio = static_cast<float>(pm->getCurrentHitPoints()) / static_cast<float>(maxHP);
				if (ratio < lowestRatio) {
					lowestRatio = ratio;
					injuredAlly = pm;
				}
			}
			if (injuredAlly) {
				int healSpell = -1;
				try {
					const Aurora::TwoDAFile &spells = TwoDAReg.get2DA("spells");
					const int fp = c->getForcePoints();
					for (uint32_t powerId : c->getCreatureInfo().getForcePowers()) {
						if (powerId >= spells.getRowCount())
							continue;
						const Aurora::TwoDARow &row = spells.getRow(powerId);
						const int cost = MAX(0, row.getInt("forcepoints"));
						if (cost > fp)
							continue;
						const bool hostile = row.getInt("hostilesetting") != 0;
						const Common::UString label = row.getString("label").toLower();
						if (!hostile && (label.contains("heal") || label.contains("cure"))) {
							healSpell = static_cast<int>(powerId);
							break;
						}
					}
				} catch (...) {
				}
				if (healSpell >= 0) {
					c->clearActions();
					CombatAction cast(kActionCastSpell, healSpell);
					cast.object = injuredAlly;
					c->addAction(cast);
					continue;
				}
			}
		}

		// Already fighting a living target: only chase it when out of range.
		// Re-queueing the attack every frame restarted combat and wiped the
		// attack scheduled for the round, so companions never landed a blow.
		if (c->isInCombat()) {
			Object *t = c->getAttackTarget();
			if (t && !t->isDead()) {
				if (c->getDistanceTo(t) > c->getMaxAttackRange()) {
					c->clearActions();
					CombatAction attack(kActionAttackObject);
					attack.object = t;
					attack.range  = c->getMaxAttackRange();
					c->addAction(attack);
				}
				continue;
			}
			c->cancelCombat();
		}

		// In Solo Mode, companions do not chase the leader's target; they only
		// defend themselves against close-range threats or direct attackers.
		Object *leaderTarget = (!_soloMode && leader->isInCombat()) ? leader->getAttackTarget() : nullptr;

		// Otherwise find a hostile creature that is attacking any party member.
		if (!leaderTarget || leaderTarget->isDead()) {
			leaderTarget = nullptr;
			float bestDist = _soloMode ? 6.0f : kNPCEngageRange;
			for (auto *nc : creatures) {
				if (nc->isDead())
					continue;
				bool ncIsParty = false;
				for (auto pm : partyMembers)
					if (pm == nc) { ncIsParty = true; break; }
				if (ncIsParty)
					continue;
				if (!ReputationMan.isHostile(static_cast<int>(c->getFaction()),
				                             static_cast<int>(nc->getFaction())))
					continue;
				const bool attackingMe = nc->isInCombat() && (nc->getAttackTarget() == c);
				float dist = c->getDistanceTo(nc);
				if ((dist < bestDist || (_soloMode && attackingMe && dist <= kNPCEngageRange)) &&
				    _area->hasLineOfSight(c, nc)) {
					bestDist    = dist;
					leaderTarget = nc;
				}
			}
		}

		if (leaderTarget && !leaderTarget->isDead()) {
			c->clearActions();
			CombatAction attack(kActionAttackObject);
			attack.object = leaderTarget;
			attack.range  = c->getMaxAttackRange();
			c->addAction(attack);
		}
	}
}

void Module::updateBattleMusic() {
	if (!_area)
		return;

	bool anyInCombat = false;
	for (auto &c : _area->getCreatures()) {
		if (!c->isDead() && c->isInCombat()) {
			anyInCombat = true;
			break;
		}
	}

	if (anyInCombat && !_inBattleMusic) {
		_inBattleMusic = true;
		_area->playBattleMusic();
	} else if (!anyInCombat && _inBattleMusic) {
		_inBattleMusic = false;
		_area->playAmbientMusic();

		// As in the original, fallen party members get back up once the
		// fight is over (as long as the leader survived).
		Creature *leader = getPartyLeader();
		if (leader && !leader->isDead()) {
			for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
				Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
				if (member && member->isDead())
					member->resurrect(1);
			}
		}
	}
}

void Module::updateXPOnKill() {
	if (!_area || !_pc)
		return;

	for (auto &c : _area->getCreatures()) {
		if (!c->isDead() || c->isXPAwarded())
			continue;
		if (c->isPC() || isObjectPartyMember(c))
			continue;

		c->markXPAwarded();

		// As KotOR.js has it: every hostile creature that dies gives the party
		// experience, however it died (mines, explosions and scripts included).
		if (!isHostileToParty(c))
			continue;

		if (c->getHitDice() <= 0)
			continue;

		int partyNPCs = 0;
		for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
			Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
			if (member && (member != _pc))
				partyNPCs++;
		}

		// xptable.2da by the player's level (from its experience) and the
		// blueprint's challenge rating, truncated; 25 x the rating without game data.
		const int challengeRating = static_cast<int>(c->getChallengeRating());
		const int xp = killExperience(levelForExperience(_pc->getCurrentXP()), challengeRating, partyNPCs);
		awardPartyXP(xp);

		debugC(Common::kDebugEngineLogic, 1,
		       "Module::updateXPOnKill(): awarded %d XP for killing \"%s\" (CR %d)",
		       xp, c->getTag().c_str(), challengeRating);
	}
}

bool Module::isHostileToParty(const Creature *creature) const {
	if (!creature)
		return false;

	const Faction partyFaction = _pc ? _pc->getFaction() : kFactionPlayer;
	return ReputationMan.isHostile(static_cast<int>(creature->getFaction()),
	                               static_cast<int>(partyFaction == kFactionInvalid ? kFactionPlayer : partyFaction));
}

void Module::updateOutOfCombatRecovery() {
	if (!_area)
		return;

	// Passive equipment HP regeneration (Canderous's implant, Regeneration Implants,
	// regenerating armor) ticks every 6-second round, in or out of combat.
	for (Creature *c : _area->getCreatures())
		c->applyEquipmentRegeneration();

	bool anyInCombat = false;
	for (Creature *c : _area->getCreatures()) {
		if (!c->isDead() && c->isInCombat()) {
			anyInCombat = true;
			break;
		}
	}

	if (anyInCombat)
		return;

	// Force points slowly come back outside of combat.
	for (Creature *c : _area->getCreatures())
		c->regenerateForcePoints();
}

bool Module::isPartySeenByHostile() const {
	if (!_area)
		return false;

	for (Creature *c : _area->getCreatures()) {
		if (c->isDead() || _partyController.isObjectPartyMember(c) || !isHostileToParty(c))
			continue;

		for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
			Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
			if (member && c->hasSeenObject(member))
				return true;
		}
	}

	return false;
}

void Module::updatePartyRevival() {
	bool anyFallen = false;
	for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
		Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
		if (member && member->isDead())
			anyFallen = true;
	}

	// A fallen leader is replaced by a living member (Area::handleCreaturesDeath)
	const uint32_t elapsed = static_cast<uint32_t>(MAX(_frameTime, 0.0f) * 1000.0f);
	if (_revivalTimer.update(elapsed, anyFallen, [this]() { return isPartySeenByHostile(); }))
		reviveParty();
}

/** The card a template is, kPazaakCardInvalid if it isn't a pazaak card. */
static int getPazaakCardOfTemplate(const Common::UString &tag) {
	static std::map<Common::UString, int> cards;

	const auto known = cards.find(tag);
	if (known != cards.end())
		return known->second;

	int card = kPazaakCardInvalid;
	try {
		Item item(tag);
		// Retail KotOR I Pazaak card UTIs (g_i_pazcard_001..018) store 1-based
		// ModelVariation values 1..18 (1..6 = +1..+6, 7..12 = -1..-6, 13..18 = +/-1..+/-6).
		if ((item.getBaseItem() == kBaseItemPazaakCard) &&
		    (item.getModelVariation() >= 1) && (item.getModelVariation() <= kPazaakCardCount))
			card = item.getModelVariation() - 1;
	} catch (...) {
	}

	cards[tag] = card;
	return card;
}

void Module::collectPazaakCards() {
	if (!_pc)
		return;

	Inventory &inventory = getInventoryOf(*_pc);

	std::vector<std::pair<Common::UString, int>> found;
	for (const auto &item : inventory.getItems()) {
		const int card = getPazaakCardOfTemplate(item.second.tag);
		if (card != kPazaakCardInvalid) {
			found.emplace_back(item.first, item.second.count);
			_pazaakCollection.addCards(card, MAX(item.second.count, 1));
		}
	}

	for (const auto &item : found)
		inventory.removeItem(item.first, MAX(item.second, 1));
}

void Module::startDeathSequence() {
	if (_deathSequence.isActive() || _inDialog || !_running)
		return;

	_deathSequence.start();

	// The fade runs on, and input only hurries it: the world can't stay paused.
	if (_pause.isPaused())
		unpauseGame();

	_cameraController.stopMovement();
	_partyLeaderController.clearUserInput();
	_partyLeaderController.stopMovement();

	applyDeathFade();
}

void Module::applyDeathFade() {
	_fade->setHoldFadeIn(false);
	_fade->setColor(0.0f, 0.0f, 0.0f);
	_fade->setWaitTime(_deathSequence.getFadeWait());
	_fade->setRunTime(_deathSequence.getFadeLength());
	_fade->fadeOut();
}

float Module::updateDeathSequence() {
	if (!_deathSequence.isActive())
		return 1.0f;

	// A script brought the party back (or a save is loading): no game over.
	Creature *leader = getPartyLeader();
	if (leader && !leader->isDead()) {
		_deathSequence.stop();
		GfxMan.setAnimationTimeScale(1.0f);

		_fade->setWaitTime(0.0f);
		_fade->setRunTime(kModuleFadeInTime);
		_fade->fadeIn();
		return 1.0f;
	}

	const float scale = _deathSequence.update(_frameTime);
	GfxMan.setAnimationTimeScale(scale);

	return scale;
}

void Module::finishDeathSequence() {
	_deathSequence.stop();
	GfxMan.setAnimationTimeScale(1.0f);

	showDeathGUI();
}

void Module::reviveParty() {
	Creature *leader = getPartyLeader();
	if (!leader || leader->isDead() || !_area)
		return;

	for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
		Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
		if (member && member->isDead())
			member->resurrect(1);
	}

	// Those left far behind rejoin the leader in formation
	float lx, ly, lz, ax, ay, az, angle;
	leader->getPosition(lx, ly, lz);
	leader->getOrientation(ax, ay, az, angle);

	const glm::vec3 leaderPosition(lx, ly, lz);
	const float facing = (az < 0.0f) ? -angle : angle;

	for (size_t i = 1; i < _partyController.getPartyMemberCount(); ++i) {
		Creature *member = _partyController.getPartyMemberByIndex(static_cast<int>(i)).second;
		if (!member || (member == leader))
			continue;

		float mx, my, mz;
		member->getPosition(mx, my, mz);
		if (!needsRegroup(leaderPosition, glm::vec3(mx, my, mz)))
			continue;

		const glm::vec2 spot = getFormationPosition(glm::vec2(lx, ly), facing, i);
		glm::vec3 destination(spot.x, spot.y, _area->evaluateElevation(spot.x, spot.y));

		// Not through walls: else, on the leader
		if ((destination.z == FLT_MIN) || !_area->walkable(leaderPosition, destination))
			destination = leaderPosition;

		member->clearActions();
		member->setPosition(destination.x, destination.y, destination.z);
		member->setOrientation(0.0f, 0.0f, 1.0f, facing);
		notifyObjectTeleported(*member);
	}
}

void Module::handleActions() {
	uint32_t now = EventMan.getTimestamp();

	static const uint32_t kMaxActionsPerTick = 256;
	uint32_t executed = 0;

	while (!_delayedActions.empty() && executed < kMaxActionsPerTick) {
		ActionQueue::iterator it = _delayedActions.begin();

		if (now < it->timestamp)
			break;

		// Copy and erase BEFORE running the script: runScript() may unload/change
		// the module (clearing _delayedActions) or queue new delayed actions.
		const Action action = *it;
		_delayedActions.erase(it);
		++executed;

		if (action.type == kActionScript) {
			if (action.owner.getId() != Aurora::kObjectIDInvalid && !*action.owner)
				continue;
			ScriptContainer::runScript(action.script, action.state,
			                           action.owner, action.triggerer);
		}
	}
}

bool Module::isGamePaused() const {
	return _pause.isPaused();
}

PauseReason Module::getPauseReason() const {
	return _pause.getReason();
}

PauseBlockers Module::getPauseBlockers() const {
	PauseBlockers blockers;

	blockers.conversation = _inDialog;
	blockers.cutscene     = _cutsceneMode || !_playerInputEnabled;
	blockers.minigame     = _minigame != nullptr;
	blockers.movie        = _moviePlaying;

	return blockers;
}

bool Module::pauseGame(PauseReason reason) {
	if (!_running || !_area)
		return false;

	const bool wasPaused = _pause.isPaused();
	const bool paused = _pause.requestPause(reason, AutoPauseOptions::fromConfig(),
	                                        getPauseBlockers(), EventMan.getTimestamp());

	if (paused && !wasPaused) {
		GfxMan.setAnimationTimeFrozen(true);
		_partyLeaderController.stopMovement();
		debugC(Common::kDebugEngineLogic, 1, "Game paused (reason %d)", static_cast<int>(reason));
	}

	return paused;
}

void Module::unpauseGame() {
	if (!_pause.isPaused())
		return;

	shiftWorldTimers(_pause.unpause(EventMan.getTimestamp()));
	GfxMan.setAnimationTimeFrozen(false);
	updateFrameTimestamp();

	debugC(Common::kDebugEngineLogic, 1, "Game unpaused");

	// Item uses the player chose while paused run at the next frame's safe
	// point (runUnpauseCommands()), not from inside whatever unpaused us.
}

void Module::runUnpauseCommands() {
	if (_unpauseCommands.empty() || _pause.isPaused() || getPauseBlockers().any())
		return;

	std::vector<std::function<void()>> commands;
	commands.swap(_unpauseCommands);
	for (const std::function<void()> &command : commands)
		command();
}

void Module::toggleSoloMode() {
	setSoloMode(!_soloMode);
	if (Creature *leader = getPartyLeader()) {
		if (!leader->isDead())
			leader->playSoundSetBark(_soloMode ? kSoundSetSoloMode : kSoundSetPartyMode);
	}
}

void Module::toggleLeaderStealth() {
	Creature *leader = getPartyLeader();
	if (!leader || leader->isDead() || !_area)
		return;

	const bool nextStealth = !leader->getStealthMode();
	if (nextStealth && leader->isIncapacitated())
		return;

	leader->setStealthMode(nextStealth);
	if (nextStealth)
		leader->playSoundSetBark(kSoundSetStealth);

	// The enemies around may lose sight of the leader, or spot them again.
	_area->notifyObjectMoved(*leader);
}

bool Module::isLeaderStealthy() const {
	Creature *leader = getPartyLeader();
	return leader && leader->getStealthMode();
}

void Module::toggleGamePaused() {
	if (_pause.isPaused())
		unpauseGame();
	else
		pauseGame(kPauseReasonGeneric);
}

void Module::shiftWorldTimers(uint32_t ms) {
	if (ms == 0)
		return;

	// DelayCommand and friends
	ActionQueue delayed;
	for (const Action &action : _delayedActions) {
		Action shifted = action;
		shifted.timestamp += ms;
		delayed.insert(shifted);
	}
	_delayedActions.swap(delayed);

	_roundController.delay(ms);

	if (_area) {
		_area->delayPendingDestruction(ms);
		_area->delayHeartbeats(ms);
	}
}

void Module::runWhenUnpaused(const std::function<void()> &command) {
	if (_pause.isPaused())
		_unpauseCommands.push_back(command);
	else
		command();
}

void Module::updateAutoPause() {
	if (!_area || getPauseBlockers().any())
		return;

	Creature *leader = getPartyLeader();
	if (!leader || leader->isDead())
		return;

	// Party member down
	std::vector<uint32_t> down;
	for (int i = 0; i < getPartyMemberCount(); ++i) {
		Creature *member = getPartyMemberByIndex(i);
		if (member && member->isDead())
			down.push_back(member->getID());
	}
	if (_autoPauseMonitor.updatePartyDown(down))
		pauseGame(kPauseReasonPartyMemberKilled);

	// New target selected: the leader's target died and the leader took on another one.
	Object *target = leader->getAttackTarget();
	auto isDead = [](uint32_t id) {
		Object *object = ObjectContainer::toObject(ObjectMan.findObject(id));
		return !object || object->isDead();
	};
	if (_autoPauseMonitor.updateLeaderTarget(target ? target->getID() : 0, leader->isInCombat(), isDead))
		pauseGame(kPauseReasonNewTargetSelected);

	// Enemy sighted, by the leader's perception (see Creature::updatePerception()).
	_autoPauseScanTimer -= _frameTime;
	if (_autoPauseScanTimer > 0.0f)
		return;
	_autoPauseScanTimer = 0.25f;

	static const float kPerceptionRange = 16.0f;

	std::vector<uint32_t> hostiles;
	for (Creature *creature : _area->getCreatures()) {
		if (!creature || creature->isDead() || (creature == leader) || isObjectPartyMember(creature))
			continue;
		if (!isHostileToParty(creature))
			continue;
		if (leader->getDistanceTo(creature) > kPerceptionRange)
			continue;
		if (!_area->hasLineOfSight(leader, creature) ||
		    !leader->canPerceive(*creature, leader->getDistanceTo(creature)))
			continue;

		hostiles.push_back(creature->getID());
	}
	if (_autoPauseMonitor.updateSightedEnemies(hostiles, leader->isInCombat()))
		pauseGame(kPauseReasonEnemySighted);
}

void Module::moveParty(float x, float y, float z) {
	Creature *partyLeader = getPartyLeader();
	float angle = 0.0f;
	float orientationX, orientationY, orientationZ;
	if (partyLeader)
		partyLeader->getOrientation(orientationX, orientationY, orientationZ, angle);

	moveParty(x, y, z, angle);
}

void Module::moveParty(float x, float y, float z, float angle) {
	// Arriving inside a transition trigger must not bounce the party right back.
	_teleportingParty = true;

	int partySize = static_cast<int>(_partyController.getPartyMemberCount());
	for (int i = 0; i < partySize; ++i) {
		Creature *creature = _partyController.getPartyMemberByIndex(i).second;
		creature->setPosition(x, y, z);
		creature->setOrientation(0.0f, 0.0f, 1.0f, angle);

		if (i == 0)
			movedPartyLeader();
		else
			_area->notifyObjectMoved(*creature);
	}

	_teleportingParty = false;

	setCameraYaw(Common::deg2rad(angle));
}

void Module::moveParty(const Common::UString &module, const Common::UString &object, ObjectType type) {
	if (module.empty() || (module == _module)) {
		float x, y, z, angle;
		if (getObjectLocation(object, type, x, y, z, angle))
			moveParty(x, y, z, angle);

		return;
	}

	load(module, object, type);
}

void Module::notifyObjectTeleported(Object &object) {
	if (!_area)
		return;

	// A route planned from where it stood no longer applies.
	if (Creature *creature = ObjectContainer::toCreature(&object))
		creature->getMovePath().clear();

	if (&object == getPartyLeader()) {
		// Arriving inside a transition trigger must not move the party on.
		_teleportingParty = true;
		movedPartyLeader();
		_teleportingParty = false;
	} else {
		_area->notifyObjectMoved(object);
	}
}

void Module::movedPartyLeader() {
	Creature *leader = _partyController.getPartyLeader();
	if (!leader || !_area)
		return;

	// The triggers are checked at the next safe point of the frame.
	_area->queueTriggerCheck(*leader, !_teleportingParty);
	_area->notifyPartyLeaderMoved();

	_cameraController.updateTarget();
	updateMinimap();
}

Creature *Module::getPartyLeader() const {
	return _partyController.getPartyLeader();
}

Creature *Module::getPartyMemberByIndex(int index) const {
	if (index < 0 || index >= static_cast<int>(_partyController.getPartyMemberCount()))
		return nullptr;

	return _partyController.getPartyMemberByIndex(index).second;
}

bool Module::isObjectPartyMember(Creature *object) const {
	return _partyController.isObjectPartyMember(object);
}

Inventory &Module::getInventoryOf(Creature &creature) {
	if (_pc && ((&creature == _pc) || isObjectPartyMember(&creature)))
		return _pc->getInventory();

	return creature.getInventory();
}

void Module::awardPartyXP(int xp) {
	if (xp <= 0)
		return;

	// In KotOR the whole roster shares experience, so companions keep pace.
	std::set<Creature *> awarded;
	std::set<int> activeNPCs;

	if (_pc) {
		_pc->addPlotXP(xp);
		awarded.insert(_pc);
	}

	for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
		const std::pair<int, Creature *> &member = _partyController.getPartyMemberByIndex(static_cast<int>(i));
		activeNPCs.insert(member.first);
		if (member.second && awarded.insert(member.second).second)
			member.second->addPlotXP(xp);
	}

	for (auto &state : _npcStates)
		if (activeNPCs.find(state.first) == activeNPCs.end())
			state.second.setExperience(state.second.getExperience() + xp);
}

bool Module::isAvailableCreature(int npc) const {
	return _partyController.isAvailableCreature(npc);
}

bool Module::isSoloMode() const {
	return _soloMode;
}

void Module::setPartyLeader(int npc) {
	_partyController.setPartyLeader(npc);
}

void Module::setPartyLeaderByIndex(int index) {
	_partyController.setPartyLeaderByIndex(index);
}

void Module::showPartySelectionGUI(int forceNPC1, int forceNPC2) {
	if (std::getenv("ASTRYX_SCREENSHOT_TOUR"))
		return;

	if (_inDialog) {
		getConversationGUI().hide();
	} else {
		_ingame->hide();
		_ingame->hideSelection();
	}

	// Only roster slots can be forced (the GUI indexes its slots with them).
	if ((forceNPC1 < -1) || (forceNPC1 >= 10))
		forceNPC1 = -1;
	if ((forceNPC2 < -1) || (forceNPC2 >= 10))
		forceNPC2 = -1;

	PartyConfiguration config;

	for (int i = 0; i < 10; ++i) {
		if (_partyController.isAvailableCreature(i))
			config.slotTemplate[i] = _partyController.getAvailableNPCTemplate(i);
	}

	for (int i = 0; i < 10; ++i)
		config.slotSelectable[i] = isNPCSelectable(i);

	// The current companions start out ticked
	for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
		const int npc = _partyController.getPartyMemberByIndex(static_cast<int>(i)).first;
		if ((npc >= 0) && (npc < 10) && !config.slotTemplate[npc].empty())
			config.slotSelected[npc] = true;
	}

	config.forceNPC1 = forceNPC1;
	config.forceNPC2 = forceNPC2;
	config.canCancel = (!_inDialog && forceNPC1 == -1 && forceNPC2 == -1);

	_partySelection->loadConfiguration(config);

	_partySelection->show();
	const int partySelResult = _partySelection->run();
	_partySelection->hide();

	// The GUI edits its own copy of the configuration.
	config = _partySelection->getConfiguration();

	if (_inDialog) {
		getConversationGUI().show();
	} else {
		_ingame->show();
	}

	// User cancelled voluntary party selection from the map menu: leave party unchanged.
	if (config.canCancel && partySelResult == 1)
		return;

	int npc1 = config.forceNPC1;
	int npc2 = config.forceNPC2;

	if ((npc1 == -1) || (npc2 == -1)) {
		for (int i = 0; i < 10; ++i) {
			if (!config.slotSelected[i] || config.slotTemplate[i].empty() || i == npc1 || i == npc2)
				continue;

			if (npc1 == -1)
				npc1 = i;
			else if (npc2 == -1)
				npc2 = i;
		}
	}

	// Keep companions that stay in the party; bench the others (remembering
	// their progression) and remove them from the area.
	std::map<int, Creature *> kept;
	std::vector<Creature *> temporary;
	int partySize = static_cast<int>(_partyController.getPartyMemberCount());
	for (int i = 0; i < partySize; ++i) {
		auto partyMember = _partyController.getPartyMemberByIndex(i);
		if (partyMember.first == PartyController::kPCSlot || !partyMember.second)
			continue;

		// Members without a roster slot aren't part of the selection.
		if (partyMember.first == PartyController::kTemporarySlot) {
			temporary.push_back(partyMember.second);
			continue;
		}

		if (partyMember.first == npc1 || partyMember.first == npc2) {
			kept[partyMember.first] = partyMember.second;
			continue;
		}

		rememberNPCState(partyMember.first, *partyMember.second);
		_area->removeObject(partyMember.second);
	}

	_partyController.clearCurrentParty();
	if (_pc) {
		_pc->setUsable(false);
		_pc->clearActions();
		_partyController.addPartyMember(-1, _pc);
	}

	for (int npc : { npc1, npc2 }) {
		if (npc == -1)
			continue;

		try {
			auto it = kept.find(npc);
			Creature *creature = (it != kept.end()) ? it->second : createPartyNPC(npc, config.slotTemplate[npc]);
			if (creature) {
				creature->setUsable(true);
				_partyController.addPartyMember(npc, creature);
			}
		} catch (Common::Exception &e) {
			e.add("Failed to add party member %d", npc);
			printException(e, "WARNING: ");
		}
	}

	for (Creature *creature : temporary) {
		if (creature) {
			creature->setUsable(true);
			_partyController.addPartyMember(PartyController::kTemporarySlot, creature);
		}
	}

	notifyPartyLeaderChanged();
	updateCurrentPartyGUI();
}

void Module::addAvailableNPCByTemplate(int npc, const Common::UString &templ) {
	_partyController.addAvailableNPCByTemplate(npc, templ);
}

int Module::getPartyMemberCount() const {
	return static_cast<int>(_partyController.getPartyMemberCount());
}

bool Module::isNPCPartyMember(int npc) const {
	std::vector<int> members = _partyController.getPartyMembers();
	for (int m : members)
		if (m == npc)
			return true;
	return false;
}

void Module::setSoloMode(bool enabled) {
	_soloMode = enabled;
}

int Module::getPartyAIStyle() const {
	return getGlobalNumber("__party_ai_style");
}

void Module::setPartyAIStyle(int style) {
	setGlobalNumber("__party_ai_style", style);
}

void Module::saveNPCState(int npc) {
	for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
		const std::pair<int, Creature *> &member = _partyController.getPartyMemberByIndex(static_cast<int>(i));
		if ((member.first == npc) && member.second) {
			rememberNPCState(npc, *member.second);
			return;
		}
	}
}

bool Module::isNPCSelectable(int npc) const {
	return !getGlobalBoolean(Common::String::format("__npc_unselectable_%d", npc));
}

void Module::setNPCSelectable(int npc, bool selectable) {
	setGlobalBoolean(Common::String::format("__npc_unselectable_%d", npc), !selectable);
}

void Module::addPartyMember(int npc, Creature *creature) {
	_partyController.addPartyMember(npc, creature);
	updateCurrentPartyGUI();
}

void Module::removePartyMember(int npc) {
	// Like the original, the creature leaves the party but stays in the world
	// as an ordinary NPC: scripts keep using it (k_pend_traskdie1 gives Trask
	// a sword for his last fight) or destroy it themselves (UT_StoreParty).
	for (size_t i = 0; i < _partyController.getPartyMemberCount(); ++i) {
		const auto &pair = _partyController.getPartyMemberByIndex(static_cast<int>(i));
		if (pair.first == npc) {
			removeCreatureFromParty(pair.second);
			return;
		}
	}
}

void Module::removeCreatureFromParty(Creature *creature) {
	// The PC always stays in the party.
	if (!creature || (creature == _pc))
		return;

	const bool wasLeader = creature && (creature == _partyController.getPartyLeader());

	if (!_partyController.removePartyMember(creature))
		return;

	if (wasLeader)
		notifyPartyLeaderChanged();
	else
		updateCurrentPartyGUI();
}

void Module::addAvailableNPCByObject(int npc, Creature *creature) {
	if (!creature)
		return;
	rememberNPCState(npc, *creature);
	_partyController.addAvailableNPCByTemplate(npc, creature->getTemplateResRef());
}

void Module::removeAvailableNPC(int npc) {
	if (isNPCPartyMember(npc)) {
		saveNPCState(npc);
		removePartyMember(npc);
	}
	_partyController.removeAvailableNPC(npc);
}

Creature *Module::spawnAvailableNPC(int npc, float x, float y, float z, float angle) {
	// Like the original, this only puts the companion into the area (e.g. the
	// crew standing around the Ebon Hawk); it does not join the party.
	if (!_area || !_partyController.isAvailableCreature(npc))
		return nullptr;

	const Common::UString templ = _partyController.getAvailableNPCTemplate(npc);

	// Avoid spawning duplicate clones if this companion is already roster-spawned in the area.
	for (Creature *existing : _area->getCreatures()) {
		if (!existing || existing->isDead() || !existing->isRosterSpawn())
			continue;
		if (existing->getTemplateResRef().equalsIgnoreCase(templ)) {
			existing->setPosition(x, y, z);
			existing->setOrientation(0.0f, 0.0f, 1.0f, angle);
			existing->setUsable(true);
			existing->show();
			return existing;
		}
	}

	Creature *creature = nullptr;
	try {
		creature = createPartyNPC(npc, templ);
	} catch (Common::Exception &e) {
		e.add("Failed to spawn available NPC %d", npc);
		printException(e, "WARNING: ");
		return nullptr;
	}

	creature->setPosition(x, y, z);
	creature->setOrientation(0.0f, 0.0f, 1.0f, angle);
	creature->setUsable(true);
	creature->setRosterSpawn(true);
	_area->addCreature(creature);
	creature->show();

	return creature;
}

void Module::showGalaxyMap() {
	// Minimal fallback until the full galaxy-map GUI exists:
	// choose a selectable/available planet so script progression can continue.
	if ((_selectedPlanet != -1) && getPlanetAvailable(_selectedPlanet) && getPlanetSelectable(_selectedPlanet))
		return;

	for (const auto &entry : _planetAvailable) {
		const int planet = entry.first;
		if (!entry.second)
			continue;
		if (getPlanetSelectable(planet)) {
			_selectedPlanet = planet;
			info("Module::showGalaxyMap(): auto-selected planet %d", planet);
			return;
		}
	}

	for (const auto &entry : _planetAvailable) {
		if (entry.second) {
			_selectedPlanet = entry.first;
			info("Module::showGalaxyMap(): auto-selected available planet %d", _selectedPlanet);
			return;
		}
	}

	warning("Module::showGalaxyMap(): no available planets to select");
}

void Module::setPlanetSelectable(int planet, bool selectable) {
	_planetSelectable[planet] = selectable;
}

bool Module::getPlanetSelectable(int planet) const {
	auto it = _planetSelectable.find(planet);
	return (it != _planetSelectable.end()) ? it->second : false;
}

void Module::setPlanetAvailable(int planet, bool available) {
	_planetAvailable[planet] = available;
}

bool Module::getPlanetAvailable(int planet) const {
	auto it = _planetAvailable.find(planet);
	return (it != _planetAvailable.end()) ? it->second : false;
}

int Module::getSelectedPlanet() const {
	return _selectedPlanet;
}

void Module::setSelectedPlanet(int planet) {
	_selectedPlanet = planet;
}

void Module::onFrameUpdate(float UNUSED(frameTime)) {
}

void Module::setGlobalString(const Common::UString &id, const Common::UString &value) {
	_globalStrings[id.toLower()] = value;
}

bool Module::getGlobalLocation(const Common::UString &id, Location &location) const {
	auto it = _globalLocations.find(id.toLower());
	if (it == _globalLocations.end())
		return false;

	location = it->second;
	// KotOR has one area per module: a location is in the current area.
	location.setArea(_area.get());
	return true;
}

void Module::setGlobalLocation(const Common::UString &id, const Location &location) {
	_globalLocations[id.toLower()] = location;
}

Common::UString Module::getGlobalString(const Common::UString &id) const {
	auto iter = _globalStrings.find(id.toLower());
	if (iter != _globalStrings.end())
		return iter->second;
	return Common::UString();
}

// ---------------------------------------------------------------------------
// Reputation helpers
// ---------------------------------------------------------------------------

int Module::getReputation(int sourceFaction, int targetFaction) const {
	return ReputationMan.get(sourceFaction, targetFaction);
}

void Module::adjustReputation(int targetFaction, int sourceFaction, int delta) {
	ReputationMan.adjust(sourceFaction, targetFaction, delta);
}

void Module::setReturnStrref(uint32_t id) {
	_ingame->setReturnStrref(id);
}

void Module::setReturnQueryStrref(uint32_t id) {
	_ingame->setReturnQueryStrref(id);
}

void Module::setReturnEnabled(bool enabled) {
	_ingame->setReturnEnabled(enabled);
}

void Module::setGlobalBoolean(const Common::UString &id, bool value) {
	_globalBooleans[id.toLower()] = value;
}

bool Module::getGlobalBoolean(const Common::UString &id) const {
	auto iter = _globalBooleans.find(id.toLower());
	if (iter != _globalBooleans.end())
		return iter->second;
	else
		return false;
}

void Module::setGlobalNumber(const Common::UString &id, int value) {
	_globalNumbers[id.toLower()] = value;
}

int Module::getGlobalNumber(const Common::UString &id) const {
	auto iter = _globalNumbers.find(id.toLower());
	if (iter != _globalNumbers.end())
		return iter->second;
	else
		return 0;
}

const Aurora::IFOFile &Module::getIFO() const {
	return _ifo;
}

const Common::UString &Module::getName() const {
	return Object::getName();
}

Area *Module::getCurrentArea() {
	return _area.get();
}

int Module::getRunScriptVar() const {
	return _runScriptVar;
}

int Module::getUserDefinedEventNumber() const {
	return _userDefinedEventNumber;
}

void Module::setRunScriptVar(int runScriptVar) {
	_runScriptVar = runScriptVar;
}

void Module::delayScript(const Common::UString &script,
                         const Aurora::NWScript::ScriptState &state,
                         Aurora::NWScript::Object *owner,
                         Aurora::NWScript::Object *triggerer, uint32_t delay) {
	Action action;

	action.type      = kActionScript;
	action.script    = script;
	action.state     = state;
	action.owner     = owner;
	action.triggerer = triggerer;
	action.timestamp = EventMan.getTimestamp() + delay;

	_delayedActions.insert(action);
}

bool Module::hasDelayedScriptFor(const Aurora::NWScript::Object *owner, uint32_t until) const {
	for (const Action &action : _delayedActions) {
		if (action.timestamp > until)
			break;

		if ((action.type == kActionScript) && owner && (action.owner.getId() == owner->getID()))
			return true;
	}

	return false;
}

void Module::signalUserDefinedEvent(Object *owner, int number) {
	if (owner) {
		// Handlers may signal further events; restore the outer number after.
		const int previous = _userDefinedEventNumber;
		_userDefinedEventNumber = number;
		owner->runScript(kScriptUserdefined, owner, owner);
		_userDefinedEventNumber = previous;
	}
}

void Module::queueUserDefinedEvent(Object *owner, int number) {
	if (owner)
		_queuedUserDefinedEvents.emplace_back(Aurora::NWScript::ObjectReference(owner), number);
}

void Module::processQueuedUserDefinedEvents() {
	if (_queuedUserDefinedEvents.empty())
		return;

	// Events signalled by these handlers run next frame, so a handler that
	// signals itself can't recurse without bound.
	std::vector<std::pair<Aurora::NWScript::ObjectReference, int>> events;
	events.swap(_queuedUserDefinedEvents);

	for (const auto &event : events) {
		Object *owner = ObjectContainer::toObject(*event.first);
		if (owner)
			signalUserDefinedEvent(owner, event.second);
	}
}

/** The "xp" of a plot.2da row, 0 if there is none. */
static int getPlotXP(int plotIndex) {
	if (plotIndex < 0)
		return 0;

	try {
		const Aurora::TwoDAFile &plot = TwoDAReg.get2DA("plot");
		if (static_cast<size_t>(plotIndex) >= plot.getRowCount())
			return 0;

		return plot.getRow(static_cast<size_t>(plotIndex)).getInt("xp");
	} catch (...) {
	}

	return 0;
}

/** The XP a quest's entry is worth; false if the entry has no XP_Percentage. */
static bool getJournalEntryXP(const Common::UString &quest, uint32_t state, int &xp) {
	const JournalCatalog &catalog = JournalCatalog::get();

	float percentage = 0.0f;
	if (!catalog.getQuestEntryXPPercentage(quest, state, percentage))
		return false;

	xp = getQuestEntryXP(getPlotXP(catalog.getQuestPlotIndex(quest)), percentage);
	return true;
}

bool Module::addJournalQuestEntry(const Common::UString &quest, uint32_t state,
                                  bool allowOverrideHigher, bool fromDialog) {

	const Common::UString key = quest.toLower();
	const auto known = _journal.find(key);
	if (!journalAcceptsState(known != _journal.end(), (known != _journal.end()) ? known->second : 0,
	                         state, allowOverrideHigher))
		return false;

	_journal[key] = state;
	_globalNumbers["jrnl_" + key] = static_cast<int>(state);
	debugC(Common::kDebugEngineLogic, 1, "Journal updated: Quest \"%s\" to state %u", quest.c_str(), state);

	if (_ingame)
		_ingame->getHUD().notifyJournalUpdated();

	_statusSummary.addJournalEntry();
	_statusSummary.addQuestSound(JournalCatalog::get().isQuestCompleted(key, state));

	// As in KotOR.js: an entry without an XP_Percentage keeps the quest's
	// earlier XP value, and every accepted update awards it again.
	int entryXP = 0;
	if (getJournalEntryXP(key, state, entryXP))
		_journalQuestXP[key] = entryXP;

	const auto xp = _journalQuestXP.find(key);
	if ((xp != _journalQuestXP.end()) && (xp->second > 0)) {
		awardPartyXP(xp->second);
		if (fromDialog)
			_statusSummary.addXP(xp->second);
	}

	return true;
}

void Module::applyDialogLineEffects(const Common::UString &quest, uint32_t questEntry,
                                    int plotIndex, float plotXPPercentage) {

	if (!quest.empty() && (questEntry != 0xFFFFFFFF))
		addJournalQuestEntry(quest, questEntry, false, true);

	// GiveDialogPlotXP. Not listed in the status summary, as in KotOR.js.
	awardPartyXP(getDialogPlotXP(getPlotXP(plotIndex), plotXPPercentage));
}

void Module::removeJournalQuestEntry(const Common::UString &quest) {
	const Common::UString key = quest.toLower();
	_journal.erase(key);
	_journalQuestXP.erase(key);
	_globalNumbers["jrnl_" + key] = -1;
}

uint32_t Module::getJournalQuestState(const Common::UString &quest) const {
	const auto it = _journal.find(quest.toLower());
	if (it != _journal.end())
		return it->second;
	return 0;
}

void Module::setJournalQuestEntryPicture(const Common::UString &quest, uint32_t state,
                                         const Common::UString &portrait, bool enabled) {
	const auto key = std::make_pair(quest.toLower(), state);
	if (!enabled || portrait.empty()) {
		_journalQuestPictures.erase(key);
		return;
	}

	_journalQuestPictures[key] = portrait;
}

Common::UString Module::getJournalQuestEntryPicture(const Common::UString &quest, uint32_t state) const {
	const auto it = _journalQuestPictures.find(std::make_pair(quest.toLower(), state));
	if (it != _journalQuestPictures.end())
		return it->second;

	return Common::UString();
}

void Module::addJournalWorldEntry(const Common::UString &tag, const Common::UString &text) {
	for (auto &entry : _journalWorld) {
		if (entry.tag.equalsIgnoreCase(tag)) {
			entry.text = text;
			return;
		}
	}

	_journalWorld.push_back({ tag, text });

	if (_ingame)
		_ingame->getHUD().notifyJournalUpdated();
}

void Module::deleteJournalWorldEntry(const Common::UString &tag) {
	for (auto it = _journalWorld.begin(); it != _journalWorld.end(); ++it) {
		if (it->tag.equalsIgnoreCase(tag)) {
			_journalWorld.erase(it);
			return;
		}
	}
}

void Module::deleteJournalWorldEntryByStrref(int strRef) {
	const Common::UString text = TalkMan.getString(strRef);
	const Common::UString placeholder = Common::String::format("<strref:%d>", strRef);

	for (auto it = _journalWorld.begin(); it != _journalWorld.end(); ) {
		if ((!text.empty() && it->text == text) ||
		    it->text == placeholder ||
		    it->tag == placeholder ||
		    it->tag == text) {
			it = _journalWorld.erase(it);
		} else {
			++it;
		}
	}
}

void Module::deleteJournalWorldAllEntries() {
	_journalWorld.clear();

	if (_ingame)
		_ingame->getHUD().notifyJournalUpdated();
}

void Module::addMessage(const Common::UString &text) {
	if (text.empty())
		return;

	_messages.push_back(text);
	if (_messages.size() > 200)
		_messages.erase(_messages.begin());
}

void Module::addDialogMessage(const Common::UString &text) {
	if (text.empty())
		return;

	_dialogMessages.push_back(text);
	if (_dialogMessages.size() > 200)
		_dialogMessages.erase(_dialogMessages.begin());
}

void Module::setReturnDestinationModule(const Common::UString &module) {
	_returnDestinationModule = module;
}

std::shared_ptr<Aurora::GFF3File> Module::getAreaObjectSave(const Common::UString &key) {
	auto it = _areaObjectSaves.find(key);
	if (it != _areaObjectSaves.end())
		return it->second;
	return nullptr;
}

void Module::setAreaObjectSave(const Common::UString &key, std::shared_ptr<Aurora::GFF3File> state) {
	_areaObjectSaves[key] = state;
}

Common::UString Module::getName(const Common::UString &module, const Common::UString &moduleDirOptionName) {
	/* Return the localized name of the first (and only) area of the module,
	 * which is the closest thing to the name of the module.
	 *
	 * To do that, if looks through the module directory for a matching RIM file
	 * (case-insensitively) and opens it without indexing into the ResourceManager.
	 * It then opens the module.ifo, grabs the name of the area, opens its ARE file
	 * and returns the localized "Name" field.
	 *
	 * If there's any error while doing all this, an empty string is returned.
	 */

	try {
		const Common::FileList modules(ConfigMan.getString(moduleDirOptionName));

		const Aurora::RIMFile rim(new Common::ReadFile(modules.findFirst(module + ".rim", true)));
		const uint32_t ifoIndex = rim.findResource("module", Aurora::kFileTypeIFO);

		const Aurora::GFF3File ifo(rim.getResource(ifoIndex), MKTAG('I', 'F', 'O', ' '));

		const Aurora::GFF3List &areas = ifo.getTopLevel().getList("Mod_Area_list");
		if (areas.empty())
			return "";

		const uint32_t areIndex = rim.findResource((*areas.begin())->getString("Area_Name"), Aurora::kFileTypeARE);

		const Aurora::GFF3File are(rim.getResource(areIndex), MKTAG('A', 'R', 'E', ' '));

		return are.getTopLevel().getString("Name");

	} catch (...) {
	}

	return "";
}

void Module::toggleFlyCamera() {
	_cameraController.toggleFlyCamera();
	if (_cameraController.isFlyCamera() && ConfigMan.getBool("flycamallrooms"))
		_area->showAllRooms();
}

void Module::toggleWalkmesh() {
	_area->toggleWalkmesh();
}

void Module::toggleTriggers() {
	_area->toggleTriggers();
}

int Module::getNextCombatRound() const {
	return _roundController.getNextCombatRound();
}

void Module::loadSavedGame(SavedGame *save) {
	try {
		std::unique_ptr<CharacterGenerationInfo> info(save->createCharGenInfo());
		usePC(*info.get());
		resetSessionState();
		save->applyPersistedState(*this);
		_playTime = static_cast<float>(save->getTimePlayed());
		_hasSavedPCPosition = save->getPCPosition(_savedPCPosition.x, _savedPCPosition.y, _savedPCPosition.z);
		_loadedFromSaveGame = true;
		// From inside a running game the module swap is deferred to
		// replaceModule(), which must then keep the state loaded here.
		_loadingSavedGame = isRunning() || _hasModule;
		load(save->getModuleName());
	} catch (...) {
		Common::exceptionDispatcherWarning();
	}
}

bool Module::isLoadedFromSaveGame() const {
	return _loadedFromSaveGame;
}

bool Module::isConversationActive() const {
	return _inDialog;
}

bool Module::isObjectInConversation(Aurora::NWScript::Object *object) const {
	return (_dialog || _computer) && getConversationGUI().isObjectInConversation(object);
}

DialogGUI &Module::getConversationGUI() const {
	return _conversationGUI ? *_conversationGUI : *_dialog;
}

void Module::startConversation(const Common::UString &name, Aurora::NWScript::Object *owner) {
	if (_inDialog)
		return;

	Common::UString finalName(name);

	if (finalName.empty() && owner) {
		Creature *creature = ObjectContainer::toCreature(owner);
		if (creature)
			finalName = creature->getConversation();

		Situated *situated = ObjectContainer::toSituated(owner);
		if (situated)
			finalName = situated->getConversation();
	}

	if (finalName.empty()) {
		// HoldWorldFadeInForDialog waits for a conversation that won't come
		releaseWorldFadeInForDialog();
		return;
	}

	_lastConversation = finalName;
	_conversationPausedSince = 0;

	// Computer terminals run in their own GUI, without the cinematic camera.
	_conversationGUI = _dialog.get();
	if (_computer && DialogGUI::isComputerConversation(DialogGUI::getConversationType(finalName)))
		_conversationGUI = _computer.get();

	_conversationGUI->startConversation(finalName, owner);

	if (_conversationGUI->isConversationActive()) {
		_cameraController.stopMovement();
		_partyLeaderController.clearUserInput();
		_partyLeaderController.stopMovement();

		_ingame->hide();
		_ingame->hideSelection();
		_conversationGUI->show();
		_inDialog = true;
		releaseWorldFadeInForDialog();

		updateFrameTimestamp();
	} else {
		// No start entry applied: don't leave the screen held black
		releaseWorldFadeInForDialog();
	}
}

void Module::playAnimationOnActiveObject(const Common::UString &baseAnim,
                                         const Common::UString &headAnim) {
	Object *o = _area->getActiveObject();
	if (!o)
		o = getPartyLeader();

	o->playAnimation(baseAnim, true, -1.0f);

	Creature *creature = ObjectContainer::toCreature(o);
	if (creature) {
		if (headAnim.empty())
			creature->playDefaultHeadAnimation();
		else
			creature->playHeadAnimation(headAnim, true, -1.0f, 0.25f);
	}
}

float Module::getCameraYaw() const {
	return _cameraController.getYaw();
}

void Module::setCameraYaw(float yaw) {
	_cameraController.setYaw(yaw);
	_cameraController.syncOrbitingCamera();
}

void Module::setCameraDistance(float distance) {
	_cameraController.setDistance(distance);
	_cameraController.syncOrbitingCamera();
}

void Module::setCameraPitch(float pitch) {
	_cameraController.setPitch(pitch);
	_cameraController.syncOrbitingCamera();
}

void Module::setCinematicCamera(uint32_t cameraID, float cameraAngle, const Common::UString &cameraModel) {
	_cameraController.setCinematicCamera(cameraID, cameraAngle, cameraModel);
}

void Module::requestTutorialWindow(int index) {
	// Feedback's Tutorial Popups option turns them off; unseen, they can still
	// show once it's back on.
	if (!_tutorialWindowsEnabled || index < 0 || !isFeedbackEnabled(kFeedbackTutorialPopups))
		return;

	// Each tutorial is shown only once per game (globals are saved; the flag
	// is set when it is actually displayed).
	const Common::UString shown = Common::String::format("__tutorial_%d", index);
	if (getGlobalBoolean(shown))
		return;

	if (std::find(_pendingTutorialWindows.begin(), _pendingTutorialWindows.end(), index) ==
	    _pendingTutorialWindows.end())
		_pendingTutorialWindows.push_back(index);
}

void Module::processTutorialWindows() {
	if (_pendingTutorialWindows.empty() || _inDialog || _cutsceneMode || isMoviePlaying())
		return;

	const int index = _pendingTutorialWindows.front();
	_pendingTutorialWindows.erase(_pendingTutorialWindows.begin());

	_cameraController.stopMovement();
	_partyLeaderController.clearUserInput();
	_partyLeaderController.stopMovement();

	setGlobalBoolean(Common::String::format("__tutorial_%d", index), true);
	showTutorialWindow(index);
	updateFrameTimestamp();
}

void Module::setConversationPaused(bool paused) {
	// A pause reached after its conversation ended must not hold the next one.
	if (paused && !_inDialog)
		return;

	_conversationPausedSince = paused ? MAX<uint32_t>(EventMan.getTimestamp(), 1) : 0;
}

void Module::setDialogShot(int cameraAngle, Object *speaker, Object *listener) {
	_cameraController.setDialogShot(cameraAngle, speaker, listener);
}

bool Module::setStaticShot(uint32_t cameraID) {
	return _cameraController.setStaticShot(cameraID);
}

bool Module::setAnimatedShot(const Common::UString &cameraModel, uint32_t cameraAnimation) {
	return _cameraController.setAnimatedShot(cameraModel, cameraAnimation);
}

float Module::getAnimatedShotLength() const {
	return _cameraController.getAnimatedShotLength();
}

void Module::setDialogPlaceableCamera(int cameraID) {
	_dialogPlaceableCameraID = cameraID;
	_dialogPlaceableCameraPending = (cameraID >= 0);
	if (cameraID >= 0)
		_cameraController.setStaticShot(static_cast<uint32_t>(cameraID));
}

bool Module::consumeDialogPlaceableCamera(uint32_t &cameraID) {
	if (!_dialogPlaceableCameraPending || _dialogPlaceableCameraID < 0)
		return false;
	cameraID = static_cast<uint32_t>(_dialogPlaceableCameraID);
	_dialogPlaceableCameraPending = false;
	return true;
}

void Module::clearDialogPlaceableCamera() {
	_dialogPlaceableCameraID = -1;
	_dialogPlaceableCameraPending = false;
}

void Module::setShotFieldOfView(float fov) {
	_cameraController.setShotFieldOfView(fov);
}

void Module::setCameraMode(CameraMode mode, Object *target) {
	_cameraController.setCameraMode(mode, target);
}

void Module::setCinematicFocus(Object *target) {
	_cameraController.setCinematicFocus(target);
}

void Module::setCameraTarget(Object *target) {
	_cameraController.setCameraTarget(target);
}

void Module::cameraTransitionToTarget(float blendTime) {
	_cameraController.enterCinematicMode();
	_cameraController.cameraTransitionToTarget(blendTime);
}

void Module::cameraMoveAlongPath(Object *start, Object *end, float duration) {
	_cameraController.cameraMoveAlongPath(start, end, duration);
}

void Module::cameraHold(float duration) {
	_cameraController.cameraHold(duration);
}

void Module::restoreGameplayCamera(float blendTime) {
	_cameraController.restoreGameplayCamera(blendTime);
}

void Module::resetToOrbit() {
	_cameraController.resetToOrbit();
}

void Module::enterCinematicMode() {
	_cameraController.enterCinematicMode();
}

void Module::setPlayerInputEnabled(bool enabled) {
	_playerInputEnabled = enabled;
}

void Module::noClicksFor(float duration) {
	if (duration <= 0.0f)
		return;

	_noClicksUntil = EventMan.getTimestamp() + static_cast<uint32_t>(duration * 1000.0f);
	setPlayerInputEnabled(false);
}

void Module::setCutsceneMode(bool enabled) {
	_cutsceneMode = enabled;
	if (enabled)
		setPlayerInputEnabled(false);
	else {
		resetToOrbit();
		// Leaving cutscene mode hands control back to the player.
		if (_noClicksUntil == 0)
			setPlayerInputEnabled(true);
	}

	if (_ingame) {
		if (enabled)
			_ingame->hide();
		else
			_ingame->show();
	}
}

void Module::setMapExplored(const Common::UString &resRef, const std::vector<bool> &data) {
	_exploredMaps[resRef] = data;
}

void Module::showFloatingText(Object *object, const Common::UString &text, float duration) {
	if (_ingame && object && !text.empty())
		_ingame->getHUD().showFloatingText(object, text, duration);
}

void Module::exploreAreaFully(Area *area) {
	if (!area)
		return;

	area->exploreMapFully();
	setMapExplored(area->getResRef(), area->getMapExplored());
	updateMinimap();
}

const std::vector<bool> *Module::getMapExplored(const Common::UString &resRef) const {
	auto it = _exploredMaps.find(resRef);
	if (it != _exploredMaps.end())
		return &it->second;
	return nullptr;
}

void Module::playMusicStinger(const Common::UString &stinger) {
	if (stinger.empty())
		return;

	debugC(Common::kDebugEngineLogic, 1, "Playing music stinger: %s", stinger.c_str());
	::Engines::playSound(stinger, Sound::kSoundTypeMusic, false);
}

void Module::delayConversation(const Common::UString &name, Aurora::NWScript::Object *owner) {
	if (!name.empty())
		_lastConversation = name;
	_delayedConversation = std::make_unique<DelayedConversation>(name, owner);
}

void Module::delayContainer(Object *container) {
	_delayedContainer = container;
}

void Module::addItemToActiveObject(const Common::UString &item, int count) {
	Inventory *inv = 0;

	Object *o = _area->getActiveObject();
	if (!o) {
		if (_pc)
			inv = &_pc->getInventory();
	} else {
		Placeable *placeable = ObjectContainer::toPlaceable(o);
		if (placeable && placeable->hasInventory())
			inv = &placeable->getInventory();

		if (!inv) {
			Creature *creature = ObjectContainer::toCreature(o);
			if (creature)
				inv = &creature->getInventory();
		}
	}

	if (!inv)
		return;

	if (count > 0)
		inv->addItem(item, count);
	else if (count < 0)
		inv->removeItem(item, -count);
}

void Module::notifyPartyLeaderChanged() {
	_partyLeaderController.stopMovement();
	_cameraController.updateTarget();
	updateMinimap();
	updateCurrentPartyGUI();
}

void Module::updateCurrentPartyGUI() {
	size_t partySize = _partyController.getPartyMemberCount();

	if (partySize > 0)
		_ingame->setPartyLeader(_partyController.getPartyLeader());

	// Empty the portraits of members who left.
	_ingame->setPartyMember1((partySize > 1) ? _partyController.getPartyMemberByIndex(1).second : nullptr);
	_ingame->setPartyMember2((partySize > 2) ? _partyController.getPartyMemberByIndex(2).second : nullptr);
}

Creature *Module::createCreatureByTemplate(const Common::UString &resRef) const {
	return createCreature(resRef);
}

Object *Module::getLastAcquiredItem() const {
	return _lastAcquiredItem;
}

void Module::setLastAcquiredItem(Object *item) {
	_lastAcquiredItem = item;
}

void Module::setSpellScriptContext(int spellId, Object *caster, Object *target, int saveDC, bool harmful, Object *castItem) {
	_spellScriptId = spellId;
	_spellScriptCaster = caster;
	_spellScriptTarget = target;
	_spellScriptSaveDC = saveDC > 0 ? saveDC : 12;
	_spellScriptHarmful = harmful;
	_spellScriptCastItem = castItem;
	_spellScriptHasTargetLocation = false;
}

void Module::clearSpellScriptContext() {
	_spellScriptId = -1;
	_spellScriptCaster = nullptr;
	_spellScriptTarget = nullptr;
	_spellScriptSaveDC = 12;
	_spellScriptHarmful = false;
	_spellScriptCastItem = nullptr;
	_spellScriptHasTargetLocation = false;
}

void Module::setSpellScriptTargetLocation(const glm::vec3 &location) {
	_spellScriptTargetLocation = location;
	_spellScriptHasTargetLocation = true;
}

bool Module::getSpellScriptTargetLocation(glm::vec3 &location) const {
	if (!_spellScriptHasTargetLocation)
		return false;

	location = _spellScriptTargetLocation;
	return true;
}

int Module::getSpellScriptId() const {
	return _spellScriptId;
}

Object *Module::getSpellScriptCaster() const {
	return _spellScriptCaster;
}

Object *Module::getSpellScriptTarget() const {
	return _spellScriptTarget;
}

int Module::getSpellScriptSaveDC() const {
	return _spellScriptSaveDC;
}

bool Module::getSpellScriptHarmful() const {
	return _spellScriptHarmful;
}

Object *Module::getSpellScriptCastItem() const {
	return _spellScriptCastItem;
}

void Module::setLastConversation(const Common::UString &name) {
	_lastConversation = name;
}

const Common::UString &Module::getLastConversation() const {
	return _lastConversation;
}

void Module::setLastAoECreator(Object *creator) {
	_lastAoECreator = creator;
}

Object *Module::getLastAoECreator() const {
	return _lastAoECreator;
}

/** Copy every field of a GFF3 struct (recursively) into a writer struct. */
static void copyObjectSaveFields(const Aurora::GFF3Struct &src, Aurora::GFF3WriterStruct &dst,
                                 const char *skipField) {
	for (const Common::UString &name : src.getFieldNames()) {
		if (skipField && name == skipField)
			continue;

		switch (src.getFieldType(name)) {
			case Aurora::GFF3Struct::kFieldTypeByte:
				dst.addByte(name, static_cast<uint8_t>(src.getUint(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeChar:
				dst.addChar(name, static_cast<int8_t>(src.getSint(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeUint16:
				dst.addUint16(name, static_cast<uint16_t>(src.getUint(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeSint16:
				dst.addSint16(name, static_cast<int16_t>(src.getSint(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeUint32:
				dst.addUint32(name, static_cast<uint32_t>(src.getUint(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeSint32:
				dst.addSint32(name, static_cast<int32_t>(src.getSint(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeUint64:
				dst.addUint64(name, src.getUint(name));
				break;
			case Aurora::GFF3Struct::kFieldTypeSint64:
				dst.addSint64(name, src.getSint(name));
				break;
			case Aurora::GFF3Struct::kFieldTypeFloat:
				dst.addFloat(name, static_cast<float>(src.getDouble(name)));
				break;
			case Aurora::GFF3Struct::kFieldTypeDouble:
				dst.addDouble(name, src.getDouble(name));
				break;
			case Aurora::GFF3Struct::kFieldTypeExoString:
				dst.addExoString(name, src.getString(name));
				break;
			case Aurora::GFF3Struct::kFieldTypeResRef:
				dst.addResRef(name, src.getString(name));
				break;
			case Aurora::GFF3Struct::kFieldTypeLocString: {
				Aurora::LocString locString;
				if (src.getLocString(name, locString))
					dst.addLocString(name, locString);
				break;
			}
			case Aurora::GFF3Struct::kFieldTypeVoid:
				dst.addVoid(name, src.getData(name));
				break;
			case Aurora::GFF3Struct::kFieldTypeVector: {
				float x, y, z;
				src.getVector(name, x, y, z);
				dst.addVector(name, glm::vec3(x, y, z));
				break;
			}
			case Aurora::GFF3Struct::kFieldTypeOrientation: {
				float a, b, c, d;
				src.getOrientation(name, a, b, c, d);
				dst.addOrientation(name, glm::vec4(a, b, c, d));
				break;
			}
			case Aurora::GFF3Struct::kFieldTypeStruct: {
				const Aurora::GFF3Struct &child = src.getStruct(name);
				copyObjectSaveFields(child, *dst.addStruct(name, child.getID()));
				break;
			}
			case Aurora::GFF3Struct::kFieldTypeList: {
				Aurora::GFF3WriterListPtr list = dst.addList(name);
				for (const Aurora::GFF3Struct *child : src.getList(name))
					if (child)
						copyObjectSaveFields(*child, *list->addStruct(child->getID()));
				break;
			}
			default:
				break;
		}
	}
}

void Module::loadAreaObjectSaves(const Aurora::GFF3Struct &gff) {
	if (!gff.hasField("AreaObjectList"))
		return;

	const Aurora::GFF3List &entries = gff.getList("AreaObjectList");
	for (const auto &entry : entries) {
		if (!entry)
			continue;

		Common::UString key = entry->getString("Key");
		if (key.empty())
			continue;

		Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
		copyObjectSaveFields(*entry, *writer.getTopLevel(), "Key");

		Common::MemoryWriteStreamDynamic memStream(true);
		writer.write(memStream);

		// The GFF takes over the buffer.
		memStream.setDisposable(false);
		auto state = std::make_shared<Aurora::GFF3File>(
			new Common::MemoryReadStream(memStream.getData(), memStream.size(), true));
		setAreaObjectSave(key, state);
	}
}

void Module::saveState(Aurora::GFF3WriterStruct &gff) const {
	Aurora::GFF3WriterListPtr boolList = gff.addList("ValBoolean");
	for (const auto &entry : _globalBooleans) {
		Aurora::GFF3WriterStructPtr item = boolList->addStruct();
		item->addExoString("Name", entry.first);
		item->addByte("Value", entry.second ? 1 : 0);
	}

	Aurora::GFF3WriterListPtr numberList = gff.addList("ValNumber");
	for (const auto &entry : _globalNumbers) {
		Aurora::GFF3WriterStructPtr item = numberList->addStruct();
		item->addExoString("Name", entry.first);
		item->addSint32("Value", entry.second);
	}

	Aurora::GFF3WriterListPtr stringList = gff.addList("ValString");
	for (const auto &entry : _globalStrings) {
		Aurora::GFF3WriterStructPtr item = stringList->addStruct();
		item->addExoString("Name", entry.first);
		item->addExoString("Value", entry.second);
	}

	Aurora::GFF3WriterListPtr locationList = gff.addList("ValLocation");
	for (const auto &entry : _globalLocations) {
		float x, y, z;
		entry.second.getPosition(x, y, z);

		Aurora::GFF3WriterStructPtr item = locationList->addStruct();
		item->addExoString("Name", entry.first);
		item->addDouble("X", x);
		item->addDouble("Y", y);
		item->addDouble("Z", z);
		item->addDouble("Facing", entry.second.getFacing());
	}

	Aurora::GFF3WriterListPtr journalList = gff.addList("JournalEntries");
	for (const auto &entry : _journal) {
		Aurora::GFF3WriterStructPtr item = journalList->addStruct();
		item->addExoString("Quest", entry.first);
		item->addUint32("State", entry.second);
	}

	Aurora::GFF3WriterListPtr journalXPList = gff.addList("JournalQuestXP");
	for (const auto &entry : _journalQuestXP) {
		Aurora::GFF3WriterStructPtr item = journalXPList->addStruct();
		item->addExoString("Quest", entry.first);
		item->addSint32("XP", entry.second);
	}

	Aurora::GFF3WriterListPtr worldJournalList = gff.addList("WorldJournalEntries");
	for (const auto &entry : _journalWorld) {
		Aurora::GFF3WriterStructPtr item = worldJournalList->addStruct();
		item->addExoString("Tag", entry.tag);
		item->addExoString("Text", entry.text);
	}

	Aurora::GFF3WriterListPtr journalPictureList = gff.addList("JournalQuestPictures");
	for (const auto &entry : _journalQuestPictures) {
		Aurora::GFF3WriterStructPtr item = journalPictureList->addStruct();
		item->addExoString("Quest", entry.first.first);
		item->addUint32("State", entry.first.second);
		item->addExoString("Portrait", entry.second);
	}

	Aurora::GFF3WriterListPtr messageList = gff.addList("Messages");
	for (const auto &message : _messages) {
		Aurora::GFF3WriterStructPtr item = messageList->addStruct();
		item->addExoString("Text", message);
	}

	Aurora::GFF3WriterListPtr dialogList = gff.addList("DialogMessages");
	for (const auto &message : _dialogMessages) {
		Aurora::GFF3WriterStructPtr item = dialogList->addStruct();
		item->addExoString("Text", message);
	}

	gff.addExoString("ReturnDestinationModule", _returnDestinationModule);
	gff.addSint32("SelectedPlanet", _selectedPlanet);
	gff.addByte("SoloMode", _soloMode ? 1 : 0);

	Aurora::GFF3WriterListPtr planetAvailList = gff.addList("PlanetAvailable");
	for (const auto &entry : _planetAvailable) {
		Aurora::GFF3WriterStructPtr item = planetAvailList->addStruct();
		item->addSint32("Planet", entry.first);
		item->addByte("Available", entry.second ? 1 : 0);
	}

	Aurora::GFF3WriterListPtr planetSelectList = gff.addList("PlanetSelectable");
	for (const auto &entry : _planetSelectable) {
		Aurora::GFF3WriterStructPtr item = planetSelectList->addStruct();
		item->addSint32("Planet", entry.first);
		item->addByte("Selectable", entry.second ? 1 : 0);
	}

	Aurora::GFF3WriterListPtr mapList = gff.addList("ExploredMaps");
	for (const auto &entry : _exploredMaps) {
		Aurora::GFF3WriterStructPtr area = mapList->addStruct();
		area->addResRef("Area", entry.first);
		Aurora::GFF3WriterListPtr tiles = area->addList("Tiles");
		for (bool explored : entry.second) {
			Aurora::GFF3WriterStructPtr tile = tiles->addStruct();
			tile->addByte("Explored", explored ? 1 : 0);
		}
	}
}

void Module::loadState(const Aurora::GFF3Struct &gff) {
	_globalBooleans.clear();
	if (gff.hasField("ValBoolean")) {
		for (const auto &entry : gff.getList("ValBoolean")) {
			if (!entry)
				continue;
			_globalBooleans[entry->getString("Name").toLower()] = entry->getUint("Value") != 0;
		}
	}

	_globalNumbers.clear();
	if (gff.hasField("ValNumber")) {
		for (const auto &entry : gff.getList("ValNumber")) {
			if (!entry)
				continue;
			_globalNumbers[entry->getString("Name").toLower()] = entry->getSint("Value");
		}
	}

	_globalStrings.clear();
	if (gff.hasField("ValString")) {
		for (const auto &entry : gff.getList("ValString")) {
			if (!entry)
				continue;
			_globalStrings[entry->getString("Name").toLower()] = entry->getString("Value");
		}
	}

	_globalLocations.clear();
	if (gff.hasField("ValLocation")) {
		for (const auto &entry : gff.getList("ValLocation")) {
			if (!entry)
				continue;

			Location location;
			location.setPosition(entry->getDouble("X"), entry->getDouble("Y"), entry->getDouble("Z"));
			location.setFacing(entry->getDouble("Facing"));
			_globalLocations[entry->getString("Name").toLower()] = location;
		}
	}

	_journal.clear();
	if (gff.hasField("JournalEntries")) {
		for (const auto &entry : gff.getList("JournalEntries")) {
			if (!entry)
				continue;
			const Common::UString quest = entry->getString("Quest").toLower();
			const uint32_t state = entry->getUint("State");
			_journal[quest] = state;
			_globalNumbers["jrnl_" + quest] = static_cast<int>(state);
		}
	}

	_journalQuestXP.clear();
	if (gff.hasField("JournalQuestXP")) {
		for (const auto &entry : gff.getList("JournalQuestXP")) {
			if (!entry)
				continue;
			const Common::UString quest = entry->getString("Quest").toLower();
			if (!quest.empty())
				_journalQuestXP[quest] = entry->getSint("XP");
		}
	} else {
		for (const auto &quest : _journal) {
			int xp = 0;
			if (getJournalEntryXP(quest.first, quest.second, xp))
				_journalQuestXP[quest.first] = xp;
		}
	}

	_journalWorld.clear();
	if (gff.hasField("WorldJournalEntries")) {
		for (const auto &entry : gff.getList("WorldJournalEntries")) {
			if (!entry)
				continue;
			_journalWorld.push_back({ entry->getString("Tag"), entry->getString("Text") });
		}
	}

	_journalQuestPictures.clear();
	if (gff.hasField("JournalQuestPictures")) {
		for (const auto &entry : gff.getList("JournalQuestPictures")) {
			if (!entry)
				continue;

			const Common::UString quest = entry->getString("Quest").toLower();
			const uint32_t state = entry->getUint("State");
			const Common::UString portrait = entry->getString("Portrait");
			if (!quest.empty() && !portrait.empty())
				_journalQuestPictures[{ quest, state }] = portrait;
		}
	}

	_messages.clear();
	_dialogMessages.clear();
	if (gff.hasField("Messages")) {
		for (const auto &entry : gff.getList("Messages")) {
			if (!entry)
				continue;
			_messages.push_back(entry->getString("Text"));
		}
	}
	if (gff.hasField("DialogMessages")) {
		for (const auto &entry : gff.getList("DialogMessages")) {
			if (!entry)
				continue;
			_dialogMessages.push_back(entry->getString("Text"));
		}
	}

	_returnDestinationModule = "ebo_m12aa";
	if (gff.hasField("ReturnDestinationModule"))
		_returnDestinationModule = gff.getString("ReturnDestinationModule");

	_selectedPlanet = -1;
	if (gff.hasField("SelectedPlanet"))
		_selectedPlanet = gff.getSint("SelectedPlanet");

	_soloMode = gff.hasField("SoloMode") && (gff.getUint("SoloMode") != 0);

	_planetAvailable.clear();
	if (gff.hasField("PlanetAvailable")) {
		for (const auto &entry : gff.getList("PlanetAvailable")) {
			if (!entry)
				continue;
			_planetAvailable[entry->getSint("Planet")] = entry->getUint("Available") != 0;
		}
	}

	_planetSelectable.clear();
	if (gff.hasField("PlanetSelectable")) {
		for (const auto &entry : gff.getList("PlanetSelectable")) {
			if (!entry)
				continue;
			_planetSelectable[entry->getSint("Planet")] = entry->getUint("Selectable") != 0;
		}
	}

	_exploredMaps.clear();
	if (gff.hasField("ExploredMaps")) {
		for (const auto &entry : gff.getList("ExploredMaps")) {
			if (!entry)
				continue;

			Common::UString area = entry->getString("Area");
			std::vector<bool> tiles;
			if (entry->hasField("Tiles")) {
				for (const auto &tile : entry->getList("Tiles")) {
					if (!tile)
						continue;
					tiles.push_back(tile->getUint("Explored") != 0);
				}
			}
			_exploredMaps[area] = tiles;
		}
	}
}

} // End of namespace KotORBase

} // End of namespace Engines
