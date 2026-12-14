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
 *  The ingame map menu.
 */

#include "external/glm/gtc/matrix_transform.hpp"

#include "src/aurora/resman.h"
#include "src/aurora/talkman.h"

#include "src/events/events.h"

#include "src/graphics/graphics.h"

#include "src/engines/aurora/widget.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/label.h"

#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/script/container.h"

#include "src/engines/kotor/gui/ingame/menu_map.h"
#include "src/engines/kotor/gui/ingame/minimap.h"

#include "src/engines/kotor/gui/dialogs/confirm.h"

namespace Engines {

namespace KotOR {

MenuMap::MenuMap(::Engines::Console *console) : KotORBase::GUI(console) {
	load("map");
}

MenuMap::~MenuMap() {
	GfxMan.lockFrame();
	Odyssey::WidgetLabel *mapView = getLabel("LBL_Map");
	if (!mapView)
		mapView = getLabel("LBL_MAPVIEW");
	if (!mapView)
		mapView = getLabel("LBL_MAPAREA");
	if (mapView)
		mapView->setSubScene(nullptr);
	_areaMap.reset();
	GfxMan.unlockFrame();
}

void MenuMap::setModule(KotORBase::Module *module) {
	_module = module;
}

void MenuMap::setReturnStrref(uint32_t id) {
	Odyssey::WidgetButton *btnReturn = getButton("BTN_RETURN");
	if (btnReturn)
		btnReturn->setText(TalkMan.getString(id));
}

void MenuMap::setReturnQueryStrref(uint32_t id) {
	_returnQueryMessage = TalkMan.getString(id);
}

void MenuMap::setReturnEnabled(bool enabled) {
	_scriptReturnEnabled = enabled;
	updateLeaveState();
}

void MenuMap::updateLeaveState() {
	bool inCombat = false;
	bool partyApart = false;
	bool unescapable = false;
	bool onHawk = false;

	if (_module) {
		unescapable = _module->getAreaUnescapable();
		if (KotORBase::Area *area = _module->getCurrentArea()) {
			const Common::UString areaTag = area->getResRef().toLower();
			onHawk = areaTag.beginsWith("m12") || areaTag.beginsWith("ebo_");
			for (KotORBase::Creature *c : area->getCreatures()) {
				if (c && !c->isDead() && c->isInCombat()) {
					inCombat = true;
					break;
				}
			}
		}

		KotORBase::Creature *leader = _module->getPartyLeader();
		if (leader) {
			static const float kPartyTogetherRange = 30.0f;
			const int partyCount = _module->getPartyMemberCount();
			for (int i = 0; i < partyCount; ++i) {
				KotORBase::Creature *member = _module->getPartyMemberByIndex(i);
				if (member && member != leader && !member->isDead() &&
				    leader->getDistanceTo(member) > kPartyTogetherRange) {
					partyApart = true;
					break;
				}
			}
		}
	}

	_canLeave = !unescapable && !inCombat && !partyApart;
	// On the Ebon Hawk (m12aa), AreaUnescapable is true (no mid-ship party swapping),
	// but k_sup_guiopen can still enable BTN_RETURN for "Transit Back".
	_canReturn = _scriptReturnEnabled && !inCombat && !partyApart && (!unescapable || onHawk);

	if (Odyssey::WidgetButton *btnParty = getButton("BTN_PRTYSLCT"))
		btnParty->setDisabled(!_canLeave);
	if (Odyssey::WidgetButton *btnReturn = getButton("BTN_RETURN"))
		btnReturn->setDisabled(!_canReturn);
}

void MenuMap::show() {
	KotORBase::GUI::show();

	// As KotOR.js MenuMap: run k_sup_guiopen so retail scripts update the
	// Return to Hideout / Return to Ebon Hawk button text and enabled state.
	if (_module && ResMan.hasResource("k_sup_guiopen", Aurora::kFileTypeNCS))
		KotORBase::ScriptContainer::runScript("k_sup_guiopen", _module->getCurrentArea(), _module->getPC());

	updateLeaveState();
	refreshAreaMap();
	updateMapNoteLabel();
}

void MenuMap::refreshAreaMap() {
	if (!_module)
		return;

	KotORBase::Area *area = _module->getCurrentArea();
	if (!area)
		return;

	if (Odyssey::WidgetLabel *lblArea = getLabel("LBL_Area"))
		lblArea->setText(area->getName());

	// Retail map.gui names the map view control "LBL_Map".
	Odyssey::WidgetLabel *mapView = getLabel("LBL_Map");
	if (!mapView)
		mapView = getLabel("LBL_MAPVIEW");
	if (!mapView)
		mapView = getLabel("LBL_MAPAREA");
	if (!mapView)
		return;

	float mapPt1X, mapPt1Y, mapPt2X, mapPt2Y;
	area->getMapPoint1(mapPt1X, mapPt1Y);
	area->getMapPoint2(mapPt2X, mapPt2Y);

	float worldPt1X, worldPt1Y, worldPt2X, worldPt2Y;
	area->getWorldPoint1(worldPt1X, worldPt1Y);
	area->getWorldPoint2(worldPt2X, worldPt2Y);

	GfxMan.lockFrame();

	mapView->setSubScene(nullptr);
	_areaMap = std::make_unique<Minimap>(_module->getMinimapMapId(), area->getNorthAxis(),
	                                     mapPt1X, mapPt1Y, mapPt2X, mapPt2Y,
	                                     worldPt1X, worldPt1Y, worldPt2X, worldPt2Y);
	_areaMap->setProjectionMatrix(glm::ortho(0.0f, 435.0f, 0.0f, 256.0f, -1.0f, 1.0f));
	_areaMap->setMapExplored(area->getMapExplored());

	std::vector<MinimapMapPin> pins;
	for (const auto &pin : _module->getMapPins())
		pins.push_back({ pin.worldX, pin.worldY });
	_areaMap->setMapPins(pins);

	mapView->setSubScene(_areaMap.get());

	GfxMan.unlockFrame();
}

void MenuMap::updateMapNoteLabel() {
	Odyssey::WidgetLabel *lblNote = getLabel("LBL_MapNote");
	if (!lblNote || !_module)
		return;

	const auto &pins = _module->getMapPins();
	if (pins.empty()) {
		lblNote->setText("");
		return;
	}

	if (_selectedMapNote < 0)
		_selectedMapNote = static_cast<int>(pins.size()) - 1;
	else if (_selectedMapNote >= static_cast<int>(pins.size()))
		_selectedMapNote = 0;

	const Common::UString &note = pins[_selectedMapNote].note;
	if (note.empty()) {
		lblNote->setText("");
		return;
	}

	const Common::UString prefix = TalkMan.getString(349);
	lblNote->setText(prefix.empty() ? note : (prefix + ": " + note));
}

void MenuMap::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_UP") {
		--_selectedMapNote;
		updateMapNoteLabel();
		return;
	}

	if (tag == "BTN_DOWN") {
		++_selectedMapNote;
		updateMapNoteLabel();
		return;
	}

	if (tag == "BTN_PRTYSLCT") {
		if (!_canLeave) {
			if (_module)
				_module->playSound("gui_actusebad");
			return;
		}
		if (_module) {
			hide();
			_returnCode = 2;
			_module->showPartySelectionGUI(-1, -1);
		}
		return;
	}

	if (tag == "BTN_RETURN") {
		if (!_canReturn) {
			if (_module)
				_module->playSound("gui_actusebad");
			return;
		}
		ConfirmDialog dialog(_console);
		Common::UString query = _returnQueryMessage;
		if (query.empty()) {
			const Common::UString areaTag = (_module && _module->getCurrentArea())
				? _module->getCurrentArea()->getResRef().toLower() : Common::UString();
			const bool onHawk = areaTag.beginsWith("m12") || areaTag.beginsWith("ebo_");
			query = onHawk ? "Transit back to your previous location?"
			               : "Return to the Ebon Hawk?";
		}
		dialog.setText(query);

		sub(dialog, kStartCodeNone, true, false);

		if (dialog.getAccepted() && _module) {
			_returnCode = 2;
			// As KotOR.js MenuMap: run k_sup_gohawk so Taris Hideout transit and
			// Ebon Hawk return execute the original game's logic.
			if (ResMan.hasResource("k_sup_gohawk", Aurora::kFileTypeNCS)) {
				KotORBase::ScriptContainer::runScript("k_sup_gohawk", _module->getCurrentArea(), _module->getPC());
			} else {
				const Common::UString dest = _module->getReturnDestinationModule();
				if (!dest.empty())
					_module->load(dest);
			}
		}
		return;
	}

	if (tag == "BTN_EXIT") {
		_returnCode = 1;
		return;
	}
}

void MenuMap::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	switch (key) {
	case Events::kKeyEscape:
		_returnCode = 1;
		break;
	case Events::kKeyUp:
		--_selectedMapNote;
		updateMapNoteLabel();
		break;
	case Events::kKeyDown:
		++_selectedMapNote;
		updateMapNoteLabel();
		break;
	default:
		break;
	}
}

} // End of namespace KotOR

} // End of namespace Engines
