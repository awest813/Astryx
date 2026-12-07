# What KotOR.js can teach us

[KotOR.js](https://github.com/KobaltBlu/KotOR.js) is a TypeScript
reimplementation of the Odyssey engine. Like xoreos it is GPL-3.0, so its
logic can be carried over with credit. Much of its newer code reads as if
it came from studying the original executable: comments name the original
functions, and its tests use concrete numbers. Those parts are a good
reference where we have no game data to check against. Its older code
(e.g. `getTalentBest`) is simpler than ours and is not.

Compared against KotOR.js `master` as of 2026-12-05. Paths below are in
`src/` of that repository.

## Already applied

| Area | KotOR.js | Change here |
|---|---|---|
| Container credits | `engine/actions/item-transfer.ts` | Credits items (baseitems `itemtype` 23 / row 57) taken from a container become party gold instead of an inventory item. |
| Kill experience | `engine/module/creature/death-experience.ts` | xptable.2da read by position (row = level − 1, CR n → column n + 1), CR truncated, level from experience, npc.2da rows 9/10 `PercentXP`, rounded up, any hostile death counts. |
| Corpse loot | `engine/module/creature/CreatureDeathCorpseService.ts`, `Placeable` transfer code | A destroyable dead creature outside the party offers only droppable items (entry `Dropable`, else the UTI's, else not), carried and equipped, plus its UTC `Gold`. No body bag model is spawned; the corpse is used instead. What creatures carry is saved with the area. |
| Pazaak | `engine/managers/PazaakManager.ts`, `engine/minigames/`, `MenuPazaakGame.ts` | Shuffled 40-card main deck across sets, four side cards dealt from the side deck, the player always opens, one side card a turn, bust checked at the end of the turn, auto-stand on 20 or nine cards, no full-board win (KotOR II only), the stepped opponent AI, `pazaakdecks.2da` decks, set/match messages and sounds, the wager capped at the player's credits, the opponent's pauses (0.5 s at the turn's start, 0.4 s before and 1 s after each card). KotOR II's Flip/Double cards are gone. |
| Pazaak cards | `MenuPazaakSetup.ts`, `MenuPazaakWager.ts`, `PartyManager.ts`, `InventoryManager.ts` | The wager screen (1 to the maximum, quit is a loss with nothing wagered); the side deck setup from the cards owned (18 card kinds in rows of six, ten slots, confirmed with 32322); a new game's two each of +1 to +5; card items (base item 86, model variation = card) join the collection; `PT_PAZAAKCARDS` (19 entries, the last a byte 0) and `PT_PAZSIDELIST` in the party table. |
| Credits | `engine/games/kotor/menu/MenuCredits.ts` | `StartCreditSequence` rolls the `credits` GUI: each `credits.2da` `Name` section fades in 1 s, holds until 3 s, fades out, the next follows at 2 s; the last scrolls all sections (305 / list height seconds a line) over the `credits` music; a click ends it. `IsCreditSequenceInProgress` reports it. |
| Revival | `engine/managers/GameOverManager.ts` | Fallen party members get up after 5 s without a living hostile (reputation ≤ 10) seeing the party, checked once a second; members over 40 m from the leader rejoin it in formation 0; the K1 death message 42351 when all fall. |
| Death fade | `engine/managers/GameOverManager.ts` | When the whole party falls the world slows down on KotOR.js' log curve (to 0.2 after 4 s) while the screen waits 12 s and fades to black in 1 s; input hurries the fade to 0.5 s unless it is over 85 % done. The message and load menu come after the fade here. |
| Status summary | `engine/rules/statusSummary.ts`, `StatusSummaryManager.ts`, `MenuStatusSummary.ts` | The K1 rows (journal, credits with net change, XP, stealth XP, dark/light/net shift, items received by name, items lost), their TLK strings, suppression, the alignment sounds, shown 0.25 s after play is free. Also fixed `AdjustAlignment`, which read its direction as the shift. |
| Journal quest XP | `engine/managers/JournalManager.ts`, `engine/dialog/DLGNode.ts` | `AddJournalQuestEntry` only moves forward without `bAllowOverrideHigher`; `global.jrl` `XP_Percentage` × the quest's `PlotIndex` `plot.2da` XP, rounded, kept per quest and awarded on each update (listed in the summary from conversations). DLG lines apply their `Quest`/`QuestEntry` (they never did) and `PlotIndex` × `PlotXPPercentage` XP. |
| HUD icons | `engine/managers/UINotificationManager.ts`, `StatusSummaryManager.ts`, `InGameOverlay.ts`, `MenuManager.ts` | Each status summary row lights its HUD icon for 10 s when the summary shows, with one `gui_quest` sound; the icons' fill pulses 1 ↔ 0.4 alpha, 0.75 s each way. |
| After the summary | `StatusSummaryManager.ts`, `rules/statusSummary.ts`, `JournalManager.ts` | Quest sounds (`guisounds.2da` 13 new, 14 done), the alignment visual effect (9014 dark, 9015 light), `k_align_movie` after the panel and, once a game, `k_level_dlg` when the player can level up. |
| Script natives | `engine/nwscript/NWScriptDefK1.ts` | Confirms `VectorToAngle` 0–360, decimal `StringToInt`, zero `VectorNormalize`. |
| Endar & Taris retail GUIs | `MenuLevelUp.ts`, `MenuStore.ts`, `MenuGalaxyMap.ts`, `MenuMap.ts`, `MenuInventory.ts`, `MenuJournal.ts` | Verified against retail KotOR I `chitin.key`: `LevelUpGUI` now loads `leveluppnl` with 5-step flow; `StoreGUI` loads `store` (`LB_SHOPITEMS`/`LB_INVITEMS`/`BTN_Examine`/`BTN_Accept`/`BTN_Cancel`) without null crash; `GalaxyMapMenu` uses `planetary.2da` `guitag` (`LBL_Planet_*`), `BTN_ACCEPT` runs `k_sup_galaxymap`, `BTN_BACK` closes; `MenuMap` uses `LBL_Map`, `LBL_Area`, `LBL_MapNote`, `BTN_PRTYSLCT`, runs `k_sup_guiopen` on open and `k_sup_gohawk` on `BTN_RETURN`; `MenuJournal` uses `LB_ITEMS`/`LBL_ITEM_DESCRIPTION`/`BTN_SWAPTEXT`; `MenuInventory` uses `LB_DESCRIPTION` and `LBL_CREDITS_VALUE`; `WorkbenchMenu` loads `upgradeitems`/`upgrade` with `BTN_BACK`. |
| Case-insensitive globals & tags | `GlobalVariableManager.ts`, `ModuleObjectManager.ts` | `_globalBooleans`/`_globalNumbers`/`_globalStrings`/`_globalLocations` and `ObjectContainer::_objectsByTag` now use `Common::UString::iless` (fixes Taris Dueling Ring `Tar_Duel`/`tar_duel`, `DeadeyeDun021`/`deadeyedun021`, Zelka Forn, etc.). |
| Taris Rancor & container items | `ModulePlaceable` / `DestroyObject` | `GetItemPossessedBy` now supports `Placeable` containers (case-insensitive tag/template matching, e.g. `tar05_corpsepile` `tar05_synthodor`), and `DestroyObject` removes live script `Item`s from owning `Creature` or `Placeable` inventories. |
| Swoop timer, Pazaak cards, rapid transit | `NWScriptDefK1.ts`, `PazaakCards.ts`, retail `chitin.key` | `GetTimeHour/Minute/Second/Millisecond` now wrap (`% 24`, `% 60`, `% 60`, `% 1000`) so `tar_m03mg` swoop race timing isn't triple-counted; `GetModuleFileName` returns module resref (`getResRef()`) instead of display name; `GetItemInSlot` defaults to `OBJECT_SELF`; Pazaak card `ModelVariation` is 1-based (`1..18` → `0..17`, verified against retail `g_i_pazcard_001..018.uti`); `ShowTutorialWindow(1)` maps to `tutorial.2da` row 40 (`Return_To_Base`). |
| Stores (`GIT` `StoreList` & `.utm`) | `MenuStore.ts`, `ModuleStore.ts` | `Area::loadGIT` now loads `StoreList` and `CreateObject` supports `OBJECT_TYPE_STORE` (previously no stores were ever instantiated); `Store` loads `.utm` `Tag`/`LocName`/`MarkUp`/`MarkDown`/`BuySellFlag`/`ItemList`/`Infinite`, uses exact OG pricing (`floor((MarkUp+bonus)*cost/100)`), and preserves infinite stock (`TLK 41951`). |
| Disguises, Stealth & Computer Cameras | `ModuleCreature.ts`, `InGameComputer.ts`, retail `ptar_sitharmor.uti` | Equipping items with `Disguise` (`itempropdef` row 59, e.g. Taris Sith Armor → `appearance.2da` row 28) now updates model, sounds, and `GetAppearanceType()`; stealth mode moves at walk speed; computer terminal static camera nodes (`CameraAngle == 4`) switch to the room's GIT camera; computer counters count retail `g_i_progspike01` / `g_i_parts01`; `GetNumStackedItems`/`SetItemStackSize` sync with owning `Inventory` counts; `CreateItemOnFloor` drops at location. |
| Minigame animations, Dialog tokens, BarkString & Combat Feedback | `GameMenu.ts`, `DLGNode.ts`, `MenuMessages.ts` | `MinigameRuntime::playAnimation`/`removeAnimation` now animate camera and track models as well as parts (`camshake1`, turret `HudRot_*`, swoop `gear*`); `DialogGUI::preprocessEntry` strips `##` comments and `{...}` stage directions and expands `<FullName>`, `<FirstName>`, `<LastName>`, and gender tokens; `BarkString` displays floating text, logs dialog history, and plays `dialog.tlk` VO; `MenuMessages` wires `LB_MESSAGES` + `LB_DIALOG` toggled by `BTN_SHOW`; `Creature::executeAttack` logs d20 attack/deflect/damage rolls to Feedback and displays Floating Numbers when enabled; `rollSavingThrow` applies d20 natural 1/20 rules. |
| Camera audit & polish | `FollowerCamera.ts`, `AreaCamera.ts`, `camerastyle.2da` | `Area::loadCameraStyle` now reads `rotation`, `speed`, and `fl_*` freelook fields; `CameraController` uses `camerastyle.2da` rotation speed with OG accel/decel (`500`/`2000°/s²`), Left/Right arrow keys, right-click mouse drag, `CapsLock` first-person look mode, `0.50 m` wall-collision personal-space pad with bidirectional distance smoothing, dialog camera wall-collision pull-in (`0.35 m` pad), OG death-camera orbit (`30°/s`, pitch → 90°, distance → 3 m, height 0.75 → 0 m), and exact `_orbitYaw` + FOV restore after cutscenes. |
| Endar Spire & global static/animated cutscenes | `DLGObject.ts`, retail `end_m01aa.rim`/`end_m01ab.rim` | `Area::loadGIT` now reads retail `"CameraList"` (previously `"Camera List"` with a space, which loaded 0 static cameras in every module — Endar Spire has 40 in `m01aa` and 6 in `m01ab`); `AnimatedCut` stunt dialogs (`m01aa_c01.dlg`) now face stunt actors to 0° and skip `makeLookAtPC`/`playTalkAnimations` so `CUT%03dW` animations align with `m01aa_c01_cam`. |

## Worth doing next

All four items found on 2026-12-05 are applied, and so are the four
things they left out (journal quest XP, the death fade, the Pazaak cards,
the HUD icons), and the summary's sounds, effect and scripts, and the
Pazaak tutorial (`PazaakTutorialDriver.ts`), and the Feedback menu
(`MenuFeedback.ts`): Status Summary, Tutorial Popups, Subtitles, Mini Map
and Hide Unequippable act, with the proficiency and use limit checks of
`action-menu-usable-pure.ts`. Its `ModuleItemProperty` table also showed
our item property types were the wrong rows; they're fixed.

## Checked and not taken

- **AI talents:** KotOR.js `getTalentBest` returns the lowest `maxCR` and
  ignores the inclusion/exclusion arguments; ours (highest `maxcr` not
  above nCRMax) is the more plausible reading of "best".
- **`Random(n)` with negative n:** KotOR.js returns a negative roll; we
  return 0. Neither is verified.
- **Tutorial windows:** KotOR.js knows the same two K1 mappings (2 → 42,
  0 → 9) that we already use.


### Full-Campaign Parity (Dantooine, Star Map Planets, Leviathan, Star Forge)
- **`EffectDisguise` (`src/engine/effects/EffectDisguise.ts`, `GameEffectNWScriptEffectType.ts`)**: `EFFECT_TYPE_DISGUISE` is `62`; applying it overrides the creature's `appearance.2da` row and reloads its model (used for the Manaan ocean floor and Leviathan spacewalk environmental suits), and removing it restores the original appearance.
- **`SetItemNonEquippable` (`NWScriptDefK1.ts:3957`)**: Takes `(object oItem, int bNonEquippable)` and toggles equippability both ON and OFF (used in Taris arenas and Tatooine Sand People disguise transitions); enforced in both `MenuEquipment` and `ActionEquipItem`.
- **`AddMultiClass` (`NWScriptDefK1.ts:5665`)**: No-op if the creature already has the class; grants core Jedi level-1 feats and refreshes max/current Force points on Dantooine (`k_pdan_makejedi`).
- **`DuplicateHeadAppearance` (`NWScriptDefK1.ts:7169`)**: Copies the source creature's appearance onto the target creature (used in `STUNT_31b_s.rim:k_scene_start` for the Leviathan Revan reveal).
- **`GetAttemptedMovementTarget` (`Creature.ts:325`)**: Tracks the last object targeted by `ActionMoveToObject` / `ActionForceMoveToObject` / `ActionForceFollowObject`.
- **`SetAvailableNPCId` (`NWScriptDefK1.ts:10480`)**: Registers the live creature object with the available NPC slot (`danm13_s.rim:k_pdan_13_area`).
- **Retail GIT `'List'`**: Top-level GIT `'List'` structs store ground-placed `.uti` items (`danm14ae.rim`, `liv_m99aa.rim`).
