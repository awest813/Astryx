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
 *  The sound menu.
 */

#include "src/common/configman.h"
#include "src/common/string.h"
#include "src/common/util.h"

#include "src/sound/sound.h"

#include "src/engines/aurora/widget.h"
#include "src/engines/odyssey/label.h"
#include "src/engines/odyssey/slider.h"

#include "src/engines/kotor/gui/options/sound.h"
#include "src/engines/kotor/gui/options/soundadv.h"

namespace Engines {

namespace KotOR {

OptionsSoundMenu::OptionsSoundMenu(::Engines::Console *console) : KotORBase::GUI(console) {
	load("optsound");

	addBackground(KotORBase::kBackgroundTypeMenu);

	_advanced = std::make_unique<OptionsSoundAdvancedMenu>(_console);
	loadSettings();
}

OptionsSoundMenu::~OptionsSoundMenu() {
}

void OptionsSoundMenu::loadSettings() {
	applyVolume("SLI_MUSIC", "LBL_MUSIC", "volume_music", Sound::kSoundTypeMusic,
	            static_cast<float>(ConfigMan.getDouble("volume_music", 1.0)), false);
	applyVolume("SLI_VO",    "LBL_VO",    "volume_voice", Sound::kSoundTypeVoice,
	            static_cast<float>(ConfigMan.getDouble("volume_voice", 1.0)), false);
	applyVolume("SLI_FX",    "LBL_FX",    "volume_sfx",   Sound::kSoundTypeSFX,
	            static_cast<float>(ConfigMan.getDouble("volume_sfx",   1.0)), false);
	applyVolume("SLI_MOVIE", "LBL_MOVIE", "volume_video", Sound::kSoundTypeVideo,
	            static_cast<float>(ConfigMan.getDouble("volume_video", 1.0)), false);
}

void OptionsSoundMenu::applyVolume(const Common::UString &sliderTag, const Common::UString &labelTag,
                                   const Common::UString &configKey, int soundType, float value,
                                   bool persist) {
	value = CLIP(value, 0.0f, 1.0f);
	if (Odyssey::WidgetSlider *slider = getSlider(sliderTag))
		slider->setValue(value);

	ConfigMan.setDouble(configKey, static_cast<double>(value), persist);
	SoundMan.setTypeGain(static_cast<Sound::SoundType>(soundType), value);

	if (Odyssey::WidgetLabel *lbl = getLabel(labelTag)) {
		const int pct = static_cast<int>(value * 100.0f + 0.5f);
		const char *name = (soundType == Sound::kSoundTypeMusic) ? "Music" :
		                   (soundType == Sound::kSoundTypeVoice) ? "Voice" :
		                   (soundType == Sound::kSoundTypeSFX)   ? "Sound FX" : "Movies";
		lbl->setText(Common::String::format("%s: %d%%", name, pct));
	}
}

void OptionsSoundMenu::callbackActive(Widget &widget) {
	const Common::UString &tag = widget.getTag();

	if (tag == "SLI_MUSIC") {
		if (Odyssey::WidgetSlider *s = getSlider("SLI_MUSIC"))
			applyVolume("SLI_MUSIC", "LBL_MUSIC", "volume_music", Sound::kSoundTypeMusic, s->getValue());
		return;
	}
	if (tag == "SLI_VO") {
		if (Odyssey::WidgetSlider *s = getSlider("SLI_VO"))
			applyVolume("SLI_VO", "LBL_VO", "volume_voice", Sound::kSoundTypeVoice, s->getValue());
		return;
	}
	if (tag == "SLI_FX") {
		if (Odyssey::WidgetSlider *s = getSlider("SLI_FX"))
			applyVolume("SLI_FX", "LBL_FX", "volume_sfx", Sound::kSoundTypeSFX, s->getValue());
		return;
	}
	if (tag == "SLI_MOVIE") {
		if (Odyssey::WidgetSlider *s = getSlider("SLI_MOVIE"))
			applyVolume("SLI_MOVIE", "LBL_MOVIE", "volume_video", Sound::kSoundTypeVideo, s->getValue());
		return;
	}

	if (tag == "BTN_ADVANCED") {
		sub(*_advanced);
		return;
	}

	if (tag == "BTN_DEFAULT") {
		applyVolume("SLI_MUSIC", "LBL_MUSIC", "volume_music", Sound::kSoundTypeMusic, 1.0f);
		applyVolume("SLI_VO",    "LBL_VO",    "volume_voice", Sound::kSoundTypeVoice, 1.0f);
		applyVolume("SLI_FX",    "LBL_FX",    "volume_sfx",   Sound::kSoundTypeSFX,   1.0f);
		applyVolume("SLI_MOVIE", "LBL_MOVIE", "volume_video", Sound::kSoundTypeVideo, 1.0f);
		return;
	}

	if (tag == "BTN_BACK") {
		_returnCode = 1;
		return;
	}
}

} // End of namespace KotOR

} // End of namespace Engines
