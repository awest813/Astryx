#include "src/common/util.h"
#include "src/common/string.h"

#include "src/aurora/2dareg.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/resman.h"
#include "src/aurora/talkman.h"

#include "src/events/events.h"

#include "src/engines/odyssey/button.h"
#include "src/engines/odyssey/label.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/script/container.h"
#include "src/engines/kotor/gui/ingame/galaxymap.h"

namespace Engines {

namespace KotOR {

struct PlanetEntry {
	const char *retailTag;    ///< Retail galaxymap.gui / planetary.2da GUITag.
	const char *legacyTag;    ///< Legacy fallback button tag.
	const char *label;        ///< Substring of the planet's planetary.2da label.
	int         planetIndex;  ///< Retail PLANET_* constant, if planetary.2da can't be read.
	const char *moduleResRef;
};

// Planet indices are the rows of planetary.2da, which is what the original
// scripts pass to SetPlanetAvailable() / SetPlanetSelectable() (PLANET_*).
static const PlanetEntry kPlanets[] = {
	{ "LBL_Planet_EndarSpire",   "BTN_END", "endar",     0, "end_m01aa"  },
	{ "LBL_Planet_Taris",        "BTN_TAR", "taris",     1, "tar_m02aa"  },
	{ "LBL_Planet_Dantooine",    "BTN_DAN", "dantooine", 3, "danm13"     },
	{ "LBL_Planet_Tatooine",     "BTN_TAT", "tatooine",  4, "tat_m17aa"  },
	{ "LBL_Planet_Kashyyyk",     "BTN_KAS", "kashyyyk",  5, "kas_m22aa"  },
	{ "LBL_Planet_Manaan",       "BTN_MAN", "manaan",    6, "manm26aa"   },
	{ "LBL_Planet_Korriban",     "BTN_KOR", "korriban",  7, "korr_m33aa" },
	{ "LBL_Planet_Leviathan",    "BTN_LEV", "leviathan", 8, "lev_m40aa"  },
	{ "LBL_Planet_UnknownWorld", "BTN_UNK", "unknown",   9, "unk_m41aa"  },
	{ "LBL_Planet_StarForge",    "BTN_STA", "star",     10, "sta_m45aa"  },
	{ "LBL_Live01",              "BTN_YAV", "live01",   11, "liv_m99aa"  },
};

/** The planet's row in planetary.2da, falling back to the retail constant. */
static int getPlanetIndex(const PlanetEntry &planet) {
	try {
		const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("planetary");
		for (size_t i = 0; i < twoda.getRowCount(); ++i) {
			const Aurora::TwoDARow &row = twoda.getRow(i);
			if (row.getString("label").toLower().contains(planet.label) ||
			    row.getString("guitag").equalsIgnoreCase(planet.retailTag))
				return static_cast<int>(i);
		}
	} catch (...) {
	}

	return planet.planetIndex;
}

static Common::UString getPlanetIcon(int index) {
	try {
		const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("planetary");
		if (index >= 0 && static_cast<size_t>(index) < twoda.getRowCount()) {
			const Common::UString icon = twoda.getRow(index).getString("icon");
			if (!icon.empty() && icon != "****")
				return icon;
		}
	} catch (...) {
	}
	return "";
}

static Common::UString getPlanetGuiTag(int index, const char *fallback) {
	try {
		const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("planetary");
		if (index >= 0 && static_cast<size_t>(index) < twoda.getRowCount()) {
			const Common::UString tag = twoda.getRow(index).getString("guitag");
			if (!tag.empty())
				return tag;
		}
	} catch (...) {
	}
	return fallback;
}

GalaxyMapMenu::GalaxyMapMenu(KotORBase::Module &module, ::Engines::Console *console) :
		KotORBase::GUI(console),
		_module(module) {

	load("galaxymap");
	addBackground(KotORBase::kBackgroundTypeMenu);
}

GalaxyMapMenu::~GalaxyMapMenu() {
}

Odyssey::WidgetButton *GalaxyMapMenu::findPlanetButton(const char *retailTag, const char *legacyTag, int index) {
	const Common::UString guiTag = getPlanetGuiTag(index, retailTag);
	if (Odyssey::WidgetButton *button = getButton(guiTag))
		return button;
	if (Odyssey::WidgetButton *button = getButton(retailTag))
		return button;
	if (Odyssey::WidgetButton *button = getButton(legacyTag))
		return button;

	return getButton(Common::String::format("_%d", index));
}

void GalaxyMapMenu::show() {
	KotORBase::GUI::show();
	fillPlanets();
}

void GalaxyMapMenu::fillPlanets() {
	_anyConfigured = false;
	for (size_t i = 0; i < ARRAYSIZE(kPlanets); ++i) {
		if (_module.getPlanetAvailable(getPlanetIndex(kPlanets[i])))
			_anyConfigured = true;
	}

	// Hide unused Xbox Live DLC planet placeholders (LBL_Live01..05) first;
	// unlocked live planets (e.g., Yavin Station on LBL_Live01) are re-shown below.
	for (int live = 1; live <= 5; ++live) {
		if (Odyssey::WidgetButton *liveBtn = getButton(Common::String::format("LBL_Live%02d", live)))
			liveBtn->hide();
	}

	int firstSelectable = -1;
	for (size_t i = 0; i < ARRAYSIZE(kPlanets); ++i) {
		const int index = getPlanetIndex(kPlanets[i]);

		Odyssey::WidgetButton *btn = findPlanetButton(kPlanets[i].retailTag, kPlanets[i].legacyTag, index);
		if (!btn)
			continue;

		const bool available = _anyConfigured ? _module.getPlanetAvailable(index) : (index >= 3 && index <= 7);
		const bool selectable = _anyConfigured ? _module.getPlanetSelectable(index) : available;

		if (!available) {
			btn->hide();
			continue;
		}

		const Common::UString icon = getPlanetIcon(index);
		if (!icon.empty())
			btn->setFill(icon);

		btn->show();
		btn->setDisabled(!selectable);
		if (selectable && firstSelectable < 0)
			firstSelectable = index;
	}

	const int current = _module.getSelectedPlanet();
	if (current >= 0 && (!_anyConfigured || (_module.getPlanetAvailable(current) && _module.getPlanetSelectable(current)))) {
		selectPlanet(current);
	} else if (firstSelectable >= 0) {
		selectPlanet(firstSelectable);
	} else {
		_selectedPlanet = -1;
		if (Odyssey::WidgetButton *acceptBtn = getButton("BTN_ACCEPT"))
			acceptBtn->setDisabled(true);
	}
}

void GalaxyMapMenu::selectPlanet(int planetIndex) {
	if (planetIndex < 0)
		return;
	if (_anyConfigured && (!_module.getPlanetAvailable(planetIndex) || !_module.getPlanetSelectable(planetIndex)))
		return;

	_selectedPlanet = planetIndex;
	_module.setSelectedPlanet(planetIndex);

	if (Odyssey::WidgetButton *acceptBtn = getButton("BTN_ACCEPT"))
		acceptBtn->setDisabled(false);

	for (size_t i = 0; i < ARRAYSIZE(kPlanets); ++i) {
		const int idx = getPlanetIndex(kPlanets[i]);
		if (Odyssey::WidgetButton *btn = findPlanetButton(kPlanets[i].retailTag, kPlanets[i].legacyTag, idx)) {
			if (idx == planetIndex)
				btn->setStaticHighlight();
			else
				btn->setPermanentHighlight(false);
		}
	}

	Common::UString name;
	Common::UString desc;
	try {
		const Aurora::TwoDAFile &twoda = TwoDAReg.get2DA("planetary");
		if (planetIndex >= 0 && static_cast<size_t>(planetIndex) < twoda.getRowCount()) {
			const Aurora::TwoDARow &row = twoda.getRow(planetIndex);
			const int nameRef = row.getInt("name");
			const int descRef = row.getInt("description");
			if (nameRef > 0)
				name = TalkMan.getString(nameRef);
			if (descRef > 0)
				desc = TalkMan.getString(descRef);
		}
	} catch (...) {
	}

	if (Odyssey::WidgetLabel *lblName = getLabel("LBL_PLANETNAME"))
		lblName->setText(name);
	if (Odyssey::WidgetLabel *lblDesc = getLabel("LBL_DESC"))
		lblDesc->setText(desc);
}

void GalaxyMapMenu::acceptSelection() {
	if (_selectedPlanet < 0)
		return;
	if (_anyConfigured && (!_module.getPlanetAvailable(_selectedPlanet) || !_module.getPlanetSelectable(_selectedPlanet)))
		return;

	_module.playSound("gui_actuse");
	_module.setSelectedPlanet(_selectedPlanet);
	_returnCode = 2;

	// As KotOR.js MenuGalaxyMap: accepting runs k_sup_galaxymap, which handles
	// travel movies, the Escape from Taris turret battle, Leviathan, and destination loading.
	if (ResMan.hasResource("k_sup_galaxymap", Aurora::kFileTypeNCS)) {
		KotORBase::ScriptContainer::runScript("k_sup_galaxymap", _module.getCurrentArea(), _module.getPC());
		return;
	}

	for (size_t i = 0; i < ARRAYSIZE(kPlanets); ++i) {
		if (getPlanetIndex(kPlanets[i]) == _selectedPlanet) {
			_module.playMovie("Hyperspace");
			_module.load(kPlanets[i].moduleResRef);
			return;
		}
	}
}

void GalaxyMapMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_BACK" || tag == "BTN_EXIT") {
		_returnCode = 1;
		return;
	}

	if (tag == "BTN_ACCEPT") {
		acceptSelection();
		return;
	}

	for (size_t i = 0; i < ARRAYSIZE(kPlanets); ++i) {
		const int index = getPlanetIndex(kPlanets[i]);
		const Common::UString guiTag = getPlanetGuiTag(index, kPlanets[i].retailTag);
		if (tag == guiTag || tag == kPlanets[i].retailTag ||
		    tag == kPlanets[i].legacyTag || tag == Common::String::format("_%d", index)) {
			if (_anyConfigured && (!_module.getPlanetAvailable(index) || !_module.getPlanetSelectable(index)))
				return;
			_module.playSound("gui_actscroll");
			selectPlanet(index);
			// If there is no BTN_ACCEPT (legacy test GUI), travel immediately.
			if (!getButton("BTN_ACCEPT"))
				acceptSelection();
			return;
		}
	}
}

void GalaxyMapMenu::callbackKeyInput(const Events::Key &key, const Events::EventType &type) {
	if (type != Events::kEventKeyDown)
		return;

	switch (key) {
	case Events::kKeyEscape:
		_returnCode = 1;
		break;
	case Events::kKeyReturn:
		acceptSelection();
		break;
	default:
		break;
	}
}

} // End of namespace KotOR

} // End of namespace Engines
