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
 *  The character level-up GUI.
 */

#include "src/common/string.h"
#include "src/common/strutil.h"

#include "src/events/events.h"

#include "src/engines/aurora/widget.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/label.h"

#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/levelup.h"

#include "src/engines/kotor/gui/ingame/levelup.h"
#include "src/engines/kotor/gui/ingame/levelup_abilities.h"
#include "src/engines/kotor/gui/ingame/levelup_skills.h"
#include "src/engines/kotor/gui/ingame/levelup_feats.h"
#include "src/engines/kotor/gui/ingame/levelup_forcepowers.h"

namespace Engines {

namespace KotOR {

LevelUpGUI::LevelUpGUI(KotORBase::Module &module, KotORBase::Creature &pc,
                       ::Engines::Console *console, bool forced) :
		KotORBase::GUI(console),
		_module(module),
		_pc(pc),
		_currentStep(-1),
		_firstStep(-1),
		_forced(forced),
		_initialInfo(pc.getCreatureInfo()),
		_stepSnapshots(kStepCount, pc.getCreatureInfo()) {

	try {
		load("leveluppnl");
	} catch (...) {
		load("levelpnl");
	}

	addBackground(KotORBase::kBackgroundTypeMenu);

	advanceStep();
	_firstStep = _currentStep;
	updateSummaryLabels();
	updateStepButtons();
}

LevelUpGUI::~LevelUpGUI() {
}

bool LevelUpGUI::hasStep(int step) const {
	switch (step) {
	case kStepAbilities:
		return KotORBase::grantsAbilityIncrease(_pc.getHitDice());
	case kStepSkills:
		return true;
	case kStepFeats:
		return KotORBase::featsForNextLevel(_pc.getCreatureInfo()) > 0 &&
		       !KotORBase::getSelectableFeats(_pc.getCreatureInfo()).empty();
	case kStepForcePowers:
		return KotORBase::forcePowersForNextLevel(_pc.getCreatureInfo()) > 0 &&
		       !KotORBase::getSelectableForcePowers(_pc.getCreatureInfo()).empty();
	case kStepAccept:
		return true;
	default:
		return false;
	}
}

void LevelUpGUI::advanceStep() {
	int next = _currentStep + 1;
	while (next < kStepCount && !hasStep(next))
		++next;

	if (next < kStepCount) {
		_currentStep = next;
		_stepSnapshots[_currentStep] = _pc.getCreatureInfo();
	}
}

void LevelUpGUI::retreatStep() {
	if (_currentStep <= _firstStep) {
		_pc.getCreatureInfo() = _initialInfo;
		_returnCode = 1;
		return;
	}

	int prev = _currentStep - 1;
	while (prev >= 0 && !hasStep(prev))
		--prev;

	if (prev >= 0) {
		_currentStep = prev;
		_pc.getCreatureInfo() = _stepSnapshots[_currentStep];
		updateSummaryLabels();
		updateStepButtons();
	}
}

void LevelUpGUI::updateStepButtons() {
	for (int i = 0; i < kStepCount; ++i) {
		const int num = i + 1;
		const bool applicable = hasStep(i);
		const bool isCurrent = (i == _currentStep);

		if (Odyssey::WidgetButton *btn = getButton(Common::String::format("BTN_STEPNAME%d", num))) {
			btn->setInvisible(!applicable);
			btn->setDisabled(!isCurrent);
			if (applicable) {
				btn->show();
				if (isCurrent)
					btn->setStaticHighlight();
				else
					btn->setPermanentHighlight(false);
			} else {
				btn->hide();
			}
		}

		if (Odyssey::WidgetLabel *lbl = getLabel(Common::String::format("LBL_%d", num))) {
			lbl->setInvisible(!applicable);
			if (applicable)
				lbl->show();
			else
				lbl->hide();
		}

		if (Odyssey::WidgetLabel *lblNum = getLabel(Common::String::format("LBL_NUM%d", num))) {
			lblNum->setInvisible(!applicable);
			if (applicable)
				lblNum->show();
			else
				lblNum->hide();
		}
	}
}

void LevelUpGUI::updateSummaryLabels() {
	populateCharacterSheet(_pc);

	const int nextLevel = _pc.getHitDice() + 1;
	const Common::UString nextLevelText = Common::composeString(nextLevel);
	setWidgetText("LBL_LEVEL_VAL", nextLevelText);
	setWidgetText("LBL_LEVEL", nextLevelText);
}

void LevelUpGUI::callbackActive(::Engines::Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_CANCEL" || tag == "BTN_BACK") {
		retreatStep();
		return;
	}

	if (!_forced && !KotORBase::canLevelUp(_pc)) {
		_pc.getCreatureInfo() = _initialInfo;
		_returnCode = 1;
		return;
	}

	if (tag == "BTN_STEPNAME1" && _currentStep == kStepAbilities) {
		_stepSnapshots[kStepAbilities] = _pc.getCreatureInfo();
		if (showAbilities())
			advanceStep();
		else
			_pc.getCreatureInfo() = _stepSnapshots[kStepAbilities];
		updateSummaryLabels();
		updateStepButtons();
		return;
	}

	if (tag == "BTN_STEPNAME2" && _currentStep == kStepSkills) {
		_stepSnapshots[kStepSkills] = _pc.getCreatureInfo();
		if (showSkills())
			advanceStep();
		else
			_pc.getCreatureInfo() = _stepSnapshots[kStepSkills];
		updateSummaryLabels();
		updateStepButtons();
		return;
	}

	if (tag == "BTN_STEPNAME3" && _currentStep == kStepFeats) {
		_stepSnapshots[kStepFeats] = _pc.getCreatureInfo();
		if (showFeats())
			advanceStep();
		else
			_pc.getCreatureInfo() = _stepSnapshots[kStepFeats];
		updateSummaryLabels();
		updateStepButtons();
		return;
	}

	if (tag == "BTN_STEPNAME4" && _currentStep == kStepForcePowers) {
		_stepSnapshots[kStepForcePowers] = _pc.getCreatureInfo();
		if (showForcePowers())
			advanceStep();
		else
			_pc.getCreatureInfo() = _stepSnapshots[kStepForcePowers];
		updateSummaryLabels();
		updateStepButtons();
		return;
	}

	if ((tag == "BTN_STEPNAME5" && _currentStep == kStepAccept) || tag == "BTN_ACCEPT") {
		finalizeLevelUp();
		updateSummaryLabels();
		_returnCode = 1;
		return;
	}
}

void LevelUpGUI::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	if (key == Events::kKeyEscape) {
		retreatStep();
		return;
	}

	if (key == Events::kKeyReturn) {
		const Common::UString tag = Common::String::format("BTN_STEPNAME%d", _currentStep + 1);
		if (Widget *w = getWidget(tag, false))
			callbackActive(*w);
	}
}

void LevelUpGUI::callbackRun() {
}

void LevelUpGUI::finalizeLevelUp() {
	KotORBase::applyLevelUp(_pc);
	_module.playSound("gui_levelup");
}

bool LevelUpGUI::showAbilities() {
	LevelUpAbilitiesMenu menu(_pc.getCreatureInfo(), _console);
	sub(menu);
	return menu.isAccepted();
}

bool LevelUpGUI::showSkills() {
	LevelUpSkillsMenu menu(_pc.getCreatureInfo(), _console);
	sub(menu);
	return menu.isAccepted();
}

bool LevelUpGUI::showFeats() {
	LevelUpFeatsMenu menu(_pc.getCreatureInfo(), _console);
	sub(menu);
	return menu.isAccepted();
}

bool LevelUpGUI::showForcePowers() {
	LevelUpForcePowersMenu menu(_pc.getCreatureInfo(), _console);
	sub(menu);
	return menu.isAccepted();
}

} // End of namespace KotOR

} // End of namespace Engines
