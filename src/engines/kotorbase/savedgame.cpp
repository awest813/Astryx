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
 *  Creation and loading of saved games for KotOR games.
 */

#include "src/common/error.h"
#include <memory>
#include "src/common/filepath.h"
#include "src/common/readfile.h"

#include "src/engines/kotorbase/savedgame.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/reputation.h"
#include "src/engines/kotorbase/gui/chargeninfo.h"

namespace Engines {

namespace KotORBase {

SavedGame::SavedGame(const Common::UString &dir, bool loadSav) :
		_timePlayed(0),
		_pcGender(kGenderMale),
		_pcLoaded(false) {

	load(dir, loadSav);
}

SavedGame::~SavedGame() {
}

void SavedGame::load(const Common::UString &dir, bool loadSav) {
	Common::UString nfoPath(Common::FilePath::normalize(dir + "/savenfo.res"));
	Common::ReadFile *nfoFile = new Common::ReadFile(nfoPath);
	Aurora::GFF3File nfoGff(nfoFile);

	fillFromNFO(nfoGff);

	if (loadSav) {
		Common::UString savPath(Common::FilePath::normalize(dir + "/SAVEGAME.sav"));
		Common::ReadFile *savFile = new Common::ReadFile(savPath);
		Aurora::ERFFile savErf(savFile);
		fillFromSAV(savErf, _moduleName);
	}
}

void SavedGame::fillFromNFO(const Aurora::GFF3File &gff) {
	const Aurora::GFF3Struct &root = gff.getTopLevel();
	_name = root.getString("SAVEGAMENAME");
	_areaName = root.getString("AREANAME");
	_moduleName = root.getString("LASTMODULE");
	_timePlayed = root.getUint("TIMEPLAYED");
}

void SavedGame::fillFromSAV(const Aurora::ERFFile &erf, const Common::UString &moduleName) {
	int moduleSavIndex = -1;

	const Aurora::Archive::ResourceList &resources = erf.getResources();
	for (Aurora::Archive::ResourceList::const_iterator it = resources.begin();
			it != resources.end(); ++it) {
		const Aurora::Archive::Resource &res = *it;

		if (res.name.equalsIgnoreCase("GLOBALVARS") && res.type == Aurora::kFileTypeRES) {
			_globals = std::make_unique<Aurora::GFF3File>(erf.getResource(res.index));
			continue;
		}

		if (res.name.equalsIgnoreCase("repute") && res.type == Aurora::kFileTypeFAC) {
			try {
				_repute = std::make_unique<Aurora::GFF3File>(erf.getResource(res.index));
			} catch (Common::Exception &e) {
				e.add("Failed to read the saved faction reputations");
				printException(e, "WARNING: ");
			}
			continue;
		}

		if (res.name.equalsIgnoreCase("partytable") && res.type == Aurora::kFileTypeRES) {
			Aurora::GFF3File partyGff(erf.getResource(res.index));
			const Aurora::GFF3Struct &partyRoot = partyGff.getTopLevel();
			_partyGold = partyRoot.getUint("PT_GOLD", 0);
			_pazaakCollection.load(partyRoot);
			_hasPartyGold = true;
			if (partyRoot.hasField("PT_PC_STATE")) {
				_savedPCInfo.read(partyRoot.getStruct("PT_PC_STATE"));
				_hasSavedPCInfo = true;
			}

			if (partyRoot.hasField("PT_PC_IDENTITY")) {
				const Aurora::GFF3Struct &identity = partyRoot.getStruct("PT_PC_IDENTITY");
				_pcName   = identity.getString("Name");
				_pcGender = identity.getUint("Gender", _pcGender);
				_pcClass  = identity.getSint("Class", 0);
				_pcSkin   = identity.getSint("Skin", 0);
				_pcFace   = identity.getSint("Face", 0);
				_hasPCIdentity = true;
			}

			if (partyRoot.hasField("PT_AVAIL_NPCS")) {
				const Aurora::GFF3List &availList = partyRoot.getList("PT_AVAIL_NPCS");
				for (Aurora::GFF3List::const_iterator npc = availList.begin(); npc != availList.end(); ++npc) {
					if (!*npc)
						continue;
					const int index = (*npc)->getSint("Index");
					const Common::UString resRef = (*npc)->getString("NPCResRef");
					if (!resRef.empty())
						_savedAvailableNPCs[index] = resRef;
				}
			}

			if (partyRoot.hasField("PT_NPC_STATES")) {
				for (const Aurora::GFF3Struct *npc : partyRoot.getList("PT_NPC_STATES")) {
					if (!npc || !npc->hasField("CreatureState"))
						continue;

					CreatureInfo info;
					info.read(npc->getStruct("CreatureState"));
					_savedNPCStates[npc->getSint("Index", -1)] = info;
				}
			}

			if (partyRoot.hasField("PT_MEMBERS")) {
				const Aurora::GFF3List &membersList = partyRoot.getList("PT_MEMBERS");
				for (Aurora::GFF3List::const_iterator npc = membersList.begin(); npc != membersList.end(); ++npc) {
					if (!*npc)
						continue;

					SavedPartyMemberState member;
					member.npcSlot = (*npc)->getSint("NPCSlot", -1);
					member.templateResRef = (*npc)->getString("TemplateResRef");
					if ((*npc)->hasField("CreatureState"))
						member.info.read((*npc)->getStruct("CreatureState"));
					_savedPartyMembers.push_back(member);
				}
				_savedPartyLeaderIndex = partyRoot.getUint("PT_LEADER_INDEX", 0);
				_hasSavedPartyState = !_savedPartyMembers.empty();
			}
			continue;
		}

		if (res.type == Aurora::kFileTypeSAV && res.name.equalsIgnoreCase(moduleName)) {
			moduleSavIndex = res.index;
		}
	}

	if (moduleSavIndex >= 0) {
		Aurora::ERFFile moduleSav(erf.getResource(moduleSavIndex));
		fillFromModuleSAV(moduleSav);
	} else {
		warning("SAV file not found: %s", moduleName.c_str());
	}
}

void SavedGame::fillFromModuleSAV(const Aurora::ERFFile &erf) {
	int ifoIndex = -1;

	const Aurora::Archive::ResourceList &resources = erf.getResources();
	for (Aurora::Archive::ResourceList::const_iterator it = resources.begin();
			it != resources.end(); ++it) {
		const Aurora::Archive::Resource &res = *it;
		if ((res.name == "Module") && (res.type == Aurora::kFileTypeIFO)) {
			ifoIndex = res.index;
			continue;
		}

		if (res.name.equalsIgnoreCase("areastate") && res.type == Aurora::kFileTypeRES) {
			_areaState = std::make_unique<Aurora::GFF3File>(erf.getResource(res.index));
		}
	}

	if (ifoIndex >= 0) {
		Aurora::GFF3File moduleIfo(erf.getResource(ifoIndex));
		fillFromModuleIFO(moduleIfo);
	} else {
		warning("Module IFO file not found");
	}
}

void SavedGame::fillFromModuleIFO(const Aurora::GFF3File &gff) {
	if (!gff.getTopLevel().hasField("Mod_PlayerList")) {
		warning("Player list not found in module IFO");
		return;
	}

	const Aurora::GFF3List &playerList = gff.getTopLevel().getList("Mod_PlayerList");
	if (!playerList.empty() && playerList[0]) {
		const Aurora::GFF3Struct *playerGff = playerList[0];
		_pcGender = playerGff->getUint("Gender");
		_pcPosition[0] = playerGff->getDouble("XPosition");
		_pcPosition[1] = playerGff->getDouble("YPosition");
		_pcPosition[2] = playerGff->getDouble("ZPosition");
		_pcLoaded = true;
	} else {
		warning("Player list not found in module IFO");
	}
}

bool SavedGame::getPCPosition(float &x, float &y, float &z) const {
	if (!_pcLoaded)
		return false;

	x = _pcPosition[0];
	y = _pcPosition[1];
	z = _pcPosition[2];
	return true;
}

const Common::UString &SavedGame::getName() const {
	return _name;
}

const Common::UString &SavedGame::getAreaName() const {
	return _areaName;
}

const Common::UString &SavedGame::getModuleName() const {
	return _moduleName;
}

uint32_t SavedGame::getTimePlayed() const {
	return _timePlayed;
}

bool SavedGame::isPCLoaded() const {
	return _pcLoaded;
}

void SavedGame::applyPersistedState(Module &module) const {
	if (_globals)
		module.loadState(_globals->getTopLevel());

	if (_areaState)
		module.loadAreaObjectSaves(_areaState->getTopLevel());

	if (_repute)
		ReputationMan.load(_repute->getTopLevel());

	if (_hasSavedPCInfo)
		module.setSavedPCInfo(_savedPCInfo);
	else if (_hasPartyGold) {
		if (Creature *pc = module.getPC())
			pc->getInventory().setGold(_partyGold);
	}

	if (!_savedNPCStates.empty())
		module.setSavedNPCStates(_savedNPCStates);

	module.getPazaakCollection() = _pazaakCollection;

	if (_hasSavedPartyState)
		module.setSavedPartyState(_savedAvailableNPCs, _savedPartyMembers, _savedPartyLeaderIndex);
}

} // End of namespace KotORBase

} // End of namespace Engines
