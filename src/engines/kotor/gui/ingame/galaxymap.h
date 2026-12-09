#ifndef ENGINES_KOTOR_GUI_INGAME_GALAXYMAP_H
#define ENGINES_KOTOR_GUI_INGAME_GALAXYMAP_H

#include "src/engines/kotorbase/gui/gui.h"

namespace Engines {

namespace KotORBase {
	class Module;
}

namespace KotOR {

class GalaxyMapMenu : public KotORBase::GUI {
public:
	GalaxyMapMenu(KotORBase::Module &module, ::Engines::Console *console = 0);
	~GalaxyMapMenu();

	void show();

protected:
	void callbackActive(Widget &widget) override;
	void callbackKeyInput(const Events::Key &key, const Events::EventType &type) override;

private:
	KotORBase::Module &_module;
	int _selectedPlanet { -1 };
	bool _anyConfigured { false };

	void fillPlanets();
	void selectPlanet(int planetIndex);
	Odyssey::WidgetButton *findPlanetButton(const char *retailTag, const char *legacyTag, int index);
	void acceptSelection();
};

} // End of namespace KotOR

} // End of namespace Engines

#endif // ENGINES_KOTOR_GUI_INGAME_GALAXYMAP_H
