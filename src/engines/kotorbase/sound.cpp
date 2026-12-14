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
 *  In-game sound within an area in KotOR games.
 */

#include "src/common/endianness.h"
#include "src/common/random.h"

#include "src/aurora/resman.h"
#include "src/aurora/gff3file.h"

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"

#include "src/engines/kotorbase/sound.h"

namespace Engines {

namespace KotORBase {

SoundObject::SoundObject(const Aurora::GFF3Struct &sound) :
		Object(kObjectTypeSound),
		_positional(false),
		_looping(false),
		_random(false),
		_interval(0) {
	_templateResRef = sound.getString("TemplateResRef");
	_tag = sound.getString("Tag");

	std::unique_ptr<Aurora::GFF3File> uts;
	if (!_templateResRef.empty())
		uts.reset(loadOptionalGFF3(_templateResRef, Aurora::kFileTypeUTS, MKTAG('U', 'T', 'S', ' ')));

	if (!uts) {
		warning("Sound \"%s\" has no blueprint", _templateResRef.c_str());
		return;
	}

	const Aurora::GFF3Struct &gff = uts->getTopLevel();

	_tag  = sound.getString("Tag", gff.getString("Tag", _tag));
	_name = gff.getString("LocName", _tag);

	if (gff.hasField("Sounds")) {
		Aurora::GFF3List soundFileList = gff.getList("Sounds");
		for (Aurora::GFF3List::const_iterator c = soundFileList.begin(); c != soundFileList.end(); ++c) {
			const Common::UString file = (*c)->getString("Sound");
			if (!file.empty())
				_soundFiles.push_back(file);
		}
	}

	_looping    = gff.getBool("Looping");
	_positional = gff.getBool("Positional");
	_random     = gff.getBool("Random");
	_interval   = gff.getUint("Interval");

	setPosition(
			static_cast<float>(sound.getDouble("XPosition")),
			static_cast<float>(sound.getDouble("YPosition")),
			static_cast<float>(sound.getDouble("ZPosition"))
	);

	if (_soundFiles.empty())
		return;

	Common::UString soundFile = _soundFiles[0];
	if (_random && _soundFiles.size() > 1)
		soundFile = _soundFiles[RNG.getNext(0, static_cast<int>(_soundFiles.size()))];

	Common::SeekableReadStream *soundStream = ResMan.getResource(Aurora::kResourceSound, soundFile);
	if (!soundStream)
		return;

	try {
		_sound = SoundMan.playSoundFile(soundStream, Sound::kSoundTypeSFX, _looping);
	} catch (Common::Exception &e) {
		warning("SoundObject \"%s\": failed to play \"%s\": %s", _tag.c_str(), soundFile.c_str(), e.what());
		return;
	}

	if (!SoundMan.isValidChannel(_sound))
		return;

	_gain = CLIP(static_cast<float>(gff.getUint("Volume", 127)) / 127.0f, 0.0f, 1.0f);
	SoundMan.setChannelGain(_sound, _gain);
	if (_positional) {
		SoundMan.setChannelRelative(_sound, false);
		float x, y, z;
		getPosition(x, y, z);
		SoundMan.setChannelPosition(_sound, x, y, z);

		const float minDist = MAX(static_cast<float>(gff.getDouble("MinDistance")), 0.0f);
		float maxDist = static_cast<float>(gff.getDouble("MaxDistance"));
		if (maxDist <= minDist)
			maxDist = minDist + 20.0f;
		SoundMan.setChannelDistance(_sound, minDist, maxDist);
	} else {
		// Non-positional area-wide ambient sound: keep listener-relative at origin
		// so it does not attenuate as the player moves away from world (0, 0, 0).
		SoundMan.setChannelRelative(_sound, true);
		SoundMan.setChannelPosition(_sound, 0.0f, 0.0f, 0.0f);
	}

	if (sound.getBool("Active", gff.getBool("Active")))
		play();
}

SoundObject::~SoundObject() {
	stop();
}

void SoundObject::setPosition(float x, float y, float z) {
	Object::setPosition(x, y, z);

	if (_positional && SoundMan.isValidChannel(_sound))
		SoundMan.setChannelPosition(_sound, x, y, z);
}

void SoundObject::setVolume(uint8_t volume) {
	_gain = CLIP(static_cast<float>(volume) / 127.0f, 0.0f, 1.0f);
	if (!SoundMan.isValidChannel(_sound))
		return;
	SoundMan.setChannelGain(_sound, _gain);
}

void SoundObject::play() {
	if (SoundMan.isValidChannel(_sound))
		SoundMan.startChannel(_sound);
}

void SoundObject::stop() {
	if (SoundMan.isValidChannel(_sound))
		SoundMan.stopChannel(_sound);
}

void SoundObject::fadeAndStop(float duration) {
	if (!SoundMan.isValidChannel(_sound))
		return;
	const float clampedDuration = CLIP(duration, 0.0f, 0.25f);
	if (clampedDuration <= 0.0f || _gain <= 0.001f) {
		stop();
		return;
	}

	static const int kFadeSteps = 6;
	const uint32_t stepMs = MAX<uint32_t>(static_cast<uint32_t>((clampedDuration / static_cast<float>(kFadeSteps)) * 1000.0f), 1u);
	float gain = _gain;

	for (int step = 0; step < kFadeSteps; ++step) {
		gain *= 0.60f;
		SoundMan.setChannelGain(_sound, gain);
		EventMan.delay(stepMs);
	}

	stop();
}

} // End of namespace KotORBase

} // End of namespace Engines
