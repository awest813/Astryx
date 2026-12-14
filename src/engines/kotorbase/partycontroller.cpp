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
 *  Handles the party management in KotOR games.
 */

#include <algorithm>

#include "src/common/error.h"

#include "src/engines/kotorbase/partycontroller.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/area.h"

namespace Engines {

namespace KotORBase {

PartyController::PartyController(Module *module) :
		_module(module) {
}

size_t PartyController::getPartyMemberCount() const {
	return _party.size();
}

Creature *PartyController::getPartyLeader() const {
	return _party.empty() ? nullptr : _party[0].second;
}

const std::pair<int, Creature *> &PartyController::getPartyMemberByIndex(int index) const {
	if (index < 0 || index >= static_cast<int>(_party.size()))
		throw Common::Exception("PartyController::getPartyMember(): Invalid index \"%d\"", index);

	return _party[index];
}

std::vector<int> PartyController::getPartyMembers() const {
	std::vector<int> partyMembers;
	// ⚡ Bolt: Pre-allocate memory to avoid vector reallocations during push_back
	partyMembers.reserve(_party.size());
	// ⚡ Bolt: Use const auto & to prevent unnecessary copies of std::pair<int, Creature *>
	for (const auto &partyMember : _party) {
		partyMembers.push_back(partyMember.first);
	}
	return partyMembers;
}

bool PartyController::isObjectPartyMember(Creature *object) const {
	// ⚡ Bolt: Use const auto & to prevent unnecessary copies of std::pair<int, Creature *>
	for (const auto &partyMember : _party) {
		if (partyMember.second == object)
			return true;
	}
	return false;
}

void PartyController::clearCurrentParty() {
	_party.clear();
}

void PartyController::addPartyMember(int npc, Creature *creature) {
	if (!creature || isObjectPartyMember(creature))
		return;

	if (!_party.empty()) {
		Creature *partyLeader = getPartyLeader();
		if (partyLeader) {
			float x, y, z;
			partyLeader->getPosition(x, y, z);
			creature->setPosition(x, y, z);
		}
	}

	_party.push_back(std::make_pair(npc, creature));

	if (npc != -1) {
		// Scripts often add a creature that is already in the area
		// (AddPartyMember(NPC_X, GetObjectByTag(...))). Adding it twice would
		// give it two owners and delete it twice.
		Area *area = _module ? _module->getCurrentArea() : nullptr;
		if (area) {
			const std::vector<Creature *> &creatures = area->getCreatures();
			if (std::find(creatures.begin(), creatures.end(), creature) == creatures.end())
				area->addCreature(creature);

			// A recruited GIT creature now lives in the party; the area must
			// not bring its GIT instance back on the next visit.
			area->releaseFromPersistence(*creature);
		}
		creature->show();
	}
}

bool PartyController::removePartyMember(Creature *creature) {
	auto it = std::find_if(_party.begin(), _party.end(),
	                       [creature](const std::pair<int, Creature *> &member) {
		return member.second == creature;
	});
	if (!creature || (it == _party.end()))
		return false;

	const bool wasLeader = (it == _party.begin());
	_party.erase(it);

	// Only the controlled character can't be clicked on.
	creature->setUsable(true);
	if (wasLeader && !_party.empty() && _party[0].second) {
		_party[0].second->setUsable(false);
		_party[0].second->clearActions();
	}

	return true;
}

void PartyController::setPartyLeader(int npc) {
	int index = -1;

	int partySize = static_cast<int>(_party.size());
	for (int i = 1; i < partySize; ++i) {
		if (_party[i].first == npc) {
			index = i;
			break;
		}
	}

	if (index == -1)
		return;

	setPartyLeaderByIndex(index);
}

void PartyController::setPartyLeaderByIndex(int index) {
	if (index <= 0 || index >= static_cast<int>(_party.size()))
		return;

	Creature *targetCreature = _party[index].second;
	if (!targetCreature || targetCreature->isDead())
		return;

	std::pair<int, Creature *> prevLeader = _party[0];
	for (int i = 0; i < index; ++i) {
		leftShiftPartyMembers();
	}
	std::pair<int, Creature *> nextLeader = _party[0];

	if (prevLeader.second) {
		prevLeader.second->setUsable(true);
		prevLeader.second->playDefaultAnimation();
	}

	if (nextLeader.second) {
		nextLeader.second->setUsable(false);
		nextLeader.second->clearActions();
		nextLeader.second->playRandomSoundSetBark(kSoundSetSelect1, 3);
	}

	if (_module)
		_module->notifyPartyLeaderChanged();
}

const Common::UString &PartyController::getAvailableNPCTemplate(int npc) const {
	auto it = _availableParty.find(npc);
	if (it == _availableParty.end())
		throw Common::Exception("PartyController::getAvailableNPCTemplate: Invalid NPC");

	return it->second;
}

bool PartyController::isAvailableCreature(int npc) const {
	return _availableParty.find(npc) != _availableParty.end();
}

void PartyController::clearAvailableParty() {
	_availableParty.clear();
}

void PartyController::addAvailableNPCByTemplate(int npc, const Common::UString &templ) {
	auto i = _availableParty.find(npc);
	if (i != _availableParty.end())
		_availableParty.erase(i);

	_availableParty.insert(std::make_pair(npc, templ));
}

void PartyController::removeAvailableNPC(int npc) {
	_availableParty.erase(npc);
}

const std::map<int, Common::UString> &PartyController::getAvailableNPCs() const {
	return _availableParty;
}

bool PartyController::handleEvent(const Events::Event &e) {
	switch (e.type) {
		case Events::kEventKeyDown:
		case Events::kEventKeyUp:
			if (e.key.keysym.sym == Events::kKeyTab) {
				if (_module && _module->getGlobalNumber("__player_restrict_mode") != 0)
					return true;
				if (_party.size() > 1 && (e.type == Events::kEventKeyUp)) {
					for (size_t i = 1; i < _party.size(); ++i) {
						if (_party[i].second && !_party[i].second->isDead()) {
							setPartyLeaderByIndex(static_cast<int>(i));
							break;
						}
					}
				}

				return true;
			}
			return false;

		default:
			return false;
	}
}

void PartyController::leftShiftPartyMembers() {
	std::pair<int, Creature *> prevLeader = _party[0];
	size_t partySize = _party.size();
	for (int i = 0; i < static_cast<int>(partySize - 1); ++i) {
		_party[i] = _party[i + 1];
	}
	_party[partySize - 1] = prevLeader;
}

} // End of namespace KotORBase

} // End of namespace Engines
