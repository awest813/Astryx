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

#ifndef ENGINES_KOTORBASE_SAVEDGAME_H
#define ENGINES_KOTORBASE_SAVEDGAME_H

#include <memory>
#include "src/common/ustring.h"

#include "src/aurora/erffile.h"
#include "src/aurora/gff3file.h"

#include <map>
#include <vector>

#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/partystate.h"
#include "src/engines/kotorbase/pazaakcollection.h"

namespace Engines {

namespace KotORBase {

class Module;
class CharacterGenerationInfo;

class SavedGame {
public:
	/** Load saved game from a specified directory.
	 *
	 * @param loadSav if true load all saved state, otherwise load menu info only
	 */
	SavedGame(const Common::UString &dir, bool loadSav);
	virtual ~SavedGame();

	const Common::UString &getName() const;
	const Common::UString &getAreaName() const;
	const Common::UString &getModuleName() const;
	uint32_t getTimePlayed() const;
	/** Get the PC's saved position. Returns false if the save has none. */
	bool getPCPosition(float &x, float &y, float &z) const;

	bool isPCLoaded() const;

	virtual CharacterGenerationInfo *createCharGenInfo() = 0;

	/** Restore globals, journal, and area object state into a module before load(). */
	void applyPersistedState(Module &module) const;

protected:
	Common::UString _name;
	Common::UString _areaName;
	Common::UString _moduleName;
	uint32_t _timePlayed;
	uint8_t _pcGender;
	float _pcPosition[3];
	bool _pcLoaded;
	uint32_t _partyGold { 0 };
	bool _hasPartyGold { false };
	CreatureInfo _savedPCInfo;
	bool _hasSavedPCInfo { false };
	std::map<int, Common::UString> _savedAvailableNPCs;
	std::vector<SavedPartyMemberState> _savedPartyMembers;
	int _savedPartyLeaderIndex { 0 };
	bool _hasSavedPartyState { false };
	std::map<int, CreatureInfo> _savedNPCStates;
	PazaakCollection _pazaakCollection; ///< A new game's cards if the save has none.

	/** The PC's character-creation identity, if the save has it. */
	bool _hasPCIdentity { false };
	Common::UString _pcName;
	int _pcClass { 0 };
	int _pcSkin { 0 };
	int _pcFace { 0 };

	std::unique_ptr<Aurora::GFF3File> _globals;
	std::unique_ptr<Aurora::GFF3File> _areaState;
	std::unique_ptr<Aurora::GFF3File> _repute;

private:
	void load(const Common::UString &dir, bool loadSav);

	void fillFromNFO(const Aurora::GFF3File &gff);
	void fillFromSAV(const Aurora::ERFFile &erf, const Common::UString &moduleName);
	void fillFromModuleSAV(const Aurora::ERFFile &erf);
	void fillFromModuleIFO(const Aurora::GFF3File &gff);
};

} // End of namespace KotORBase

} // End of namespace Engines

#endif // ENGINES_KOTORBASE_SAVEDGAME_H
