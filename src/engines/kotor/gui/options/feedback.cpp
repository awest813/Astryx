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
 *  The feedback menu.
 */

#include "src/common/configman.h"

#include "src/aurora/talkman.h"

#include "src/engines/aurora/util.h"
#include "src/engines/aurora/widget.h"

#include "src/engines/odyssey/checkboxitem.h"
#include "src/engines/odyssey/listbox.h"

#include "src/engines/kotor/gui/options/feedback.h"

namespace Engines {

namespace KotOR {

using KotORBase::FeedbackOption;
using KotORBase::getFeedbackOptions;

static const char * const kListOptions     = "LB_OPTIONS";
static const char * const kListDescription = "LB_DESC";

OptionsFeedbackMenu::OptionsFeedbackMenu(::Engines::Console *console) : KotORBase::GUI(console) {
	load("optfeedback");

	addBackground(KotORBase::kBackgroundTypeMenu);

	Odyssey::WidgetListBox *options = getListBox(kListOptions);
	if (options) {
		options->setItemWidgetFactoryFunction([options](Engines::GUI &gui, const Common::UString &tag) {
			return new Odyssey::WidgetCheckBoxItem(gui, tag, options);
		});
		options->createItemWidgets(getFeedbackOptions().size());
		options->setHideScrollbar(true);
	}

	Odyssey::WidgetListBox *description = getListBox(kListDescription);
	if (description) {
		description->createItemWidgets(1);
		description->setAdjustHeight(true);
	}
}

OptionsFeedbackMenu::~OptionsFeedbackMenu() {
}

void OptionsFeedbackMenu::show() {
	readConfig();
	displayOptions();

	_description = -1;
	showDescription(0);

	GUI::show();
}

void OptionsFeedbackMenu::readConfig() {
	for (const FeedbackOption &option : getFeedbackOptions())
		_enabled[option.id] = KotORBase::isFeedbackEnabled(option.id);
}

void OptionsFeedbackMenu::setDefault() {
	for (const FeedbackOption &option : getFeedbackOptions())
		_enabled[option.id] = option.defaultOn;
}

void OptionsFeedbackMenu::adoptChanges() {
	for (const FeedbackOption &option : getFeedbackOptions())
		KotORBase::setFeedbackEnabled(option.id, _enabled[option.id]);
}

void OptionsFeedbackMenu::displayOptions() {
	Odyssey::WidgetListBox *options = getListBox(kListOptions);
	if (!options)
		return;

	options->removeAllItems();
	for (const FeedbackOption &option : getFeedbackOptions())
		options->addItem(Odyssey::WidgetCheckBoxItem::makeContents(TalkMan.getString(option.label),
		                                                           _enabled[option.id]));

	options->refreshItemWidgets();
}

void OptionsFeedbackMenu::showDescription(int option) {
	const std::vector<FeedbackOption> &options = getFeedbackOptions();
	if ((option < 0) || (static_cast<size_t>(option) >= options.size()) || (option == _description))
		return;

	_description = option;

	Odyssey::WidgetListBox *description = getListBox(kListDescription);
	if (!description)
		return;

	description->removeAllItems();
	description->addItem(TalkMan.getString(options[option].description));
	description->refreshItemWidgets();
}

void OptionsFeedbackMenu::callbackRun() {
	Odyssey::WidgetListBox *options = getListBox(kListOptions);
	if (options)
		showDescription(options->getHoveredIndex());
}

void OptionsFeedbackMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "BTN_DEFAULT") {
		setDefault();
		displayOptions();
		return;
	}

	if (tag == "BTN_BACK") {
		adoptChanges();
		_returnCode = 1;
		return;
	}

	Odyssey::WidgetListBox *options = getListBox(kListOptions);
	if (!options || !tag.beginsWith(Common::UString(kListOptions) + "_ITEM_"))
		return;

	const int index = options->getSelectedIndex();
	const std::vector<FeedbackOption> &list = getFeedbackOptions();
	if ((index < 0) || (static_cast<size_t>(index) >= list.size()))
		return;

	const KotORBase::FeedbackOptionID id = list[index].id;
	_enabled[id] = !_enabled[id];

	options->setItem(index, Odyssey::WidgetCheckBoxItem::makeContents(TalkMan.getString(list[index].label),
	                                                                   _enabled[id]));
	options->refreshItemWidgets();

	playSound("gui_check", Sound::kSoundTypeSFX);
}

} // End of namespace KotOR

} // End of namespace Engines
