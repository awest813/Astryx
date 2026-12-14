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

#ifndef ENGINES_KOTORBASE_MODULE_H
#define ENGINES_KOTORBASE_MODULE_H

#include <functional>
#include <list>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include <memory>

#include "external/glm/vec3.hpp"

#include "src/common/ustring.h"
#include "src/common/changeid.h"
#include "src/common/configman.h"

#include "src/aurora/ifofile.h"

namespace Aurora {
class GFF3WriterStruct;
}

#include "src/aurora/nwscript/objectref.h"

#include "src/graphics/aurora/fadequad.h"

#include "src/events/types.h"

#include "src/engines/kotorbase/object.h"
#include "src/engines/kotorbase/objectcontainer.h"
#include "src/engines/kotorbase/location.h"
#include "src/engines/kotorbase/savedgame.h"
#include "src/engines/kotorbase/partyleader.h"
#include "src/engines/kotorbase/partyrevival.h"
#include "src/engines/kotorbase/deathsequence.h"
#include "src/engines/kotorbase/pazaakcollection.h"
#include "src/engines/kotorbase/hudnotifications.h"
#include "src/engines/kotorbase/statussummary.h"
#include "src/engines/kotorbase/partycontroller.h"
#include "src/engines/kotorbase/cameracontroller.h"
#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/partystate.h"
#include "src/engines/kotorbase/round.h"
#include "src/engines/kotorbase/pause.h"
#include "src/engines/kotorbase/actionmenu.h"

#include "src/engines/kotorbase/gui/ingame.h"
#include "src/engines/kotorbase/gui/dialog.h"
#include "src/engines/kotorbase/gui/partyselection.h"

namespace Engines {

class Console;

namespace KotOR {
class Game;
}

namespace KotORBase {

struct JournalWorldEntry {
	Common::UString tag;
	Common::UString text;
};

class Area;
class ActionExecutor;
class Console;
class DialogGUI;
class Functions;
class PartyLeaderController;
class Creature;
class LoadScreen;
class MinigameRuntime;
class Game;

class Module : public Object, public ObjectContainer {
public:
	Module(Game &game, ::Engines::Console &console);
	virtual ~Module();

	/** Clear the whole context. */
	void clear();

	// Module management

	/** Is a module currently loaded and ready to run? */
	bool isLoaded() const;
	/** Is a module currently running? */
	bool isRunning() const;
	/** Is a swoop race or turret minigame running in the current area? */
	bool isMinigameRunning() const;

	/** Load a module. */
	void load(const Common::UString &module,
	          const Common::UString &entryLocation = "",
	          ObjectType entryLocationType = kObjectTypeAll);

	/** Load texture pack used by the module. */
	void loadTexturePack();
	/** Use this character generation information to create the player character. */
	void usePC(const CharacterGenerationInfo &info);
	/** Exit the currently running module. */
	void exit();

	/** Change the module to a new one immediately. */
	void replaceModule(const Common::UString &module);

	// Information about the current module

	/** Return the IFO of the currently loaded module. */
	const Aurora::IFOFile &getIFO() const;
	/** Return the module's name. */
	const Common::UString &getName() const;
	/** The resource name of the current module, e.g. "end_m01aa". */
	const Common::UString &getResRef() const { return _module; }

	// Elements of the current module

	/** Return the area the PC is currently in. */
	Area *getCurrentArea();
	/** Return the player character. */
	Creature *getPC();
	/** Return the game context. */
	Game &getGame() const;
	/** Return a map between surface type and whether it is walkable. */
	const std::vector<bool> &getWalkableSurfaces() const;
	/** A dialog stunt model (loaded once per area; nullptr if it can't be). */
	Graphics::Aurora::Model *getStuntModel(const Common::UString &resRef);

	/** Return the fade quad. */
	Graphics::Aurora::FadeQuad &getFadeQuad();
	void holdWorldFadeInForDialog();
	void releaseWorldFadeInForDialog();

	/** Whether the current area can't be left (GetAreaUnescapable): the area
	 *  file's flag, unless a script set it for this area. */
	bool getAreaUnescapable() const;
	void setAreaUnescapable(bool unescapable);
	/** Fade a freshly entered module in from black (seconds). */
	static constexpr float kModuleFadeInTime = 1.0f;
	void startModuleFadeIn();

	void removeObject(Object &object);

	// Interact with the current module

	/** Show the ingame main menu. */
	virtual void showMenu();
	virtual void showGUIPanel(int panel);
	virtual void showDeathGUI();
	/** The whole party has fallen: slow the world and fade to black, then
	 *  show the death GUI (as KotOR.js does). */
	void startDeathSequence();
	bool isDeathSequenceInProgress() const { return _deathSequence.isActive(); }
	/** Show a tutorial.2da pop-up (blocks until dismissed). */
	virtual void showTutorialWindow(int UNUSED(index)) { }

	/** ShowTutorialWindow: queued, shown once per row, outside conversations/cutscenes. */
	void requestTutorialWindow(int index);
	void setTutorialWindowsEnabled(bool enabled) { _tutorialWindowsEnabled = enabled; }

	/** Show the galaxy map menu. */
	virtual void showGalaxyMap();

	/** Show the workbench menu. */
	virtual void showWorkbench();
	/** Show the workbench menu at the start of the next frame (outside the running script). */
	void requestWorkbench() { _workbenchRequested = true; }

	/** Show the journal menu. */
	virtual void showJournal();

	/** StartCreditSequence: roll the credits at the start of the next frame. */
	void requestCreditSequence(bool transparentBackground);
	/** IsCreditSequenceInProgress: are the credits requested or rolling? */
	bool isCreditSequenceInProgress() const;
	/** Roll requested credits now; also when the module ends (EndGame). */
	void processCreditSequence();
	/** What conversations and scripts gave or took, for the status summary. */
	StatusSummary &getStatusSummary() { return _statusSummary; }
	/** The pazaak cards the player owns and their side deck. */
	PazaakCollection &getPazaakCollection() { return _pazaakCollection; }
	/** Pazaak card items the party picked up join the card collection. */
	void collectPazaakCards();
	/** Show the status summary (its rows, sounds); it is reset afterwards. */
	virtual void showStatusSummary();

	/** Roll the end credits, until they end or the player clicks them away. */
	virtual void showCredits(bool UNUSED(transparentBackground)) { }

	/** Play a match of Pazaak against @p opponent, whose side deck is row
	 *  @p opponentDeck of pazaakdecks.2da, for up to @p maxWager credits.
	 *  Return whether the player won. */
	/** Do the swoop's up/down keys run its OnAccelerate/OnBrake? Not in
	 *  KotOR I, whose swoop speeds up on its own (KotOR.js, from the
	 *  original's HandleInputEvent); KotOR II's has gears. */
	virtual bool swoopKeysAccelerate() const { return false; }

	virtual bool playPazaak(int UNUSED(opponentDeck), int UNUSED(maxWager), bool UNUSED(showTutorial),
	                        Object *UNUSED(opponent)) { return false; }

	// Scripting

	int getRunScriptVar() const;
	int getUserDefinedEventNumber() const;

	void setRunScriptVar(int runScriptVar);

	void delayScript(const Common::UString &script,
	                 const Aurora::NWScript::ScriptState &state,
	                 Aurora::NWScript::Object *owner, Aurora::NWScript::Object *triggerer,
	                 uint32_t delay);
	/** Run the container's OnInventoryDisturbed for items taken from or given to it. */
	void signalInventoryDisturbed(Object &container, const InventoryDisturbance &disturbance);
	/** Is a delayed command (AssignCommand, DelayCommand) of this object due by then? */
	bool hasDelayedScriptFor(const Aurora::NWScript::Object *owner, uint32_t until) const;

	void signalUserDefinedEvent(Object *owner, int number);
	/** Queue a user-defined event, as SignalEvent does in the original. */
	void queueUserDefinedEvent(Object *owner, int number);
	
	/** Transition the camera to focus on a target object/waypoint. */
	virtual void cameraTransitionToTarget(const Common::UString &target, float duration);

	/** Signal an encounter choreography. */
	virtual void signalEncounter(const Common::UString &id);

	/** Play an intro/cinematic movie. */
	virtual void playMovie(const Common::UString &resRef, bool allowSkip = true);

	/** Is a Bink/MOV movie currently playing? */
	bool isMoviePlaying() const;
	/** Queue a movie for sequential playback via playMovieQueue(). */
	void queueMovie(const Common::UString &resRef);
	/** Play all queued movies in order. */
	void playMovieQueue(bool canSkip);

	// Persistence
	std::shared_ptr<Aurora::GFF3File> getAreaObjectSave(const Common::UString &key);
	void setAreaObjectSave(const Common::UString &key, std::shared_ptr<Aurora::GFF3File> state);
	void loadAreaObjectSaves(const Aurora::GFF3Struct &gff);

	// Journal

	/** AddJournalQuestEntry: false when the journal keeps its higher state.
	 *  An entry with an XP_Percentage awards its share of the quest's plot
	 *  XP; from a conversation it is also listed in the status summary. */
	bool addJournalQuestEntry(const Common::UString &quest, uint32_t state,
	                          bool allowOverrideHigher = false, bool fromDialog = false);
	/** A conversation line was spoken: apply its quest entry and plot XP. */
	void applyDialogLineEffects(const Common::UString &quest, uint32_t questEntry,
	                            int plotIndex, float plotXPPercentage);
	void removeJournalQuestEntry(const Common::UString &quest);
	uint32_t getJournalQuestState(const Common::UString &quest) const;
	const std::map<Common::UString, uint32_t> &getJournal() const { return _journal; }
	void setJournalQuestEntryPicture(const Common::UString &quest, uint32_t state,
	                                 const Common::UString &portrait, bool enabled);
	Common::UString getJournalQuestEntryPicture(const Common::UString &quest, uint32_t state) const;
	std::vector<MapPin> getMapPins() const;

	void addJournalWorldEntry(const Common::UString &tag, const Common::UString &text);
	void deleteJournalWorldEntry(const Common::UString &tag);
	void deleteJournalWorldEntryByStrref(int strRef);
	void deleteJournalWorldAllEntries();
	const std::vector<JournalWorldEntry> &getJournalWorldEntries() const { return _journalWorld; }

	void addMessage(const Common::UString &text);
	const std::vector<Common::UString> &getMessages() const { return _messages; }

	void addDialogMessage(const Common::UString &text);
	const std::vector<Common::UString> &getDialogMessages() const { return _dialogMessages; }

	void showFloatingText(Object *object, const Common::UString &text, float duration = 6.0f);

	/** Module loaded when the area map return button is confirmed. */
	const Common::UString &getReturnDestinationModule() const { return _returnDestinationModule; }
	void setReturnDestinationModule(const Common::UString &module);

	// Party transitions

	/** Move the current party to a specified location within the current area. */
	void moveParty(float x, float y, float z);
	/** Move the current party to a specified location and facing within the current area. */
	void moveParty(float x, float y, float z, float angle);
	/** Move the current party to a specified object within a specified module. */
	void moveParty(const Common::UString &module, const Common::UString &object, ObjectType type = kObjectTypeAll);
	/** Notify the module that the party leader was moved. */
	void movedPartyLeader();
	/** A script teleported an object (JumpTo*): update rooms, perception and camera. */
	void notifyObjectTeleported(Object &object);

	/** Shake the camera. */
	void shakeCamera(float duration, float intensity);

	/** Advance the module for a fixed duration (camera FX, animations) without player input. */
	void runCinematicBeat(float duration);

	/** Play a movie. */


	/** Transition the camera to a target object by tag. */


	// Party management

	/** Get the party leader. */
	Creature *getPartyLeader() const;
	/** Get the party member at a given index (0 is always the party leader). */
	Creature *getPartyMemberByIndex(int index) const;
	/** Get the count of party members including the leader. */
	int getPartyMemberCount() const;

	/** Where a creature's items and credits are: the shared party inventory (the
	 *  PC's) for the PC and party members, else the creature's own. */
	Inventory &getInventoryOf(Creature &creature);
	/** Is a specified creature a party member? */
	bool isObjectPartyMember(Creature *creature) const;
	/** Give XP to the player and every companion met so far, benched ones included. */
	void awardPartyXP(int xp);
	/** Is a NPC slot in the active party? */
	bool isNPCPartyMember(int npc) const;
	/** Is a NPC in the list of available party members? */
	bool isAvailableCreature(int npc) const;
	/** Is the player in solo mode? */
	bool isSoloMode() const;

	/** Set which party member should be the controlled character. */
	void setPartyLeader(int npc);
	/** Set which party member should be the controlled character. */
	void setPartyLeaderByIndex(int index);
	/** Enable or disable solo mode. */
	void setSoloMode(bool enabled);
	/** The party's AI style (Get/SetPartyAIStyle, read by k_inc_generic). */
	int getPartyAIStyle() const;
	void setPartyAIStyle(int style);
	/** Record a companion's current state in the party table (SaveNPCState). */
	void saveNPCState(int npc);
	/** Can the player pick this companion in party selection (Get/SetNPCSelectability)? */
	bool isNPCSelectable(int npc) const;
	void setNPCSelectable(int npc, bool selectable);

	/** Show the party selection GUI. */
	void showPartySelectionGUI(int forceNPC1, int forceNPC2);
	/** Add a NPC to the list of available party members using a template. */
	void addAvailableNPCByTemplate(int npc, const Common::UString &templ);
	/** Add an existing creature object to the available party roster. */
	void addAvailableNPCByObject(int npc, Creature *creature);
	/** Remove a NPC from the available party roster. */
	void removeAvailableNPC(int npc);
	/** Spawn an available NPC into the current area and add them to the active party. */
	/** Spawn an available companion into the area (not into the party). */
	Creature *spawnAvailableNPC(int npc, float x, float y, float z, float angle);
	/** Add a creature directly to the active party. */
	void addPartyMember(int npc, Creature *creature);
	/** Remove a creature from the active party by NPC slot. */
	void removePartyMember(int npc);
	/** Remove a creature from the active party by pointer (RemoveFromParty). */
	void removeCreatureFromParty(Creature *creature);
	/** Notify the module that the party leader has changed. */
	void notifyPartyLeaderChanged();

	// GUI management

	/** Set the return string for the 'Return to Ebon Hawk' button. */
	void setReturnStrref(uint32_t id);
	/** Set the string for the return dialog */
	void setReturnQueryStrref(uint32_t id);
	/** Enable or disable the 'Return to Ebon Hawk' button. */
	void setReturnEnabled(bool enabled);

	// Global values

	/** Get a global boolean. */
	bool getGlobalBoolean(const Common::UString &id) const;
	/** Set a global number. */
	int getGlobalNumber(const Common::UString &id) const;

	/** Set a global boolean. */
	void setGlobalBoolean(const Common::UString &id, bool value);
	/** Get a global number. */
	void setGlobalNumber(const Common::UString &id, int value);

	/** Get a global string. */
	Common::UString getGlobalString(const Common::UString &id) const;
	/** Set a global string. */
	void setGlobalString(const Common::UString &id, const Common::UString &value);
	/** A global location (Get/SetGlobalLocation); false if it was never set. */
	bool getGlobalLocation(const Common::UString &id, Location &location) const;
	void setGlobalLocation(const Common::UString &id, const Location &location);

	// Galaxy map

	/** Active in-game sub-screen ID (GetSubScreenID: 1=Equip..8=Options, 0=none). */
	void setActiveSubScreenID(int id) { _activeSubScreenID = id; }
	int getActiveSubScreenID() const { return _activeSubScreenID; }

	/** Allow script-forced ShowLevelUpGUI (e.g. Dantooine AddMultiClass). */
	void setForceNextLevelUp(bool force) { _forceNextLevelUp = force; }
	bool consumeForceNextLevelUp() {
		const bool forced = _forceNextLevelUp;
		_forceNextLevelUp = false;
		return forced;
	}

	/** Record or query SetItemNonEquippable state (persisted via globals). */
	void setItemNonEquippable(const Common::UString &tag, bool nonEquippable) {
		if (!tag.empty())
			setGlobalBoolean(Common::String::format("__item_nonequip_%s", tag.c_str()), nonEquippable);
	}
	bool isItemNonEquippable(const Common::UString &tag) const {
		return !tag.empty() && getGlobalBoolean(Common::String::format("__item_nonequip_%s", tag.c_str()));
	}

	/** Show the galaxy map GUI. */

	/** Set whether a planet is selectable by the player. */
	void setPlanetSelectable(int planet, bool selectable);
	/** Is a planet selectable by the player? */
	bool getPlanetSelectable(int planet) const;
	/** Set whether a planet is available (travel target). */
	void setPlanetAvailable(int planet, bool available);
	/** Is a planet available as a travel target? */
	bool getPlanetAvailable(int planet) const;
	/** Get the currently selected planet. */
	int getSelectedPlanet() const;
	/** Set the currently selected planet (galaxy map travel). */
	void setSelectedPlanet(int planet);

	// Reputation

	/** Get the reputation of oTarget's faction towards oSource's faction (0–100). */
	int getReputation(int sourceFaction, int targetFaction) const;
	/** Adjust the reputation of targetFaction towards sourceFaction by delta, clamped to [0, 100]. */
	void adjustReputation(int targetFaction, int sourceFaction, int delta);

	// Static utility methods

	static Common::UString getName(const Common::UString &module, const Common::UString &moduleDirOptionName);

	// Module main loop (called by the Game class)

	/** Enter the loaded module, starting it. */
	virtual void enter();

	/** Leave the running module, quitting it. */
	void leave();
	/** Add a single event for consideration into the event queue. */
	void addEvent(const Events::Event &event);
	/** Process the current event queue. */
	void processEventQueue();

	void loadSavedGame(SavedGame *save);
	void saveGame(const Common::UString &slot, const Common::UString &name);
	bool isCutsceneMode() const { return _cutsceneMode; }
	/** Seconds played in this game (kept in saves); a clock for game timers. */
	float getPlayTime() const { return _playTime; }
	/** Is a conversation running (encounter helpers must not take over the camera)? */
	bool isInConversation() const { return _inDialog; }
	/** ActionPauseConversation / ActionResumeConversation: hold the conversation while actors act. */
	void setConversationPaused(bool paused);
	bool isConversationPaused() const { return _conversationPausedSince != 0; }
	/** Request an autosave (DoSinglePlayerAutoSave); performed at the next safe frame. */
	void requestAutoSave();

	void setCinematicCamera(uint32_t cameraID, float cameraAngle, const Common::UString &cameraModel);
	/** Conversation camera shots; see CameraController. */
	void setDialogShot(int cameraAngle, Object *speaker, Object *listener);
	bool setStaticShot(uint32_t cameraID);
	bool setAnimatedShot(const Common::UString &cameraModel, uint32_t cameraAnimation);
	float getAnimatedShotLength() const;
	void setDialogPlaceableCamera(int cameraID);
	bool consumeDialogPlaceableCamera(uint32_t &cameraID);
	void clearDialogPlaceableCamera();
	void setShotFieldOfView(float fov);
	void setCameraMode(CameraMode mode, Object *target = nullptr);
	void setCinematicFocus(Object *target);
	void cameraTransitionToTarget(float blendTime);
	void cameraMoveAlongPath(Object *start, Object *end, float duration);
	void cameraHold(float duration);
	void restoreGameplayCamera(float blendTime);
	void resetToOrbit();
	void enterCinematicMode();
	void setCutsceneMode(bool enabled);
	void setPlayerInputEnabled(bool enabled);
	void playMusicStinger(const Common::UString &stinger);
	Creature *createCreatureByTemplate(const Common::UString &resRef) const;
	bool getObjectLocation(const Common::UString &object, ObjectType location,
	                       float &entryX, float &entryY, float &entryZ, float &entryAngle);
	bool isGrenadeTargeting() const;
	void beginGrenadeTargeting(const Common::UString &itemTag);
	void updateFrameTimestamp();
	Common::UString getMinimapMapId() const;

	// Pause

	/** Is the world paused (by the player, a script or auto-pause)? */
	bool isGamePaused() const;
	/** Why the world is paused. */
	PauseReason getPauseReason() const;
	/** Pause for @p reason, if its auto-pause option is on and nothing forbids
	 *  pausing (conversations, cutscenes, minigames). True if now paused. */
	bool pauseGame(PauseReason reason = kPauseReasonGeneric);
	/** Resume the world; actions queued while paused run from now on. */
	void unpauseGame();
	/** Pause or unpause, as the pause key does. */
	void toggleGamePaused();
	/** Toggle solo mode (the HUD's solo button and V key). */
	void toggleSoloMode();
	/** Toggle the party leader's stealth mode (the HUD's stealth button and G key). */
	void toggleLeaderStealth();
	/** Is the party leader sneaking? */
	bool isLeaderStealthy() const;

	// Action menus

	/** Have the party leader use an option of the HUD's action menus on @p target
	 *  (nullptr: on the leader). Queued actions wait for the game to be unpaused. */
	void useActionMenuOption(const ActionMenuOption &option, Object *target);

protected:
	/** Per-frame hook for game-specific systems (minigames, etc.). */
	virtual void onFrameUpdate(float frameTime);

	/** When true, enter() loads the area but keeps the ingame HUD hidden (cinematic handoff). */
	virtual bool deferIngameHUDOnEnter() const { return false; }
	/** Click an object with the mouse. */
	void clickObject(Object *object);
	/** Enter an object with the mouse. */
	void enterObject(Object *object);
	/** Leave an object with the mouse. */
	void leaveObject(Object *object);
	// Saved games
	/** Returns true if the current module was entered via a save-game load. */
	bool isLoadedFromSaveGame() const;

	/** Restore the saved progression of every companion (benched ones included). */
	void setSavedNPCStates(const std::map<int, CreatureInfo> &states);
	/** Restore PC inventory/equipment/stats from a save before loadPC(). */
	void setSavedPCInfo(const CreatureInfo &info);
	/** Restore available/active party roster from a save before loadParty(). */
	void setSavedPartyState(const std::map<int, Common::UString> &availableNPCs,
	                        const std::vector<SavedPartyMemberState> &members,
	                        int leaderIndex);

	// Grenade targeting

	void cancelGrenadeTargeting();
	bool handleGrenadeTargetingClick(int screenX, int screenY);

	// Conversation

	bool isConversationActive() const;
	bool isObjectInConversation(Aurora::NWScript::Object *object) const;

	void startConversation(const Common::UString &name, Aurora::NWScript::Object *owner = 0);

	static const std::map<int, Common::UString> &getCustomDialogTokens();
	static void setCustomDialogToken(int id, const Common::UString &value);

	// Animation

	void playAnimationOnActiveObject(const Common::UString &baseAnim,
	                                 const Common::UString &headAnim);

	// GUI creation

	virtual KotORBase::LoadScreen *createLoadScreen(const Common::UString &name) const = 0;

	// Object creation

	virtual KotORBase::Creature *createCreature(const Aurora::GFF3Struct &creature) const = 0;

	// Miscellaneous creation

	virtual KotORBase::CharacterGenerationInfo *createCharGenInfo(const CharacterGenerationInfo &info) const = 0;

	// Camera
	float getCameraYaw() const;
	void setCameraYaw(float yaw);
	void setCameraDistance(float distance);
	void setCameraPitch(float pitch);
	
	void setMapExplored(const Common::UString &resRef, const std::vector<bool> &data);
	const std::vector<bool> *getMapExplored(const Common::UString &resRef) const;

	void exploreAreaFully(Area *area);

	void setCameraTarget(Object *target);
	void noClicksFor(float duration);

	// Delayed object interactions

	void delayConversation(const Common::UString &name, Aurora::NWScript::Object *owner = nullptr);
	/** Open the inventory of a placeable, or of a dead creature (its loot). */
	void delayContainer(Object *container);


	void addItemToActiveObject(const Common::UString &item, int count);
	void toggleFlyCamera();
	void toggleWalkmesh();
	void toggleTriggers();
	int getNextCombatRound() const;

	/** Return the last item acquired via script events (may be null). */
	Object *getLastAcquiredItem() const;
	/** Record the last item acquired (called from createItemOnObject etc.). */
	void setLastAcquiredItem(Object *item);

	/** Spell-script context for GetSpellId / GetSpellTarget / GetSpellSaveDC / etc. */
	void setSpellScriptContext(int spellId, Object *caster, Object *target, int saveDC, bool harmful, Object *castItem = nullptr);
	void clearSpellScriptContext();
	int getSpellScriptId() const;
	Object *getSpellScriptCaster() const;
	Object *getSpellScriptTarget() const;
	int getSpellScriptSaveDC() const;
	bool getSpellScriptHarmful() const;
	Object *getSpellScriptCastItem() const;
	/** A spell cast at a location rather than an object (grenades, ActionCastSpellAtLocation). */
	void setSpellScriptTargetLocation(const glm::vec3 &location);
	/** The location the spell was cast at; false when it was cast at an object. */
	bool getSpellScriptTargetLocation(glm::vec3 &location) const;

	void setLastConversation(const Common::UString &name);
	const Common::UString &getLastConversation() const;

	/** Record the creator of the most recently applied area-of-effect. */
	void setLastAoECreator(Object *creator);
	Object *getLastAoECreator() const;

protected:
	std::unique_ptr<IngameGUI> _ingame; ///< The ingame GUI.
	std::unique_ptr<DialogGUI> _dialog; ///< Conversation/cutscene GUI.
	std::unique_ptr<DialogGUI> _computer; ///< Computer terminal GUI (optional).
	DialogGUI *_conversationGUI { nullptr }; ///< The GUI running the current conversation.

	/** The GUI running the current (or last) conversation. */
	DialogGUI &getConversationGUI() const;
	std::unique_ptr<PartySelectionGUI> _partySelection; ///< The party selection GUI.

	// Object creation

	virtual KotORBase::Creature *createCreature() const = 0;
	virtual KotORBase::Creature *createCreature(const Common::UString &resRef) const = 0;

private:
	enum ActionType {
		kActionNone   = 0,
		kActionScript = 1
	};

	struct Action {
		ActionType type;

		Common::UString script;

		Aurora::NWScript::ScriptState state;
		Aurora::NWScript::ObjectReference owner;
		Aurora::NWScript::ObjectReference triggerer;

		uint32_t timestamp;

		bool operator<(const Action &s) const;
	};

	typedef std::list<Events::Event> EventQueue;
	typedef std::multiset<Action> ActionQueue;

	// Global values

	std::map<Common::UString, bool, Common::UString::iless> _globalBooleans;
	std::map<Common::UString, int, Common::UString::iless> _globalNumbers;
	std::map<Common::UString, Common::UString, Common::UString::iless> _globalStrings;
	std::map<Common::UString, Location, Common::UString::iless> _globalLocations;

	// Journal: key = quest tag, value = entry ID
	std::map<Common::UString, uint32_t> _journal;
	/** The XP of each quest's current entry (recomputed on load). */
	std::map<Common::UString, int> _journalQuestXP;
	std::map<std::pair<Common::UString, uint32_t>, Common::UString> _journalQuestPictures;
	std::vector<JournalWorldEntry> _journalWorld;
	bool _holdWorldFadeInForDialog { false };
	uint32_t _noClicksUntil { 0 };
	std::vector<Common::UString> _messages;
	std::vector<Common::UString> _dialogMessages;
	Common::UString _returnDestinationModule { "ebo_m12aa" };

	// Area Object Persistence: key = "areaTag:objectTag", value = state
	std::map<Common::UString, std::shared_ptr<Aurora::GFF3File>> _areaObjectSaves;


	// Galaxy map planet state

	std::map<int, bool> _planetSelectable; ///< Which planets are selectable on the galaxy map.
	std::map<int, bool> _planetAvailable;  ///< Which planets are available (unlocked).
	int _selectedPlanet { -1 };            ///< The planet currently selected on the galaxy map.

	// Delayed object interactions

	struct DelayedConversation {
		Common::UString name;
		Aurora::NWScript::Object *owner;

		DelayedConversation(const Common::UString &name, Aurora::NWScript::Object *owner = nullptr);
	};

	std::unique_ptr<DelayedConversation> _delayedConversation;
	Object *_delayedContainer { nullptr };

	// Surface types

	/** A map between surface type and whether it is walkable. */
	std::vector<bool> _walkableSurfaces;


protected:
	Game &_game;
	::Engines::Console *_console;

	bool _hasModule; ///< Do we have a module?
	bool _running;   ///< Are we currently running a module?

	std::list<Common::ChangeID> _resources; ///< Resources added by the current module.

	Aurora::IFOFile _ifo; ///< The current module's IFO.

	std::unique_ptr<CharacterGenerationInfo> _chargenInfo; ///< Character generation information.
	CreatureInfo _pcInfo; ///< Abstract player character information.
	Creature *_pc; ///< The player character.

	int _currentTexturePack; ///< The current texture pack.
	Common::ChangeID _textures; ///< Resources added by the current texture pack.

	bool _exit;              ///< Should we exit the module?
	bool _loadedFromSaveGame { false }; ///< Was this module entered via a save-game load?
	bool _autoSavePending { false };    ///< DoSinglePlayerAutoSave requested, not yet written.
	bool _teleportingParty { false };   ///< Inside moveParty(); suppresses transition triggers.
	bool _loadingSavedGame { false };   ///< A save was loaded in-game; replaceModule() keeps its state.
	uint32_t _conversationPausedSince { 0 }; ///< Timestamp of ActionPauseConversation, 0 if not paused.
	bool _tutorialWindowsEnabled { true };
	std::vector<int> _pendingTutorialWindows;
	bool _workbenchRequested { false }; ///< ShowUpgradeScreen/ActionWorkbench, handled next frame.

	StatusSummary _statusSummary;
	PazaakCollection _pazaakCollection;
	HUDNotifications _hudNotifications;    ///< The HUD's notification icons.
	float _statusSummaryWait { 0.0f }; ///< Seconds play has been free with a summary waiting.

	bool _creditsRequested { false }; ///< StartCreditSequence, handled next frame.
	bool _creditsRunning { false };
	bool _creditsTransparent { false };
	bool _hasSavedPCPosition { false }; ///< Place the party at _savedPCPosition on enter().
	glm::vec3 _savedPCPosition { 0.0f, 0.0f, 0.0f };

	Common::UString _module;    ///< The current module's name.
	Common::UString _newModule; ///< The module we should change to.

	Common::UString _entryLocation; ///< The tag of the object in the start location for this module.
	ObjectType      _entryLocationType; ///< The type(s) of the object in the start location for this module.

	/** Dialog stunt models, declared before the area so they outlive its creatures (creatures may still play their animations). */
	std::map<Common::UString, std::unique_ptr<Graphics::Aurora::Model>, Common::UString::iless> _stuntModels;
	std::unique_ptr<Area> _area; ///< The current module's area.
	std::unique_ptr<MinigameRuntime> _minigame; ///< The area's running minigame, if any.

	std::unique_ptr<Graphics::Aurora::FadeQuad> _fade;

	EventQueue  _eventQueue;
	ActionQueue _delayedActions;

	PartyLeaderController _partyLeaderController;
	PartyController _partyController;
	CameraController _cameraController;
	RoundController _roundController;

	uint32_t _prevTimestamp;
	float _frameTime;
	bool _inDialog;
	int _runScriptVar;
	bool _soloMode;

	Common::UString _grenadeItemTag;
	bool _grenadeTargetingActive { false };

	std::vector<SavedPartyMemberState> _savedPartyMembers;
	/** Last known state of each companion (by NPC slot) for this session, so
	 *  that rebuilding them from their template (module change, party
	 *  selection) keeps their levels, XP, gear and HP. */
	std::map<int, CreatureInfo> _npcStates;
	/** AddToParty members (template, state) carried across a module change. */
	std::vector<std::pair<Common::UString, CreatureInfo>> _temporaryPartyMembers;
	std::map<int, Common::UString> _savedAvailableNPCs;
	int _savedPartyLeaderIndex { 0 };
	bool _hasSavedPartyState { false };
	int _activeSubScreenID { 0 };
	bool _forceNextLevelUp { false };
	bool _playerInputEnabled { true };
	bool _cutsceneMode { false };
	int _userDefinedEventNumber { 0 };
	/** SignalEvent(EventUserDefined) calls, delivered at the next frame. */
	std::vector<std::pair<Aurora::NWScript::ObjectReference, int>> _queuedUserDefinedEvents;
	float _playTime { 0.0f };
	std::map<Common::UString, std::vector<bool>> _exploredMaps;
	bool _inBattleMusic { false };  ///< Is the battle music track currently playing?
	PartyRevivalTimer _revivalTimer;       ///< Fallen party members getting back up.
	DeathSequence _deathSequence;          ///< The slow fade when the whole party has fallen.
	Object *_lastAcquiredItem { nullptr }; ///< Last item acquired via script events.
	int _spellScriptId { -1 };
	Object *_spellScriptCaster { nullptr };
	Object *_spellScriptTarget { nullptr };
	int _spellScriptSaveDC { 12 };
	bool _spellScriptHarmful { false };
	Object *_spellScriptCastItem { nullptr };
	bool _spellScriptHasTargetLocation { false };
	glm::vec3 _spellScriptTargetLocation { 0.0f, 0.0f, 0.0f };
	Common::UString _lastConversation;
	Object *_lastAoECreator { nullptr };
	int  _dialogPlaceableCameraID { -1 };
	bool _dialogPlaceableCameraPending { false };

	bool _moviePlaying { false }; ///< Is a full-screen movie currently playing?
	/** Frame locks the module holds while updating the world and running
	 *  scripts. A movie a script starts releases them while it plays: videos
	 *  only advance while frames are rendered. */
	uint32_t _frameLocksHeld { 0 };

	void lockFrame();
	void unlockFrame();

	PauseState _pause;
	AutoPauseMonitor _autoPauseMonitor;
	float _autoPauseScanTimer { 0.0f };
	/** Item uses from the action menus, waiting for the game to be unpaused. */
	std::vector<std::function<void()>> _unpauseCommands;
	std::vector<Common::UString> _movieQueue; ///< Movies queued for PlayMovieQueue.

private:
	// Unloading

	/** Unload the whole shebang.
	 *
	 *  @param completeUnload Also unload the PC and texture packs.
	 *                        true:  completely quit the module
	 *                        false: the PC can be transferred to a new module.
	 */
	void unload(bool completeUnload = true);

	void unloadResources();
	void unloadIFO();
	void unloadArea();
	void unloadTexturePack();

	// Loading

	void load();
	void loadState(const Aurora::GFF3Struct &gff);
	void saveState(Aurora::GFF3WriterStruct &gff) const;

	void loadResources();
	void loadIFO();
	void loadArea();
	void loadPC();
	void loadParty();
	/** Load the surface types. */
	void loadSurfaceTypes();

	/** Load the actual module. */
	void loadModule(const Common::UString &module, const Common::UString &entryLocation,
	                ObjectType entryLocationType);

	/** Schedule a change to a new module. */
	void changeModule(const Common::UString &module, const Common::UString &entryLocation = "",
	                  ObjectType entryLocationType = kObjectTypeAll);

	void update(uint32_t frameTime);

	/** Actually replace the currently running module. */
	void replaceModule();

	// Party

	void updateCurrentPartyGUI();

	// Minimap

	void initMinimap();
	void updateMinimap();
	std::vector<MapPin> collectMapPins() const;


	bool getEntryObjectLocation(float &entryX, float &entryY, float &entryZ, float &entryAngle);
	void getEntryIFOLocation(float &entryX, float &entryY, float &entryZ, float &entryAngle);

	void enterArea();
	void leaveArea();

	void handleEvents();
	void handleActions();

	/** What currently forbids pausing. */
	PauseBlockers getPauseBlockers() const;
	/** Push the world's timers (DelayCommand, combat rounds, ...) back by @p ms. */
	void shiftWorldTimers(uint32_t ms);
	/** Look for the events that auto-pause the game. */
	void updateAutoPause();
	/** Run an item use now, or once the game is unpaused. */
	void runWhenUnpaused(const std::function<void()> &command);
	/** Run the item uses queued while paused (at a safe point of the frame). */
	void runUnpauseCommands();
	/** Use an item from the action menus: on the user, or thrown at the target. */
	void useActionMenuItem(const Common::UString &tag, uint32_t userID, uint32_t targetID);

	void updateSoundListener();
	void updateSelection();

	void handleDelayedInteractions();
	void processAutoSave();
	void processTutorialWindows();
	void processQueuedUserDefinedEvents();
	void resetSessionState();
	/** Create a companion from its template and restore its known state. */
	Creature *createPartyNPC(int npc, const Common::UString &templ);
	void rememberNPCState(int npc, const Creature &creature);
	void openContainer(Object *container);

	void notifyCombatRoundBegan(int round);
	void notifyCombatRoundEnded(int round);

	/**
	 * Tick NPC combat AI: hostile NPCs within perception range will auto-queue
	 * an attack action against the nearest party member.  Party members that are
	 * not the current leader will auto-attack any NPC that is attacking the party.
	 */
	void updateCombatAI();

	/** Switch ambient/battle music depending on whether any creature is in combat. */
	void updateBattleMusic();

	/** Award XP to the party for creatures that died this frame. */
	void updateXPOnKill();

	/** Heartbeat: out-of-combat Force regeneration. */
	void updateOutOfCombatRecovery();

	/** Each frame: show the status summary once play has been free for a moment. */
	void updateStatusSummary();
	/** After the status summary: the alignment movie script, and once per
	 *  game the level-up prompt (as KotOR.js). */
	void runAfterStatusSummary();
	/** Count down the HUD's notification icons and show the lit ones. */
	void updateHUDNotifications(float dt);

	/** Each frame: fallen party members get up once no hostile has seen the
	 *  party for a while, and the far-off rejoin the leader. */
	void updatePartyRevival();
	/** Slow the world down during the death sequence; returns the time scale. */
	float updateDeathSequence();
	/** The death fade is over: show the death GUI. */
	void finishDeathSequence();
	/** Restart the fade quad on the death sequence's current fade. */
	void applyDeathFade();
	/** Does a living hostile creature see a member of the party? */
	bool isPartySeenByHostile() const;
	/** Revive the fallen party members; bring those far away to the leader. */
	void reviveParty();

	/** Is this creature hostile to the player's party? */
	bool isHostileToParty(const Creature *creature) const;

	friend class Area;
	friend class ActionExecutor;
	friend class Console;
	friend class DialogGUI;
	friend class Functions;
	friend class KotOR::Game;
	friend class PartyLeaderController;
	friend class SavedGame;
	friend class Game;
	friend class RoundController;
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_MODULE_H
