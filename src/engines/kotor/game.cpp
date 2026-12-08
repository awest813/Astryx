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
 *  The context handling the gameplay in Star Wars: Knights of the Old Republic.
 */

#include <cassert>
#include <cstdlib>

#include <algorithm>

#include "src/common/filepath.h"
#include "src/common/filelist.h"
#include "src/common/configman.h"
#include "src/common/util.h"

#include "src/graphics/graphics.h"

#include "src/events/events.h"

#include "src/sound/sound.h"

#include "src/engines/aurora/util.h"

#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/effect.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/levelup.h"
#include "src/engines/kotorbase/store.h"
#include "src/engines/kotorbase/objectcontainer.h"

#include "src/engines/kotor/game.h"
#include "src/engines/kotor/kotor.h"
#include "src/engines/kotor/console.h"
#include "src/engines/kotor/module.h"

#include "src/engines/kotor/gui/main/main.h"
#include "src/engines/kotor/savedgame.h"

#include "src/engines/kotor/script/functions.h"
#include "src/engines/kotor/gui/chargen/chargeninfo.h"
#include "src/engines/kotor/gui/ingame/menu.h"
#include "src/engines/kotor/gui/ingame/menu_abi.h"
#include "src/engines/kotor/gui/ingame/galaxymap.h"
#include "src/engines/kotor/gui/ingame/levelup.h"
#include "src/engines/kotor/gui/ingame/levelup_abilities.h"
#include "src/engines/kotor/gui/ingame/levelup_skills.h"
#include "src/engines/kotor/gui/ingame/levelup_feats.h"
#include "src/engines/kotor/gui/ingame/levelup_forcepowers.h"
#include "src/engines/kotor/gui/ingame/workbench.h"
#include "src/engines/kotor/gui/ingame/store.h"

namespace Engines {

namespace KotOR {

Game::Game(KotOREngine &engine, Engines::Console &console, const Version &gameVersion) :
		KotORBase::Game(console),
		_engine(&engine),
		_gameVersion(&gameVersion) {

	_functions = std::make_unique<Functions>(*this);
	collectModules();
}

Game::~Game() {
}

KotORBase::Functions &Game::getFunctions() {
	return *_functions;
}

void Game::run() {
	_module = std::make_unique<Module>(*this, *_console);

	if (const char *tourDir = std::getenv("ASTRYX_SCREENSHOT_TOUR")) {
		const Common::UString outDir(tourDir);
		auto pumpFrames = [&](int count, bool tickModule) {
			for (int i = 0; i < count && !EventMan.quitRequested(); ++i) {
				Events::Event ev;
				while (EventMan.pollEvent(ev)) {
					if (tickModule)
						_module->addEvent(ev);
				}
				if (tickModule)
					_module->processEventQueue();
				EventMan.delay(25);
			}
		};
		auto snap = [&](const char *name, bool tickModule) {
			pumpFrames(8, tickModule);
			GfxMan.takeScreenshotToFile(outDir + "/" + name);
			pumpFrames(10, tickModule);
		};

		const bool endgameOnly    = std::getenv("ASTRYX_SCREENSHOT_ENDGAME") != nullptr;
		const bool sideQuestsOnly = std::getenv("ASTRYX_SCREENSHOT_SIDEQUESTS") != nullptr;
		const bool leviathanOnly  = std::getenv("ASTRYX_SCREENSHOT_LEVIATHAN") != nullptr;
		const bool tarisKorrOnly  = std::getenv("ASTRYX_SCREENSHOT_TARIS_KORR") != nullptr;
		const bool hrakertOnly    = std::getenv("ASTRYX_SCREENSHOT_HRAKERT") != nullptr;
		const bool act2Only       = std::getenv("ASTRYX_SCREENSHOT_ACT2") != nullptr;
		const bool act1Only       = std::getenv("ASTRYX_SCREENSHOT_ACT1") != nullptr;
		const bool dantooineOnly  = std::getenv("ASTRYX_SCREENSHOT_DANTOOINE") != nullptr;
		const bool menusOnly      = std::getenv("ASTRYX_SCREENSHOT_MENUS") != nullptr;
		const bool starMapOnly    = std::getenv("ASTRYX_SCREENSHOT_STARMAPS") != nullptr;

		if (endgameOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kShots[] = {
				{ "unk_m42aa", "end_01_lehon_elders.bmp" },
				{ "unk_m44aa", "end_02_rakatan_temple.bmp" },
				{ "unk_m44ac", "end_03_temple_summit.bmp" },
				{ "sta_m45aa", "end_04_star_forge_deck1.bmp" },
				{ "sta_m45ab", "end_05_star_forge_deck2.bmp" },
				{ "sta_m45ac", "end_06_star_forge_command.bmp" }
			};
			_module->load(kShots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kShots); ++i) {
					if (i > 0)
						_module->load(kShots[i].mod);
					pumpFrames(40, true);
					snap(kShots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (sideQuestsOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kShots[] = {
				{ "liv_m99aa", "sq_01_yavin_station.bmp" },
				{ "tar_m03mg", "sq_02_taris_swoop.bmp" },
				{ "tat_m17mg", "sq_03_tatooine_swoop.bmp" },
				{ "manm26mg",  "sq_04_manaan_swoop.bmp" },
				{ "manm26ab",  "sq_05_manaan_court.bmp" }
			};
			_module->load(kShots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kShots); ++i) {
					if (i > 0)
						_module->load(kShots[i].mod);
					pumpFrames(40, true);
					snap(kShots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (leviathanOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kShots[] = {
				{ "ebo_m40aa", "lev_01_ebon_hawk_captured.bmp" },
				{ "lev_m40aa", "lev_02_detention_block.bmp" },
				{ "lev_m40ab", "lev_03_command_deck.bmp" },
				{ "lev_m40ad", "lev_04_bridge_saul.bmp" },
				{ "lev_m40ac", "lev_05_hangar_malak.bmp" },
				{ "M12ab",     "lev_06_turret_minigame.bmp" },
				{ "ebo_m40ad", "lev_07_post_leviathan_hawk.bmp" }
			};
			_module->load(kShots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kShots); ++i) {
					if (i > 0)
						_module->load(kShots[i].mod);
					pumpFrames(45, true);
					snap(kShots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (tarisKorrOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kShots[] = {
				{ "tar_m02ae",  "tk_01_taris_cantina.bmp" },
				{ "tar_m09aa",  "tk_02_taris_sith_base.bmp" },
				{ "tar_m10aa",  "tk_03_taris_vulkar_base.bmp" },
				{ "korr_m33aa", "tk_04_korriban_dreshdae.bmp" },
				{ "korr_m35aa", "tk_05_korriban_academy.bmp" },
				{ "korr_m37aa", "tk_06_korriban_ajunta_pall.bmp" },
				{ "korr_m39aa", "tk_07_korriban_naga_sadow.bmp" }
			};
			_module->load(kShots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kShots); ++i) {
					if (i > 0)
						_module->load(kShots[i].mod);
					pumpFrames(40, true);
					snap(kShots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (hrakertOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			_module->load("manm28aa");
			if (_module->isLoaded()) {
				_module->enter();
				pumpFrames(40, true);
				snap("hrakert_01_station.bmp", true);

				// Apply Manaan Envirosuit EffectDisguise(181) before transitioning to Sea Floor (exact airlock flow)
				if (KotORBase::Creature *pc = _module->getPC())
					pc->applyEffect(KotORBase::Effect(KotORBase::kKotOREffectDisguise, 181));
				_module->load("manm28ab");
				pumpFrames(40, true);
				snap("hrakert_02_seafloor_suit.bmp", true);

				// Enter Kolto Control (k_pman_28c_area fades out then fades in after removing the Envirosuit)
				_module->load("manm28ac");
				pumpFrames(160, true);
				snap("hrakert_03_kolto_control.bmp", true);

				// Put Envirosuit back on and enter Hrakert Rift (Progenitor & Star Map sea floor)
				if (KotORBase::Creature *pc = _module->getPC())
					pc->applyEffect(KotORBase::Effect(KotORBase::kKotOREffectDisguise, 181));
				_module->load("manm28ad");
				pumpFrames(40, true);
				snap("hrakert_04_rift_starmap.bmp", true);

				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (act2Only) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kAct2Shots[] = {
				{ "danm14aa",  "act2_01_dantooine_sky_grass.bmp" },
				{ "tat_m18aa", "act2_02_tatooine_dune_sea.bmp" },
				{ "kas_m23aa", "act2_03_kashyyyk_walkway.bmp" },
				{ "kas_m24aa", "act2_04_kashyyyk_shadowlands.bmp" },
				{ "manm28aa",  "act2_05_manaan_underwater.bmp" },
				{ "korr_m36aa","act2_06_korriban_valley.bmp" },
				{ "lev_m40ab", "act2_07_leviathan_bridge.bmp" },
				{ "unk_m41aa", "act2_08_lehon_beach_grass.bmp" },
				{ "sta_m45ad", "act2_09_star_forge_malak.bmp" }
			};
			_module->load(kAct2Shots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kAct2Shots); ++i) {
					if (i > 0)
						_module->load(kAct2Shots[i].mod);
					pumpFrames(40, true);
					snap(kAct2Shots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (act1Only) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kAct1Shots[] = {
				{ "end_m01ab", "act1_01_endar_spire_bridge.bmp" },
				{ "tar_m02aa", "act1_02_taris_upper_south.bmp" },
				{ "tar_m03aa", "act1_03_taris_lower_city.bmp" },
				{ "tar_m04aa", "act1_04_taris_undercity.bmp" },
				{ "tar_m05aa", "act1_05_taris_sewers.bmp" },
				{ "tar_m08aa", "act1_06_taris_daviks_estate.bmp" },
				{ "ebo_m12aa", "act1_07_ebon_hawk.bmp" }
			};
			_module->load(kAct1Shots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kAct1Shots); ++i) {
					if (i > 0)
						_module->load(kAct1Shots[i].mod);
					pumpFrames(40, true);
					snap(kAct1Shots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (dantooineOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			const struct { const char *mod; const char *file; } kDanShots[] = {
				{ "danm14aa", "dan_01_courtyard.bmp" },
				{ "danm14ab", "dan_02_matale_grounds.bmp" },
				{ "danm14ac", "dan_03_grove.bmp" },
				{ "danm14ae", "dan_04_crystal_cave.bmp" },
				{ "danm15",   "dan_05_ancient_ruins.bmp" },
				{ "danm16",   "dan_06_sandral_estate.bmp" }
			};
			_module->load(kDanShots[0].mod);
			if (_module->isLoaded()) {
				_module->enter();
				for (size_t i = 0; i < ARRAYSIZE(kDanShots); ++i) {
					if (i > 0)
						_module->load(kDanShots[i].mod);
					pumpFrames(40, true);
					snap(kDanShots[i].file, true);
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		if (menusOnly) {
			_module->loadTexturePack();
			std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
			_module->usePC(*pcInfo);
			_module->load("ebo_m12aa");
			if (_module->isLoaded()) {
				_module->enter();
				pumpFrames(20, true);
				if (KotORBase::Creature *pc = _module->getPC()) {
					pc->getCreatureInfo().incrementClassLevel(KotORBase::kClassSoldier);
					pc->getCreatureInfo().incrementClassLevel(KotORBase::kClassSoldier);
					KotORBase::applyJediClass(*pc, KotORBase::kClassJediGuardian);
					pc->getCreatureInfo().setSkillRank(KotORBase::kSkillComputerUse, 3);
					pc->getCreatureInfo().setSkillRank(KotORBase::kSkillDemolitions, 2);
					pc->getCreatureInfo().setSkillRank(KotORBase::kSkillAwareness, 4);
					pc->getCreatureInfo().setSkillRank(KotORBase::kSkillPersuade, 5);
					pc->getCreatureInfo().setSkillRank(KotORBase::kSkillRepair, 2);
					pc->getCreatureInfo().setSkillRank(KotORBase::kSkillTreatInjury, 4);
					pc->getCreatureInfo().addForcePower(1);
					pc->getCreatureInfo().addForcePower(2);
					pc->setCurrentXP(10500);
					pc->getInventory().addItem("g_w_lghtsbr01", 1);
					pc->getInventory().addItem("g_w_sbrcrstl01", 1);
					pc->getInventory().addItem("g_w_sbrcrstl14", 1);
					pc->getInventory().addItem("g_i_medeqpmnt01", 5);
					pc->getInventory().addItem("g_w_fraggren01", 3);
					pc->getInventory().setGold(1250);
					pc->equipItem("g_w_lghtsbr01", KotORBase::kInventorySlotRightWeapon);
					_module->addDialogMessage("Master Zhar: The Force is strong with you, Padawan.");
					_module->addDialogMessage("Bastila: We must find the Star Map in the ancient ruins.");

					{
						Menu menu(*_module, _console);
						menu.show();
						menu.showMenu("BTN_CHAR");
						snap("menu_01_character.bmp", false);
						menu.showMenu("BTN_ABI");
						snap("menu_02_abilities_skills.bmp", false);
						menu.showMenu("BTN_MSG");
						snap("menu_03_messages.bmp", false);
						menu.showMenu("BTN_JOU");
						snap("menu_04_journal.bmp", false);
						menu.showMenu("BTN_OPT");
						snap("menu_05_options.bmp", false);
						menu.hide();
					}
					{
						MenuAbilities abi(*_module, _console);
						abi.show();
						abi.setTab(MenuAbilities::kTabFeats);
						snap("menu_06_abilities_feats.bmp", false);
						abi.setTab(MenuAbilities::kTabPowers);
						snap("menu_07_abilities_powers.bmp", false);
						abi.hide();
					}
					{
						LevelUpGUI lvl(*_module, *pc, _console);
						lvl.show();
						snap("menu_08_levelup_main.bmp", false);
						lvl.hide();
					}
					{
						KotORBase::CreatureInfo copy = pc->getCreatureInfo();
						LevelUpSkillsMenu sk(copy);
						sk.show();
						snap("menu_09_levelup_skills.bmp", false);
						sk.hide();
					}
					{
						KotORBase::CreatureInfo copy = pc->getCreatureInfo();
						LevelUpFeatsMenu ft(copy);
						ft.show();
						snap("menu_10_levelup_feats.bmp", false);
						ft.hide();
					}
					{
						KotORBase::CreatureInfo copy = pc->getCreatureInfo();
						LevelUpForcePowersMenu fp(copy);
						fp.show();
						snap("menu_11_levelup_powers.bmp", false);
						fp.hide();
					}
					{
						WorkbenchMenu wb(*_module, _console);
						wb.show();
						snap("menu_12_workbench.bmp", false);
						wb.hide();
					}
				}
				_module->leave();
				_module->clear();
			}
			EventMan.requestQuit();
			_module.reset();
			return;
		}

		// 1. Main menu
		if (!starMapOnly) {
			MainMenu menu(*_gameVersion, *_module, _console);
			menu.show();
			snap("01_mainmenu.bmp", false);
			menu.hide();
		}

		// 2. Endar Spire opening cutscene & gameplay
		_module->loadTexturePack();
		std::unique_ptr<CharacterGenerationInfo> pcInfo(CharacterGenerationInfo::createRandomMaleSoldier());
		_module->usePC(*pcInfo);
		_module->load(starMapOnly ? "tat_m17aa" : "end_m01aa");
		if (_module->isLoaded()) {
			_module->enter();
			if (!starMapOnly) {
				pumpFrames(40, true);
				// Advance into Trask's opening dialogue (after the initial black fade)
				for (int step = 0; step < 3 && _module->isInConversation(); ++step) {
					Events::Event keyEv;
					keyEv.type = Events::kEventKeyDown;
					keyEv.key.keysym.sym = SDLK_1;
					keyEv.key.keysym.scancode = SDL_SCANCODE_1;
					keyEv.key.keysym.mod = KMOD_NONE;
					_module->addEvent(keyEv);
					pumpFrames(15, true);
				}
				snap("02_endar_spire_opening.bmp", true);

				// Finish Trask's opening dialog to reach live 3rd-person gameplay
				for (int step = 0; step < 35 && _module->isInConversation(); ++step) {
					Events::Event keyEv;
					keyEv.type = Events::kEventKeyDown;
					keyEv.key.keysym.sym = SDLK_1;
					keyEv.key.keysym.scancode = SDL_SCANCODE_1;
					keyEv.key.keysym.mod = KMOD_NONE;
					_module->addEvent(keyEv);
					pumpFrames(10, true);
				}
				pumpFrames(20, true);
				snap("03_endar_spire_gameplay.bmp", true);

				// 3. In-game Inventory, Equipment & Map screens (with starter gear)
				if (KotORBase::Creature *pc = _module->getPC()) {
					pc->getInventory().addItem("g_w_vbrdblswd01", 1);
					pc->getInventory().addItem("g_i_medeqpmnt01", 3);
					pc->getInventory().addItem("g_w_fraggren01", 2);
					pc->getInventory().addItem("g_a_clothes01", 1);
					pc->getInventory().setGold(250);
					pc->equipItem("g_a_clothes01", KotORBase::kInventorySlotBody);
					pc->equipItem("g_w_vbrdblswd01", KotORBase::kInventorySlotRightWeapon);
				}
				{
					Menu menu(*_module, _console);
					menu.show();
					menu.showMenu("BTN_INV");
					snap("04_endar_spire_inventory.bmp", false);
					menu.showMenu("BTN_EQU");
					snap("05_endar_spire_equipment.bmp", false);
					menu.showMenu("BTN_MAP");
					snap("06_endar_spire_map.bmp", false);
					menu.hide();
				}

				// 4. Taris modules: Hideout (advance Carth intro), Upper City, Lower City, Undercity
				_module->load("tar_m02af");
				pumpFrames(45, true);
				for (int step = 0; step < 5 && _module->isInConversation(); ++step) {
					Events::Event keyEv;
					keyEv.type = Events::kEventKeyDown;
					keyEv.key.keysym.sym = SDLK_1;
					keyEv.key.keysym.scancode = SDL_SCANCODE_1;
					keyEv.key.keysym.mod = KMOD_NONE;
					_module->addEvent(keyEv);
					pumpFrames(12, true);
				}
				snap("07_taris_hideout.bmp", true);
			}

			const struct { const char *mod; const char *file; bool starMap; } kCampaignShots[] = {
				{ "tar_m02ab", "08_taris_upper_city.bmp",   false },
				{ "tar_m03aa", "09_taris_lower_city.bmp",   false },
				{ "tar_m04aa", "10_taris_undercity.bmp",    false },
				{ "tar_m08aa", "11_taris_daviks_estate.bmp",false },
				{ "ebo_m12aa", "12_ebon_hawk.bmp",          false },
				{ "danm13",    "13_dantooine_enclave.bmp",  false },
				{ "danm14aa",  "14_dantooine_courtyard.bmp",false },
				{ "danm15",    "15_dantooine_ruins.bmp",    false },
				{ "tat_m17aa", "16_tatooine_anchorhead.bmp",true  },
				{ "kas_m22aa", "17_kashyyyk_czerka.bmp",    true  },
				{ "manm26aa",  "18_manaan_ahto.bmp",        true  },
				{ "korr_m33aa","19_korriban_dreshdae.bmp",  true  },
				{ "lev_m40aa", "20_leviathan.bmp",          true  },
				{ "unk_m41aa", "21_unknown_world.bmp",      true  },
				{ "sta_m45aa", "22_star_forge.bmp",         true  }
			};
			for (const auto &shot : kCampaignShots) {
				if (starMapOnly && !shot.starMap)
					continue;
				if (!(starMapOnly && std::string(shot.mod) == "tat_m17aa"))
					_module->load(shot.mod);
				pumpFrames(55, true);
				snap(shot.file, true);
				if (std::string(shot.mod) == "ebo_m12aa") {
					_module->setPlanetAvailable(3, true);
					_module->setPlanetSelectable(3, true);
					_module->setPlanetAvailable(4, true);
					_module->setPlanetSelectable(4, true);
					_module->setPlanetAvailable(5, true);
					_module->setPlanetSelectable(5, true);
					_module->setPlanetAvailable(6, true);
					_module->setPlanetSelectable(6, true);
					_module->setPlanetAvailable(7, true);
					_module->setPlanetSelectable(7, true);
					_module->setSelectedPlanet(3);
					GalaxyMapMenu gmap(*_module, _console);
					gmap.show();
					snap("12b_ebon_hawk_galaxymap.bmp", false);
					gmap.hide();
				}
			}

			_module->leave();
			_module->clear();
		}

		EventMan.requestQuit();
		_module.reset();
		return;
	}

	while (!EventMan.quitRequested()) {
		mainMenu();
		runModule();
	}

	_module.reset();
}

void Game::loadGame(const Common::UString &slot) {
	try {
		std::unique_ptr<SavedGame> save = std::make_unique<SavedGame>(slot, true);
		_module->loadSavedGame(save.get());
	} catch (Common::Exception &e) {
		warning("Failed to load saved game \"%s\": %s", slot.c_str(), e.what());
	}
}

void Game::runModule() {
	if (EventMan.quitRequested() || !_module->isLoaded()) {
		_module->clear();
		return;
	}

	_module->enter();
	EventMan.enableKeyRepeat(true);

	while (!EventMan.quitRequested() && _module->isRunning()) {
		Events::Event event;
		while (EventMan.pollEvent(event))
			_module->addEvent(event);

		_module->processEventQueue();
		EventMan.delay(10);
	}

	// Credits started just before the game ended (EndGame) still roll.
	_module->processCreditSequence();

	EventMan.enableKeyRepeat(false);
	_module->leave();

	_module->clear();
}

void Game::mainMenu() {
	EventMan.flushEvents();

	MainMenu menu(*_gameVersion, *_module, _console);

	_console->disableCommand("loadmodule", "not available in the main menu");
	_console->disableCommand("exitmodule", "not available in the main menu");

	menu.show();
	int ret = menu.run();
	if (ret == 2)
		GfxMan.unlockFrame();
	menu.hide();

	_console->enableCommand("loadmodule");
	_console->enableCommand("exitmodule");
}

const Common::UString &Game::getDefaultMenuMusic() const {
	static Common::UString music("mus_theme_cult");
	return music;
}

void Game::collectModules() {
	_modules.clear();

	Common::UString moduleDir = ConfigMan.getString("KOTOR_moduleDir");
	if (moduleDir.empty())
		return;

	Common::FileList mods;
	mods.addDirectory(moduleDir);

	for (Common::FileList::const_iterator m = mods.begin(); m != mods.end(); ++m) {
		Common::UString file = m->toLower();
		if (!file.endsWith("_s.rim"))
			continue;

		file = Common::FilePath::getStem(file);
		file.truncate(file.size() - Common::UString("_s").size());

		_modules.push_back(file);
	}

	std::sort(_modules.begin(), _modules.end(), Common::UString::iless());
}

bool Game::hasModule(const Common::UString &module) const {
	auto found = std::find_if(_modules.begin(), _modules.end(), [&](const Common::UString &x) {
		return x.equalsIgnoreCase(module);
	});

	return found != _modules.end();
}

void Game::showLevelUpGUI(KotORBase::Creature *target) {
	KotORBase::Creature *creature = target ? target : static_cast<Module *>(_module.get())->getPC();
	if (!creature)
		return;

	Module *mod = static_cast<Module *>(_module.get());
	const bool forced = mod && mod->consumeForceNextLevelUp();
	if (!forced && !KotORBase::canLevelUp(*creature)) {
		status("ShowLevelUpGUI: insufficient XP (%d / %d required)",
		       creature->getCurrentXP(), KotORBase::levelUpThreshold(creature->getHitDice()));
		return;
	}

	if (ConfigMan.getBool("autolevelup")) {
		KotORBase::autoLevelUp(*creature);
		return;
	}

	LevelUpGUI gui(*_module, *creature, _console);
	gui.show();
	gui.run();
	gui.hide();
}

void Game::openStoreGUI(const Common::UString &tag) {
	KotORBase::Area *area = _module->getCurrentArea();
	if (!area) {
		warning("Game::openStoreGUI(%s): Current area is null", tag.c_str());
		return;
	}

	KotORBase::Object *obj = area->getObjectByTag(tag);
	KotORBase::Store *store = KotORBase::ObjectContainer::toStore(obj);

	if (!store) {
		warning("Game::openStoreGUI(%s): Store not found", tag.c_str());
		return;
	}

	StoreGUI gui(*_module, *store, _console);
	gui.show();
	gui.run();
	gui.hide();
}

} // End of namespace KotOR

} // End of namespace Engines
