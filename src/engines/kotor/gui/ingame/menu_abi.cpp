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
 *  The ingame abilities menu.
 */

#include "src/common/strutil.h"
#include "src/common/util.h"

#include "src/engines/aurora/widget.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/listbox.h"

#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/creatureinfo.h"
#include "src/engines/kotorbase/levelup.h"
#include "src/engines/kotorbase/module.h"

#include "src/engines/kotor/gui/ingame/menu_abi.h"

namespace Engines {

namespace KotOR {

static const struct {
	KotORBase::Skill skill;
	const char *name;
	KotORBase::Ability ability;
} kAbilitySkills[] = {
	{ KotORBase::kSkillComputerUse, "Computer Use", KotORBase::kAbilityIntelligence },
	{ KotORBase::kSkillDemolitions, "Demolitions",  KotORBase::kAbilityIntelligence },
	{ KotORBase::kSkillStealth,     "Stealth",      KotORBase::kAbilityDexterity    },
	{ KotORBase::kSkillAwareness,   "Awareness",    KotORBase::kAbilityWisdom       },
	{ KotORBase::kSkillPersuade,    "Persuade",     KotORBase::kAbilityCharisma     },
	{ KotORBase::kSkillRepair,      "Repair",       KotORBase::kAbilityIntelligence },
	{ KotORBase::kSkillSecurity,    "Security",     KotORBase::kAbilityWisdom       },
	{ KotORBase::kSkillTreatInjury, "Treat Injury", KotORBase::kAbilityWisdom       },
};

MenuAbilities::MenuAbilities(KotORBase::Module &module, Console *console) :
		KotORBase::MenuBase(module, console) {

	load("abilities");

	if (Odyssey::WidgetListBox *lb = getListBox("LB_ABILITY")) {
		lb->setItemSelectionEnabled(true);
		lb->setHideScrollbar(false);
		lb->createItemWidgets(4);
	}
}

void MenuAbilities::setTab(Tab tab) {
	_tab = tab;
	update();
}

void MenuAbilities::update() {
	MenuBase::update();

	if (KotORBase::Creature *leader = _module->getPartyLeader()) {
		updatePartyLeader("LBL_PORTRAIT");
		setWidgetText("LBL_NAME", leader->getName());
		populateAbilitiesSheet(*leader);
		fillAbilityList();
		updateSelectedDetails();
	}
}

void MenuAbilities::fillAbilityList() {
	KotORBase::Creature *leader = _module->getPartyLeader();
	Odyssey::WidgetListBox *lb = getListBox("LB_ABILITY");
	if (!leader || !lb)
		return;

	const KotORBase::CreatureInfo &info = leader->getCreatureInfo();
	lb->removeAllItems();

	if (_tab == kTabSkills) {
		for (size_t i = 0; i < ARRAYSIZE(kAbilitySkills); ++i) {
			const int total = leader->getSkillRank(kAbilitySkills[i].skill);
			lb->addItem(Common::UString(kAbilitySkills[i].name) + " (" + Common::composeString(total) + ")");
		}
	} else if (_tab == kTabFeats) {
		for (uint32_t feat : info.getFeats())
			lb->addItem(KotORBase::getFeatDisplayName(feat));
	} else if (_tab == kTabPowers) {
		for (uint32_t power : info.getForcePowers())
			lb->addItem(KotORBase::getForcePowerDisplayName(power));
	}

	if (!lb->isEmpty())
		lb->selectItemByIndex(0);
	lb->refreshItemWidgets();
}

void MenuAbilities::updateSelectedDetails() {
	KotORBase::Creature *leader = _module->getPartyLeader();
	Odyssey::WidgetListBox *lb = getListBox("LB_ABILITY");
	if (!leader)
		return;

	const int idx = lb ? lb->getSelectedIndex() : -1;
	if (_tab == kTabSkills && idx >= 0 && static_cast<size_t>(idx) < ARRAYSIZE(kAbilitySkills)) {
		const KotORBase::Skill skill = kAbilitySkills[idx].skill;
		const int baseRank = leader->getCreatureInfo().getSkillRank(skill);
		const int total    = leader->getSkillRank(skill);
		const int bonus    = total - baseRank;
		setWidgetText("LBL_RANKVAL",  Common::composeString(baseRank));
		setWidgetText("LBL_BONUSVAL", Common::composeString(bonus));
		setWidgetText("LBL_TOTALVAL", Common::composeString(total));
	} else {
		setWidgetText("LBL_RANKVAL",  "");
		setWidgetText("LBL_BONUSVAL", "");
		setWidgetText("LBL_TOTALVAL", "");
	}
}

void MenuAbilities::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();
	if (tag == "BTN_EXIT") {
		_returnCode = 1;
		return;
	}
	if (tag == "BTN_SKILLS") {
		setTab(kTabSkills);
		return;
	}
	if (tag == "BTN_FEATS") {
		setTab(kTabFeats);
		return;
	}
	if (tag == "BTN_POWERS") {
		setTab(kTabPowers);
		return;
	}
	if (tag == "LB_ABILITY" || tag.beginsWith("LB_ABILITY")) {
		updateSelectedDetails();
		return;
	}

	MenuBase::callbackActive(widget);
}

} // End of namespace KotOR

} // End of namespace Engines
