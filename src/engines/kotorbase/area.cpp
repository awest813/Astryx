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
 *  The context holding an area in KotOR games.
 */

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <memory>

#include "src/common/util.h"
#include "src/common/configman.h"
#include "src/common/random.h"
#include "src/common/error.h"
#include "src/common/readstream.h"
#include "src/common/maths.h"
#include "src/common/debug.h"

#include "src/aurora/resman.h"
#include "src/aurora/gff3file.h"
#include "src/aurora/gff3writer.h"
#include "src/common/memreadstream.h"
#include "src/common/memwritestream.h"
#include "src/aurora/2dafile.h"
#include "src/aurora/2dareg.h"
#include "src/aurora/nwscript/objectman.h"

#include "src/graphics/graphics.h"
#include "src/graphics/camera.h"
#include "src/graphics/renderable.h"

#include "src/graphics/aurora/cursorman.h"
#include "src/graphics/aurora/textureman.h"
#include "src/graphics/aurora/texturehandle.h"

#include "src/sound/sound.h"

#include "src/events/events.h"

#include "src/engines/aurora/util.h"
#include "src/engines/aurora/localpathfinding.h"

#include "src/engines/kotorbase/room.h"
#include "src/engines/kotorbase/creature.h"
#include "src/engines/kotorbase/placeable.h"
#include "src/engines/kotorbase/store.h"
#include "src/engines/kotorbase/door.h"
#include "src/engines/kotorbase/waypoint.h"
#include "src/engines/kotorbase/trigger.h"
#include "src/engines/kotorbase/encounter.h"
#include "src/engines/kotorbase/sound.h"
#include "src/engines/kotorbase/area.h"
#include "src/engines/kotorbase/path/pathfollow.h"
#include "src/engines/kotorbase/item.h"
#include "src/engines/kotorbase/module.h"
#include "src/engines/kotorbase/actionexecutor.h"
#include "src/engines/kotorbase/creaturesearch.h"
#include "src/engines/kotorbase/reputation.h"
#include "src/engines/kotorbase/trap.h"

#include "src/engines/kotorbase/path/pathfinding.h"
#include "src/engines/kotorbase/path/objectwalkmesh.h"
#include "src/engines/kotorbase/path/doorwalkmesh.h"
#include "src/engines/kotorbase/visualeffects.h"
#include "src/engines/kotorbase/creaturesounds.h"

namespace Engines {

namespace KotORBase {

/** The event number k_ai_master handles as a party member's heartbeat (KOTOR_HENCH_EVENT_ON_HEARTBEAT). */
static const int kHenchmanHeartbeatEvent = 2001;

namespace {

/** Procedural waving grass field built from walkmesh Grass faces and ARE Grass_* settings. */
class AreaGrass : public Graphics::Renderable {
public:
	struct Tuft {
		float x, y, z;
		float size;
		float cosA, sinA;
		float u0, v0, u1, v1;
		float phase;
	};

	AreaGrass(const Common::UString &textureName, std::vector<Tuft> &&tufts,
	          float r = 1.0f, float g = 1.0f, float b = 1.0f) :
			Graphics::Renderable(Graphics::kRenderableTypeObject),
			_tufts(std::move(tufts)),
			_r(r), _g(g), _b(b) {
		try {
			_texture = TextureMan.get(textureName);
		} catch (...) {
			_texture.clear();
		}
	}

	~AreaGrass() {
		hide();
	}

	void calculateDistance() override {
		_distance = 0.0f;
	}

	void setTint(float r, float g, float b) {
		_r = r;
		_g = g;
		_b = b;
	}

	void render(Graphics::RenderPass pass) override {
		if (pass != Graphics::kRenderPassOpaque || _texture.empty() || _tufts.empty())
			return;
		if (!ConfigMan.getBool("grass", true))
			return;

		const float *cam = CameraMan.getPosition();
		const float cx = cam[0];
		const float cy = cam[1];
		const float t = static_cast<float>(EventMan.getTimestamp()) * 0.0018f;
		static const float kFadeStart = 60.0f;
		static const float kMaxDist   = 85.0f;
		static const float kMaxDistSq = kMaxDist * kMaxDist;
		static const float kFadeStartSq = kFadeStart * kFadeStart;
		static const float kInvFadeRange = 1.0f / (kMaxDist - kFadeStart);

		glDisable(GL_CULL_FACE);
		glEnable(GL_ALPHA_TEST);
		glAlphaFunc(GL_GREATER, 0.45f);
		glColor4f(_r, _g, _b, 1.0f);

		TextureMan.activeTexture(0);
		TextureMan.set(_texture, Graphics::Aurora::TextureManager::kModeDiffuse);

		glBegin(GL_QUADS);
		for (const Tuft &g : _tufts) {
			const float dx = g.x - cx;
			const float dy = g.y - cy;
			const float distSq = dx * dx + dy * dy;
			if (distSq > kMaxDistSq)
				continue;

			float heightScale = 1.0f;
			if (distSq > kFadeStartSq) {
				const float dist = std::sqrt(distSq);
				heightScale = CLIP((kMaxDist - dist) * kInvFadeRange, 0.0f, 1.0f);
				if (heightScale <= 0.05f)
					continue;
			}

			const float hw = g.size * 0.5f;
			const float h  = g.size * 0.85f * heightScale;
			const float sway = std::sin(t + g.phase) * (g.size * 0.14f);
			const float sx = sway * 0.8f;
			const float sy = sway * 0.6f;

			// Quad 1 along (cosA, sinA)
			const float ax = g.cosA * hw;
			const float ay = g.sinA * hw;
			glTexCoord2f(g.u0, g.v0); glVertex3f(g.x - ax,      g.y - ay,      g.z - 0.03f);
			glTexCoord2f(g.u1, g.v0); glVertex3f(g.x + ax,      g.y + ay,      g.z - 0.03f);
			glTexCoord2f(g.u1, g.v1); glVertex3f(g.x + ax + sx, g.y + ay + sy, g.z + h);
			glTexCoord2f(g.u0, g.v1); glVertex3f(g.x - ax + sx, g.y - ay + sy, g.z + h);

			// Quad 2 perpendicular (-sinA, cosA)
			const float bx = -g.sinA * hw;
			const float by =  g.cosA * hw;
			glTexCoord2f(g.u0, g.v0); glVertex3f(g.x - bx,      g.y - by,      g.z - 0.03f);
			glTexCoord2f(g.u1, g.v0); glVertex3f(g.x + bx,      g.y + by,      g.z - 0.03f);
			glTexCoord2f(g.u1, g.v1); glVertex3f(g.x + bx + sx, g.y + by + sy, g.z + h);
			glTexCoord2f(g.u0, g.v1); glVertex3f(g.x - bx + sx, g.y - by + sy, g.z + h);
		}
		glEnd();

		TextureMan.set();
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glAlphaFunc(GL_GREATER, 0.0f);
		glEnable(GL_CULL_FACE);
	}

private:
	Graphics::Aurora::TextureHandle _texture;
	std::vector<Tuft> _tufts;
	float _r { 1.0f }, _g { 1.0f }, _b { 1.0f };
};

} // End of anonymous namespace

Area::Area(Module &module, const Common::UString &resRef) :
		Object(kObjectTypeArea),
		_module(&module),
		_resRef(resRef),
		_visible(false),
		_activeObject(0),
		_highlightAll(false),
		_triggersVisible(false),
		_walkmeshInvisible(true),
		_worldVisualEffects(std::make_unique<WorldVisualEffects>()) {

	_pathfinding = new Pathfinding(_module->getWalkableSurfaces());
	_pathfinding->showWalkmesh(!_walkmeshInvisible);
	_localPathfinding = new Engines::LocalPathfinding(_pathfinding);
	_localPathfinding->showWalkmesh(!_walkmeshInvisible);

	try {
		load();
	} catch (...) {
		clear();
		throw;
	}

	// Tell the module that we exist
	_module->addObject(*this);
}

Area::~Area() {
	_module->removeObject(*this);

	hide();

	removeFocus();

	_worldVisualEffects->clear();

	clear();

	delete _localPathfinding;
	delete _pathfinding;
}

void Area::load() {
	loadLYT(); // Room layout
	loadVIS(); // Room visibilities

	loadRooms();

	_are = std::make_unique<Aurora::GFF3File>(_resRef, Aurora::kFileTypeARE, MKTAG('A', 'R', 'E', ' '));
	loadARE(_are->getTopLevel());

	Aurora::GFF3File git(_resRef, Aurora::kFileTypeGIT, MKTAG('G', 'I', 'T', ' '));
	loadGIT(git.getTopLevel());

	loadPersistence();

	// Mines spotted before a save: their models were added after the object
	// map was built, so they must be added again to be clicked on.
	for (Trigger *trigger : _triggers)
		if (trigger->isTrap() && trigger->isTrapDetected())
			addToObjectMap(trigger);

	seedTriggerOccupants();
}

Common::UString Area::getPersistenceKey(const Object &object, std::map<Common::UString, int> &tagCounts) const {
	// Several doors/containers often share a tag; number the repeats (in GIT
	// order) so they don't overwrite each other's state. The first keeps the
	// plain key, which older saves used.
	Common::UString key = _resRef + ":" + object.getTag();

	const int count = tagCounts[object.getTag()]++;
	if (count > 0)
		key += Common::String::format("#%d", count);

	return key;
}

static std::shared_ptr<Aurora::GFF3File> finishStateGFF(Aurora::GFF3Writer &writer) {
	Common::MemoryWriteStreamDynamic memStream(true);
	writer.write(memStream);

	// The GFF takes over the buffer.
	memStream.setDisposable(false);
	return std::make_shared<Aurora::GFF3File>(
		new Common::MemoryReadStream(memStream.getData(), memStream.size(), true));
}

void Area::assignPersistenceKeys() {
	std::map<Common::UString, int> tagCounts;
	std::map<Common::UString, int> triggerTagCounts;
	for (auto &object : _objects) {
		if (!object->isPersistent())
			continue;

		// Triggers have keys of their own, so that saves made before triggers
		// were kept still find their doors and placeables.
		if (object->getType() == kObjectTypeTrigger)
			object->setPersistenceKey("trigger@" + getPersistenceKey(*object, triggerTagCounts));
		else
			object->setPersistenceKey(getPersistenceKey(*object, tagCounts));
	}
}

Common::UString Area::getSpawnedCreaturesKey() const {
	return _resRef + ":@spawned";
}

Common::UString Area::getPlacedMinesKey() const {
	return _resRef + ":@mines";
}

Common::UString Area::getAreaLocalsKey() const {
	return _resRef + ":@area";
}

Common::UString Area::getModuleLocalsKey() const {
	return _module->getResRef() + ":@module";
}

/** The GIT-like trigger instance of a laid mine (without its trap fields). */
static void writeMineInstance(Aurora::GFF3WriterStruct &gff, const Common::UString &tag, uint32_t faction,
                              const Common::UString &script, const glm::vec3 &position) {
	gff.addExoString("Tag", tag);
	gff.addUint32("Type", Trigger::kKindTrap);
	gff.addUint32("Faction", faction);
	gff.addResRef("OnTrapTriggered", script);

	gff.addFloat("XPosition", position.x);
	gff.addFloat("YPosition", position.y);
	gff.addFloat("ZPosition", position.z);

	Aurora::GFF3WriterListPtr geometry = gff.addList("Geometry");
	for (const glm::vec3 &point : TrapRules::getMineGeometry(TrapRules::kMineHalfSize)) {
		Aurora::GFF3WriterStructPtr vertex = geometry->addStruct();
		vertex->addFloat("PointX", point.x);
		vertex->addFloat("PointY", point.y);
		vertex->addFloat("PointZ", point.z);
	}
}

void Area::loadPersistence() {
	assignPersistenceKeys();

	/* The area's and the module's own script variables. Scripts keep "has this
	 * run before" flags there (k_inc_end's HasNeverTriggered on the area), so
	 * they must survive leaving and loading a save. A module entered for the
	 * first time starts without any. */
	std::shared_ptr<Aurora::GFF3File> areaLocals = _module->getAreaObjectSave(getAreaLocalsKey());
	clearLocals();
	if (areaLocals)
		loadLocals(areaLocals->getTopLevel());

	std::shared_ptr<Aurora::GFF3File> moduleLocals = _module->getAreaObjectSave(getModuleLocalsKey());
	_module->clearLocals();
	if (moduleLocals)
		_module->loadLocals(moduleLocals->getTopLevel());

	std::vector<Object *> destroyed;
	for (auto &o : _objects) {
		if (!o->isPersistent() || o->getPersistenceKey().empty())
			continue;

		std::shared_ptr<Aurora::GFF3File> state = _module->getAreaObjectSave(o->getPersistenceKey());
		if (!state)
			continue;

		if (state->getTopLevel().getBool("Destroyed", false)) {
			destroyed.push_back(o.get());
		} else {
			o->loadState(state->getTopLevel());
			notifyObjectMoved(*o); // It may have moved since the GIT placed it.
		}
	}

	// Objects a script destroyed on an earlier visit stay gone.
	for (Object *object : destroyed)
		removeObject(object);

	// The mines the party laid here on an earlier visit.
	std::shared_ptr<Aurora::GFF3File> mines = _module->getAreaObjectSave(getPlacedMinesKey());
	if (mines && mines->getTopLevel().hasField("Mines"))
		for (const Aurora::GFF3Struct *entry : mines->getTopLevel().getList("Mines"))
			if (entry)
				addMine(*entry);

	// Recreate creatures that scripts spawned here (CreateObject) on an earlier visit.
	std::shared_ptr<Aurora::GFF3File> spawned = _module->getAreaObjectSave(getSpawnedCreaturesKey());
	if (spawned && spawned->getTopLevel().hasField("Creatures")) {
		for (const Aurora::GFF3Struct *entry : spawned->getTopLevel().getList("Creatures")) {
			if (!entry)
				continue;

			const Common::UString templ = entry->getString("TemplateResRef");
			if (templ.empty())
				continue;

			try {
				Creature *creature = _module->createCreatureByTemplate(templ);
				if (!creature)
					continue;

				const Common::UString tag = entry->getString("Tag");
				if (!tag.empty())
					creature->setTag(tag);

				addCreature(creature);
				if (entry->hasField("State")) {
					creature->loadState(entry->getStruct("State"));
					notifyObjectMoved(*creature);
				}

				// Still one of an encounter's creatures (it won't re-arm while they live).
				const Common::UString encounterKey = entry->getString("Encounter");
				for (Encounter *encounter : _encounters)
					if (!encounterKey.empty() && encounter->getPersistenceKey() == encounterKey)
						encounter->adoptCreature(*creature);
			} catch (Common::Exception &e) {
				e.add("Failed to restore spawned creature \"%s\"", templ.c_str());
				printException(e, "WARNING: ");
			}
		}
	}
}

void Area::savePersistence() {
	{
		Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
		saveLocals(*writer.getTopLevel());
		_module->setAreaObjectSave(getAreaLocalsKey(), finishStateGFF(writer));
	}
	{
		Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
		_module->saveLocals(*writer.getTopLevel());
		_module->setAreaObjectSave(getModuleLocalsKey(), finishStateGFF(writer));
	}

	for (auto &object : _objects) {
		if (!object->isPersistent() || object->getPersistenceKey().empty())
			continue;

		Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
		object->saveState(*writer.getTopLevel());

		_module->setAreaObjectSave(object->getPersistenceKey(), finishStateGFF(writer));
	}

	// Living creatures that scripts spawned here, so they are still around
	// next visit (the GIT doesn't know about them).
	Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
	Aurora::GFF3WriterListPtr list = writer.getTopLevel()->addList("Creatures");
	for (Creature *creature : _creatures) {
		if (creature->isPersistent() || creature->isPC() || creature->isDead() || creature->isRosterSpawn() ||
		    _module->isObjectPartyMember(creature) || creature->getTemplateResRef().empty())
			continue;

		Aurora::GFF3WriterStructPtr entry = list->addStruct();
		entry->addResRef("TemplateResRef", creature->getTemplateResRef());
		entry->addExoString("Tag", creature->getTag());
		creature->saveState(*entry->addStruct("State"));

		if (const Encounter *encounter = findEncounterOwning(*creature))
			entry->addExoString("Encounter", encounter->getPersistenceKey());
	}

	_module->setAreaObjectSave(getSpawnedCreaturesKey(), finishStateGFF(writer));

	// Mines the party laid that are still armed.
	Aurora::GFF3Writer minesWriter(MKTAG('G', 'F', 'F', ' '));
	Aurora::GFF3WriterListPtr mines = minesWriter.getTopLevel()->addList("Mines");
	for (uint32_t id : _placedMines) {
		const Trigger *mine = findTrigger(id);
		if (!mine || !mine->isTrapActive())
			continue;

		float x, y, z;
		mine->getPosition(x, y, z);

		Aurora::GFF3WriterStructPtr entry = mines->addStruct();
		writeMineInstance(*entry, mine->getTag(), static_cast<uint32_t>(mine->getFaction()),
		                  mine->getScript(kScriptTrapTriggered), glm::vec3(x, y, z));
		mine->saveState(*entry);
	}

	_module->setAreaObjectSave(getPlacedMinesKey(), finishStateGFF(minesWriter));
}

Trigger *Area::addMine(const Aurora::GFF3Struct &instance) {
	std::unique_ptr<Trigger> trigger;
	try {
		trigger = std::make_unique<Trigger>(instance);
	} catch (Common::Exception &e) {
		e.add("Failed to lay a mine");
		printException(e, "WARNING: ");
		return nullptr;
	}

	// Armed, and known to the party (shows its model).
	trigger->loadState(instance);

	Trigger *mine = trigger.get();
	loadObject(std::move(trigger));
	_triggers.push_back(mine);
	_placedMines.push_back(mine->getID());

	return mine;
}

Trigger *Area::placeMine(int trapType, const glm::vec3 &position, Creature &setter) {
	Common::UString script;
	int detectModifier = 0, disarmModifier = 0;

	try {
		const Aurora::TwoDAFile &traps = TwoDAReg.get2DA("traps");
		if ((trapType < 0) || (static_cast<size_t>(trapType) >= traps.getRowCount()))
			return nullptr;

		const Aurora::TwoDARow &row = traps.getRow(trapType);
		script         = row.getString("trapscript");
		detectModifier = row.empty("detectdcmod") ? 0 : row.getInt("detectdcmod");
		disarmModifier = row.empty("disarmdcmod") ? 0 : row.getInt("disarmdcmod");
	} catch (...) {
		warning("Area::placeMine(): could not read traps.2da");
		return nullptr;
	}

	const int demolitions = setter.getSkillRank(kSkillDemolitions);

	Trap trap;
	trap.setTrapped(true);
	trap.setType(static_cast<uint8_t>(trapType));
	trap.setDetectDC(static_cast<uint8_t>(TrapRules::getSetMineDC(demolitions, detectModifier)));
	trap.setDisarmDC(static_cast<uint8_t>(TrapRules::getSetMineDC(demolitions, disarmModifier)));
	trap.setOneShot(true);
	trap.setFlagged(true); // The party knows where its own mines are.

	Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
	writeMineInstance(*writer.getTopLevel(), "PartyMine", static_cast<uint32_t>(setter.getFaction()), script, position);
	trap.saveState(*writer.getTopLevel());

	std::shared_ptr<Aurora::GFF3File> instance = finishStateGFF(writer);

	Trigger *mine = addMine(instance->getTopLevel());
	if (!mine)
		return nullptr;

	mine->getTrap().setCreatorID(setter.getID());

	debugC(Common::kDebugEngineLogic, 1, "\"%s\" laid mine %d at %.2f, %.2f (DC %d/%d)",
	       setter.getTag().c_str(), trapType, position.x, position.y,
	       (int)mine->getTrap().getDetectDC(), (int)mine->getTrap().getDisarmDC());

	return mine;
}

void Area::writePersistence(Aurora::GFF3WriterStruct &gff) const {
	Aurora::GFF3WriterListPtr list = gff.addList("AreaObjectList");
	for (const auto &object : _objects) {
		if (!object->isPersistent() || object->getPersistenceKey().empty())
			continue;

		Aurora::GFF3WriterStructPtr entry = list->addStruct();
		entry->addExoString("Key", object->getPersistenceKey());
		object->saveState(*entry);
	}
}

void Area::clear() {
	for (auto &object : _objects)
		_module->removeObject(*object);

	_objects.clear();
	_creatures.clear();
	_grassField.reset();
	GfxMan.resetFog();
	_rooms.clear();
	_triggers.clear();
	_placedMines.clear();
	_encounters.clear();
	_situatedObjects.clear();
	_staticWalkmeshes.clear();
	_pendingTriggerChecks.clear();
	_lastTrapDetected.clear();
	_heartbeats.clear();
}

const Common::UString &Area::getResRef() {
	return _resRef;
}

uint32_t Area::getMusicDayTrack() const {
	return _musicDayTrack;
}

uint32_t Area::getMusicNightTrack() const {
	return _musicNightTrack;
}

uint32_t Area::getMusicBattleTrack() const {
	return _musicBattleTrack;
}

void Area::setMusicDayTrack(uint32_t track) {
	_musicDayTrack = track;
	_musicDay      = TwoDAReg.get2DA("ambientmusic").getRow(track).getString("Resource");
}

void Area::setMusicNightTrack(uint32_t track) {
	_musicNightTrack = track;
	_musicNight      = TwoDAReg.get2DA("ambientmusic").getRow(track).getString("Resource");
}

void Area::setAmbientSoundDayTrack(uint32_t track) {
	_ambientDay = TwoDAReg.get2DA("ambientsound").getRow(track).getString("Resource");
}

void Area::setAmbientSoundNightTrack(uint32_t track) {
	_ambientNight = TwoDAReg.get2DA("ambientsound").getRow(track).getString("Resource");
}

void Area::setMusicBattleTrack(uint32_t track) {
	_musicBattleTrack = track;

	if (_musicBattleTrack != Aurora::kStrRefInvalid) {
		const Aurora::TwoDAFile &ambientMusic = TwoDAReg.get2DA("ambientmusic");

		// Normal battle music
		_musicBattle = ambientMusic.getRow(_musicBattleTrack).getString("Resource");

		// Battle stingers
		Common::UString stinger[3];
		stinger[0] = ambientMusic.getRow(_musicBattleTrack).getString("Stinger1");
		stinger[1] = ambientMusic.getRow(_musicBattleTrack).getString("Stinger2");
		stinger[2] = ambientMusic.getRow(_musicBattleTrack).getString("Stinger3");

		_musicBattleStinger.clear();
		for (int i = 0; i < 3; i++)
			if (!stinger[i].empty())
				_musicBattleStinger.push_back(stinger[i]);
	}
}

void Area::stopSound() {
	stopAmbientMusic();
	stopAmbientSound();
}

void Area::stopAmbientMusic() {
	SoundMan.stopChannel(_ambientMusic);
}

void Area::stopAmbientSound() {
	SoundMan.stopChannel(_ambientSound);
}

void Area::playAmbientMusic(Common::UString music) {
	stopAmbientMusic();

	// TODO: Area::playAmbientMusic(): Day/Night
	if (music.empty())
		music = _musicDay;

	if (music.empty())
		return;

	_ambientMusic = ::Engines::playSound(music, Sound::kSoundTypeMusic, true);
}

void Area::playBattleMusic() {
	if (_musicBattle.empty())
		return;

	stopAmbientMusic();

	if (!_musicBattleStinger.empty()) {
		const int index = RNG.getNext(0, static_cast<int>(_musicBattleStinger.size()));
		::Engines::playSound(_musicBattleStinger[static_cast<size_t>(index)], Sound::kSoundTypeMusic, false);
	}

	_ambientMusic = ::Engines::playSound(_musicBattle, Sound::kSoundTypeMusic, true);
}

void Area::playAmbientSound(Common::UString sound) {
	stopAmbientSound();

	// TODO: Area::playAmbientSound():  Day/Night
	if (sound.empty())
		sound = _ambientDay;

	if (sound.empty())
		return;

	_ambientSound = ::Engines::playSound(sound, Sound::kSoundTypeSFX, true, _ambientDayVol);
}

void Area::setAmbientSoundDayVolume(int volume) {
	const uint32_t clamped = CLIP<uint32_t>(volume, 0, 127);
	_ambientDayVol = 1.25f * (1.0f - (1.0f / powf(5.0f, clamped / 127.0f)));

	if (SoundMan.isValidChannel(_ambientSound))
		SoundMan.setChannelGain(_ambientSound, _ambientDayVol);
}

void Area::setAmbientSoundNightVolume(int volume) {
	const uint32_t clamped = CLIP<uint32_t>(volume, 0, 127);
	_ambientNightVol = 1.25f * (1.0f - (1.0f / powf(5.0f, clamped / 127.0f)));
}

int Area::getNorthAxis() {
	return _northAxis;
}

void Area::getMapPoint1(float &x, float &y) {
	x = _mapPt1X;
	y = _mapPt1Y;
}

void Area::getMapPoint2(float &x, float &y) {
	x = _mapPt2X;
	y = _mapPt2Y;
}

void Area::getWorldPoint1(float &x, float &y) {
	x = _worldPt1X;
	y = _worldPt1Y;
}

void Area::getWorldPoint2(float &x, float &y) {
	x = _worldPt2X;
	y = _worldPt2Y;
}

static void getMapExploredGridSize(int &cols, int &rows) {
	// KotOR minimap textures are 512x256; exploration tracks 32x32 cells (+1 row/col).
	static const int kCellSize = 32;
	static const int kMapWidth = 512;
	static const int kMapHeight = 256;
	cols = (kMapWidth / kCellSize) + 1;
	rows = (kMapHeight / kCellSize) + 1;
}

size_t Area::getDefaultMapExploredTileCount() {
	int cols = 0;
	int rows = 0;
	getMapExploredGridSize(cols, rows);
	return static_cast<size_t>(cols * rows);
}

bool Area::revealMapNear(float worldX, float worldY, int radiusTiles) {
	int cols = 0;
	int rows = 0;
	getMapExploredGridSize(cols, rows);
	const size_t tileCount = static_cast<size_t>(cols * rows);
	if (_mapExplored.size() != tileCount)
		_mapExplored.assign(tileCount, false);

	const float worldSpanX = _worldPt2X - _worldPt1X;
	const float worldSpanY = _worldPt2Y - _worldPt1Y;
	if (std::fabs(worldSpanX) < 0.0001f || std::fabs(worldSpanY) < 0.0001f)
		return false;

	float relX = 0.0f;
	float relY = 0.0f;
	switch (_northAxis) {
		case 0:
			relX = (worldX - _worldPt1X) * ((_mapPt1X - _mapPt2X) / worldSpanX) + _mapPt1X;
			relY = (worldY - _worldPt1Y) * ((_mapPt1Y - _mapPt2Y) / worldSpanY) + _mapPt1Y;
			break;

		case 3:
			relX = (worldY - _worldPt1Y) * ((_mapPt1X - _mapPt2X) / worldSpanY) + _mapPt1X;
			relY = (worldX - _worldPt1X) * ((_mapPt1Y - _mapPt2Y) / worldSpanX) + _mapPt1Y;
			break;

		default:
			return false;
	}

	const int col = std::clamp(static_cast<int>(relX * (cols - 1) + 0.5f), 0, cols - 1);
	const int row = std::clamp(static_cast<int>(relY * (rows - 1) + 0.5f), 0, rows - 1);

	bool changed = false;
	for (int dr = -radiusTiles; dr <= radiusTiles; ++dr) {
		for (int dc = -radiusTiles; dc <= radiusTiles; ++dc) {
			const int c = col + dc;
			const int r = row + dr;
			if (c < 0 || c >= cols || r < 0 || r >= rows)
				continue;

			const size_t index = static_cast<size_t>(r * cols + c);
			if (!_mapExplored[index]) {
				_mapExplored[index] = true;
				changed = true;
			}
		}
	}

	return changed;
}

void Area::exploreMapFully() {
	size_t count = _mapExplored.size();
	if (count == 0)
		count = getDefaultMapExploredTileCount();

	_mapExplored.assign(count, true);
}

void Area::show() {
	if (_visible)
		return;

	GfxMan.lockFrame();

	std::set<Common::UString> visibleRooms(getRoomsVisibleByPartyLeader());

	// Show rooms
	for (auto &r : _rooms) {
		if (visibleRooms.find(r->getResRef()) != visibleRooms.end())
			r->show();
	}

	// Show objects
	for (auto &object : _objects) {
		Door *door = ObjectContainer::toDoor(object.get());
		if (door) {
			door->show();
			continue;
		}

		const Room *room = object->getRoom();
		if (room && room->isVisible())
			object->show();
	}

	// Show walkmesh
	_pathfinding->showWalkmesh(!_walkmeshInvisible);
	_localPathfinding->showWalkmesh(!_walkmeshInvisible);

	if (_grassField)
		_grassField->show();

	if (_fogEnabled)
		GfxMan.setFog(true, _fogNear, _fogFar, _fogColor[0], _fogColor[1], _fogColor[2]);
	else
		GfxMan.resetFog();

	// Collect dynamic room MDL lights (Endar Spire, Taris, Dantooine, Tatooine, Ebon Hawk, etc.).
	// Retail KotOR room lights use dynamicFlag (1 or 2) with affectDynamicFlag == 0.
	std::vector<Graphics::GraphicsManager::WorldPointLight> roomPointLights;
	float keyLightR = 0.0f, keyLightG = 0.0f, keyLightB = 0.0f;
	float keyDirX = 0.0f, keyDirY = 0.0f, keyDirZ = 0.0f;
	float keyWeightSum = 0.0f;
	for (const auto &room : _rooms) {
		Graphics::Aurora::Model *roomModel = room ? room->getModel() : nullptr;
		if (!roomModel)
			continue;
		float rx = 0.0f, ry = 0.0f, rz = 0.0f;
		roomModel->getPosition(rx, ry, rz);
		for (Graphics::Aurora::ModelNode *node : roomModel->getNodes()) {
			const Graphics::Aurora::ModelNode::Light *light = node ? node->getLight() : nullptr;
			if (!light || (!light->dynamic && !light->affectDynamic) || light->ambientOnly || light->radius < 1.0f)
				continue;
			const float mult = std::clamp(light->multiplier, 0.0f, 2.0f);
			const float lr = std::clamp(light->color[0] * mult, 0.0f, 1.0f);
			const float lg = std::clamp(light->color[1] * mult, 0.0f, 1.0f);
			const float lb = std::clamp(light->color[2] * mult, 0.0f, 1.0f);
			const float lum = lr + lg + lb;
			if (lum < 0.05f)
				continue;

			float lx = 0.0f, ly = 0.0f, lz = 0.0f;
			node->getAbsolutePosition(lx, ly, lz);
			const float wx = rx + lx;
			const float wy = ry + ly;
			const float wz = rz + lz;

			// Huge-radius lights (Dantooine sun, Tatooine twin suns, Taris sun, Ebon Hawk overhead key)
			// blend into the module's world-space directional key light.
			if (light->radius >= 50.0f) {
				const float dirLen = std::sqrt(wx * wx + wy * wy + wz * wz);
				const float w = lum * std::min(light->radius / 200.0f, 4.0f);
				keyLightR += lr * w;
				keyLightG += lg * w;
				keyLightB += lb * w;
				if (dirLen > 1.0f) {
					keyDirX += (wx / dirLen) * w;
					keyDirY += (wy / dirLen) * w;
					keyDirZ += (std::max(wz, 15.0f) / dirLen) * w;
				}
				keyWeightSum += w;
				continue;
			}

			Graphics::GraphicsManager::WorldPointLight pl;
			pl.x = wx;
			pl.y = wy;
			pl.z = wz;
			pl.r = lr * 0.55f;
			pl.g = lg * 0.55f;
			pl.b = lb * 0.55f;
			pl.radius = light->radius;
			roomPointLights.push_back(pl);
		}
	}

	// Configure directional + ambient lighting for unlightmapped dynamic objects (creatures, doors, placeables).
	float ambR = 0.50f, ambG = 0.50f, ambB = 0.52f;
	float diffR = 0.55f, diffG = 0.55f, diffB = 0.54f;
	const bool hasKeyLight = (keyWeightSum > 0.001f);
	if (hasKeyLight) {
		keyLightR /= keyWeightSum;
		keyLightG /= keyWeightSum;
		keyLightB /= keyWeightSum;
	}
	if (_are) {
		const uint32_t dynAmb = _are->getTopLevel().getUint("DynAmbientColor", 0);
		if (dynAmb != 0) {
			// Retail .are color is 0x00BBGGRR. Use a chroma-preserving lift so saturated
			// worlds (Manaan Underwater, Korriban Tombs, Kashyyyk Shadowlands, Star Forge)
			// keep their color mood while remaining clearly legible.
			const float rawR = static_cast<float>( dynAmb        & 0xFF) / 255.0f;
			const float rawG = static_cast<float>((dynAmb >>  8) & 0xFF) / 255.0f;
			const float rawB = static_cast<float>((dynAmb >> 16) & 0xFF) / 255.0f;
			ambR = std::clamp(rawR * 1.20f + 0.14f, 0.18f, 0.82f);
			ambG = std::clamp(rawG * 1.20f + 0.14f, 0.18f, 0.82f);
			ambB = std::clamp(rawB * 1.20f + 0.14f, 0.18f, 0.82f);
			const float avgAmb = (ambR + ambG + ambB) / 3.0f;
			if (avgAmb > 0.001f && avgAmb < 0.26f) {
				const float scale = 0.26f / avgAmb;
				ambR = std::min(ambR * scale, 0.82f);
				ambG = std::min(ambG * scale, 0.82f);
				ambB = std::min(ambB * scale, 0.82f);
			}

			// When SunDiffuseColor is 0 (virtually all KotOR modules), use the blended
			// room MDL key light color if present, else a soft lift of DynAmbientColor.
			if (hasKeyLight) {
				diffR = std::clamp(keyLightR * 0.75f + 0.12f, 0.30f, 0.90f);
				diffG = std::clamp(keyLightG * 0.75f + 0.12f, 0.30f, 0.90f);
				diffB = std::clamp(keyLightB * 0.75f + 0.12f, 0.30f, 0.90f);
			} else {
				diffR = std::clamp(rawR * 0.65f + 0.30f, 0.32f, 0.80f);
				diffG = std::clamp(rawG * 0.65f + 0.30f, 0.32f, 0.80f);
				diffB = std::clamp(rawB * 0.65f + 0.30f, 0.32f, 0.80f);
			}
		} else {
			// Modules with DynAmbientColor == 0 (Leviathan Detention/Command, Star Forge
			// Viewing Platform, Taris Vulkar Lower): keep a moody dark ambient floor so
			// local room MDL lights stand out dramatically.
			if (!roomPointLights.empty() || hasKeyLight) {
				ambR = _fogEnabled ? std::clamp(_fogColor[0] * 0.50f + 0.26f, 0.26f, 0.48f) : 0.30f;
				ambG = _fogEnabled ? std::clamp(_fogColor[1] * 0.50f + 0.26f, 0.26f, 0.48f) : 0.30f;
				ambB = _fogEnabled ? std::clamp(_fogColor[2] * 0.50f + 0.26f, 0.26f, 0.48f) : 0.33f;
			}
			if (hasKeyLight) {
				diffR = std::clamp(keyLightR * 0.75f + 0.12f, 0.30f, 0.90f);
				diffG = std::clamp(keyLightG * 0.75f + 0.12f, 0.30f, 0.90f);
				diffB = std::clamp(keyLightB * 0.75f + 0.12f, 0.30f, 0.90f);
			}
		}
		const uint32_t sunDiff = _are->getTopLevel().getUint("SunDiffuseColor", 0);
		if (sunDiff != 0) {
			diffR = std::clamp((static_cast<float>( sunDiff        & 0xFF) / 255.0f) * 0.75f + 0.25f, 0.35f, 0.85f);
			diffG = std::clamp((static_cast<float>((sunDiff >>  8) & 0xFF) / 255.0f) * 0.75f + 0.25f, 0.35f, 0.85f);
			diffB = std::clamp((static_cast<float>((sunDiff >> 16) & 0xFF) / 255.0f) * 0.75f + 0.25f, 0.35f, 0.85f);
		}
	}
	GfxMan.setWorldLighting(true, ambR, ambG, ambB, diffR, diffG, diffB);
	if (hasKeyLight && (keyDirX * keyDirX + keyDirY * keyDirY + keyDirZ * keyDirZ) > 0.0001f)
		GfxMan.setWorldLightDirection(keyDirX, keyDirY, keyDirZ);
	else
		GfxMan.setWorldLightDirection(0.35f, 0.45f, 0.82f);
	GfxMan.setWorldPointLights(roomPointLights);

	// Blend outdoor grass tint with the room's sun key light (e.g. Dantooine's golden plains).
	if (_grassField && hasKeyLight) {
		const float gr = std::clamp(ambR * 0.40f + keyLightR * 0.70f, 0.20f, 1.0f);
		const float gg = std::clamp(ambG * 0.40f + keyLightG * 0.70f, 0.20f, 1.0f);
		const float gb = std::clamp(ambB * 0.40f + keyLightB * 0.70f, 0.20f, 1.0f);
		static_cast<AreaGrass *>(_grassField.get())->setTint(gr, gg, gb);
	}

	GfxMan.unlockFrame();

	// Play music and sound
	playAmbientSound();
	playAmbientMusic();

	_visible = true;
}

void Area::hide() {
	if (!_visible)
		return;

	removeFocus();

	stopSound();

	_worldVisualEffects->clear();

	GfxMan.lockFrame();

	// Hide objects
	for (auto &object : _objects)
		object->hide();

	// Hide rooms
	for (auto &room : _rooms)
		room->hide();

	// Hide walkmesh
	_pathfinding->showWalkmesh(false);
	_localPathfinding->showWalkmesh(false);

	if (_grassField)
		_grassField->hide();

	GfxMan.resetFog();
	GfxMan.resetWorldLighting();

	GfxMan.unlockFrame();

	_visible = false;
}

void Area::loadLYT() {
	try {
		std::unique_ptr<Common::SeekableReadStream> lyt(ResMan.getResource(_resRef, Aurora::kFileTypeLYT));
		if (!lyt)
			throw Common::Exception("No such LYT");

		_lyt.load(*lyt);

	} catch (Common::Exception &e) {
		e.add("Failed loading LYT \"%s\"", _resRef.c_str());
		throw;
	}
}

void Area::loadVIS() {
	try {
		std::unique_ptr<Common::SeekableReadStream> vis(ResMan.getResource(_resRef, Aurora::kFileTypeVIS));
		if (!vis)
			throw Common::Exception("No such VIS");

		_vis.load(*vis);

	} catch (Common::Exception &e) {
		e.add("Failed loading VIS \"%s\"", _resRef.c_str());
		throw;
	}
}

void Area::loadARE(const Aurora::GFF3Struct &are) {
	// Tag
	_tag = are.getString("Tag");

	// Name
	_name = are.getString("Name");

	// Minimap data
	const Aurora::GFF3Struct &map = are.getStruct("Map");
	_mapPt1X = map.getDouble("MapPt1X");
	_mapPt1Y = map.getDouble("MapPt1Y");
	_mapPt2X = map.getDouble("MapPt2X");
	_mapPt2Y = map.getDouble("MapPt2Y");
	_worldPt1X = map.getDouble("WorldPt1X");
	_worldPt1Y = map.getDouble("WorldPt1Y");
	_worldPt2X = map.getDouble("WorldPt2X");
	_worldPt2Y = map.getDouble("WorldPt2Y");
	_northAxis = map.getSint("NorthAxis");

	// Can't leave the area (by the map's travel option) until scripts allow it.
	_unescapable = are.getBool("Unescapable", false);

	// Camera style
	loadCameraStyle(are.getUint("CameraStyle"));

	// Atmospheric distance fog (Odyssey GFF3 SunFogColor is 0x00BBGGRR)
	_fogEnabled = are.getBool("SunFogOn", false);
	_fogNear    = static_cast<float>(are.getDouble("SunFogNear", 25.0));
	_fogFar     = static_cast<float>(are.getDouble("SunFogFar", 500.0));
	const uint32_t fogHex = are.getUint("SunFogColor", 0);
	_fogColor[0] = static_cast<float>((fogHex      ) & 0xFF) / 255.0f;
	_fogColor[1] = static_cast<float>((fogHex >>  8) & 0xFF) / 255.0f;
	_fogColor[2] = static_cast<float>((fogHex >> 16) & 0xFF) / 255.0f;

	// Procedural grass settings
	_grassTexName  = are.getString("Grass_TexName");
	_grassDensity  = static_cast<float>(are.getDouble("Grass_Density", 0.0));
	_grassQuadSize = static_cast<float>(are.getDouble("Grass_QuadSize", 0.0));
	_grassProb[0]  = static_cast<float>(are.getDouble("Grass_Prob_UL", 0.25));
	_grassProb[1]  = static_cast<float>(are.getDouble("Grass_Prob_UR", 0.25));
	_grassProb[2]  = static_cast<float>(are.getDouble("Grass_Prob_LL", 0.25));
	_grassProb[3]  = static_cast<float>(are.getDouble("Grass_Prob_LR", 0.25));
	buildGrassField();

	// Scripts
	readScripts(are);
}

void Area::buildGrassField() {
	_grassField.reset();
	if (_grassTexName.empty() || _grassDensity <= 0.0f || _grassQuadSize <= 0.0f || !_pathfinding)
		return;

	// Collect surface material IDs flagged with Grass == 1 in surfacemat.2da.
	std::set<uint32_t> grassSurfaces;
	try {
		const Aurora::TwoDAFile &sm = TwoDAReg.get2DA("surfacemat");
		for (size_t i = 0; i < sm.getRowCount(); ++i) {
			if (sm.getRow(i).getInt("grass") != 0)
				grassSurfaces.insert(static_cast<uint32_t>(i));
		}
	} catch (...) {
	}
	if (grassSurfaces.empty())
		grassSurfaces.insert(9); // Retail KotOR I Grass surface ID.

	const float probSum = MAX(_grassProb[0] + _grassProb[1] + _grassProb[2] + _grassProb[3], 0.001f);
	const float pUL = _grassProb[0] / probSum;
	const float pUR = pUL + _grassProb[1] / probSum;
	const float pLL = pUR + _grassProb[2] / probSum;

	std::vector<AreaGrass::Tuft> tufts;
	static const size_t kMaxTufts = 16000;
	const uint32_t faceCount = _pathfinding->getFacesCount();
	uint32_t seed = 0x5A17D29BU;
	auto nextRand = [&seed]() -> float {
		seed = seed * 1664525U + 1013904223U;
		return static_cast<float>((seed >> 8) & 0xFFFFU) / 65535.0f;
	};

	std::vector<glm::vec3> verts;
	for (uint32_t f = 0; f < faceCount && tufts.size() < kMaxTufts; ++f) {
		if (grassSurfaces.find(_pathfinding->getFaceProperty(f)) == grassSurfaces.end())
			continue;

		verts.clear();
		_pathfinding->getFaceVertices(f, verts, false);
		if (verts.size() < 3)
			continue;

		const glm::vec3 &v0 = verts[0];
		const glm::vec3 &v1 = verts[1];
		const glm::vec3 &v2 = verts[2];
		const float area = 0.5f * glm::length(glm::cross(v1 - v0, v2 - v0));
		if (area < 0.05f)
			continue;

		const int count = CLIP<int>(static_cast<int>(area * _grassDensity * 0.22f), 1, 24);
		for (int i = 0; i < count && tufts.size() < kMaxTufts; ++i) {
			float r1 = std::sqrt(nextRand());
			float r2 = nextRand();
			const float a = 1.0f - r1;
			const float b = r1 * (1.0f - r2);
			const float c = r1 * r2;

			AreaGrass::Tuft tuft;
			tuft.x = a * v0.x + b * v1.x + c * v2.x;
			tuft.y = a * v0.y + b * v1.y + c * v2.y;
			tuft.z = a * v0.z + b * v1.z + c * v2.z;
			tuft.size = _grassQuadSize * (0.8f + 0.4f * nextRand());

			const float angle = nextRand() * 6.2831853f;
			tuft.cosA = std::cos(angle);
			tuft.sinA = std::sin(angle);
			tuft.phase = tuft.x * 0.35f + tuft.y * 0.25f + nextRand() * 1.5f;

			const float q = nextRand();
			if (q < pUL) {
				tuft.u0 = 0.0f; tuft.v0 = 0.5f; tuft.u1 = 0.5f; tuft.v1 = 1.0f;
			} else if (q < pUR) {
				tuft.u0 = 0.5f; tuft.v0 = 0.5f; tuft.u1 = 1.0f; tuft.v1 = 1.0f;
			} else if (q < pLL) {
				tuft.u0 = 0.0f; tuft.v0 = 0.0f; tuft.u1 = 0.5f; tuft.v1 = 0.5f;
			} else {
				tuft.u0 = 0.5f; tuft.v0 = 0.0f; tuft.u1 = 1.0f; tuft.v1 = 0.5f;
			}
			tufts.push_back(tuft);
		}
	}

	if (!tufts.empty()) {
		float gr = 1.0f, gg = 1.0f, gb = 1.0f;
		if (_are) {
			const uint32_t amb = _are->getTopLevel().getUint("DynAmbientColor", 0);
			if (amb != 0) {
				// Odyssey GFF3 color is 0x00BBGGRR; scale so daylight areas stay bright while dark underwater kelp dims naturally.
				gr = std::clamp((static_cast<float>( amb        & 0xFF) / 255.0f) * 2.2f, 0.15f, 1.0f);
				gg = std::clamp((static_cast<float>((amb >>  8) & 0xFF) / 255.0f) * 2.2f, 0.15f, 1.0f);
				gb = std::clamp((static_cast<float>((amb >> 16) & 0xFF) / 255.0f) * 2.2f, 0.15f, 1.0f);
			}
		}
		_grassField = std::make_unique<AreaGrass>(_grassTexName, std::move(tufts), gr, gg, gb);
	}
}

void Area::loadCameraStyle(uint32_t id) {
	const Aurora::TwoDAFile &tda = TwoDAReg.get2DA("camerastyle");
	const Aurora::TwoDARow &row = tda.getRow(id);
	_cameraStyle.distance = row.getFloat("distance");
	_cameraStyle.pitch = row.getFloat("pitch");
	_cameraStyle.height = row.getFloat("height");
	_cameraStyle.viewAngle = row.getFloat("viewangle");
	if (_cameraStyle.viewAngle <= 1.0f)
		_cameraStyle.viewAngle = 55.0f;

	const float speed = row.getFloat("speed");
	_cameraStyle.speed = (speed > 0.0f) ? speed : 20.0f;
	const float rotation = row.getFloat("rotation");
	_cameraStyle.rotation = (rotation > 0.0f) ? rotation : 180.0f;

	const float flTilt = row.getFloat("fl_tiltspeed");
	_cameraStyle.flTiltSpeed = (flTilt > 0.0f) ? flTilt : 12.0f;
	const float flRot = row.getFloat("fl_rotatespeed");
	_cameraStyle.flRotateSpeed = (flRot > 0.0f) ? flRot : 25.0f;
	const float flUp = row.getFloat("fl_lookup");
	_cameraStyle.flLookUp = (flUp > 0.0f) ? flUp : 30.0f;
	const float flDown = row.getFloat("fl_lookdown");
	_cameraStyle.flLookDown = (flDown > 0.0f) ? flDown : 30.0f;
}

void Area::loadGIT(const Aurora::GFF3Struct &git) {
	if (git.hasField("AreaProperties"))
		loadProperties(git.getStruct("AreaProperties"));

	if (git.hasField("WaypointList"))
		loadWaypoints(git.getList("WaypointList"));

	if (git.hasField("Placeable List"))
		loadPlaceables(git.getList("Placeable List"));

	if (git.hasField("Door List"))
		loadDoors(git.getList("Door List"));

	if (git.hasField("Creature List"))
		loadCreatures(git.getList("Creature List"));

	if (git.hasField("SoundList"))
		loadSounds(git.getList("SoundList"));

	if (git.hasField("TriggerList"))
		loadTriggers(git.getList("TriggerList"));

	if (git.hasField("StoreList"))
		loadStores(git.getList("StoreList"));

	// Retail KotOR GIT files name this field "CameraList" (no space).
	if (git.hasField("CameraList"))
		loadCameras(git.getList("CameraList"));
	else if (git.hasField("Camera List"))
		loadCameras(git.getList("Camera List"));

	// Ground items placed directly in the GIT (e.g. danm14ae, liv_m99aa).
	if (git.hasField("List")) {
		for (const auto &entry : git.getList("List")) {
			if (!entry)
				continue;
			const Common::UString resRef = entry->getString("TemplateResRef");
			if (resRef.empty())
				continue;
			const float x = static_cast<float>(entry->getDouble("XPosition", 0.0));
			const float y = static_cast<float>(entry->getDouble("YPosition", 0.0));
			const float z = static_cast<float>(entry->getDouble("ZPosition", 0.0));
			spawnDroppedItem(resRef, x, y, z);
		}
	}

	// Last, so the save-state keys of all other objects stay what they were.
	if (git.hasField("Encounter List"))
		loadEncounters(git.getList("Encounter List"));
}

void Area::loadCameras(const Aurora::GFF3List &list) {
	for (auto &c : list) {
		if (!c) continue;
		Camera camera;
		camera.id = c->getUint("CameraID");
		camera.fieldOfView = c->getDouble("FieldOfView", 55.0);
		camera.pitch = c->getDouble("Pitch", 90.0);
		camera.height = c->getDouble("Height", 0.0);

		c->getVector("Position", camera.position[0], camera.position[1], camera.position[2]);
		c->getOrientation("Orientation", camera.orientation[0], camera.orientation[1], camera.orientation[2], camera.orientation[3]);
		
		_cameras.push_back(camera);
	}
}

const Area::Camera *Area::getCamera(uint32_t id) const {
	for (auto &c : _cameras) {
		if (c.id == id)
			return &c;
	}
	return nullptr;
}

void Area::loadProperties(const Aurora::GFF3Struct &props) {
	// Ambient sound

	const Aurora::TwoDAFile &ambientSound = TwoDAReg.get2DA("ambientsound");

	uint32_t ambientDay   = props.getUint("AmbientSndDay"  , Aurora::kStrRefInvalid);
	uint32_t ambientNight = props.getUint("AmbientSndNight", Aurora::kStrRefInvalid);

	_ambientDay   = ambientSound.getRow(ambientDay  ).getString("Resource");
	_ambientNight = ambientSound.getRow(ambientNight).getString("Resource");

	uint32_t ambientDayVol   = CLIP<uint32_t>(props.getUint("AmbientSndDayVol"  , 127), 0, 127);
	uint32_t ambientNightVol = CLIP<uint32_t>(props.getUint("AmbientSndNightVol", 127), 0, 127);

	_ambientDayVol   = 1.25f * (1.0f - (1.0f / powf(5.0f, ambientDayVol   / 127.0f)));
	_ambientNightVol = 1.25f * (1.0f - (1.0f / powf(5.0f, ambientNightVol / 127.0f)));

	// TODO: PresetInstance0 - PresetInstance7


	// Ambient music

	setMusicDayTrack  (props.getUint("MusicDay"   , Aurora::kStrRefInvalid));
	setMusicNightTrack(props.getUint("MusicNight" , Aurora::kStrRefInvalid));

	// Battle music

	setMusicBattleTrack(props.getUint("MusicBattle", Aurora::kStrRefInvalid));
}

bool Area::playRoomAnimation(const Common::UString &room, const Common::UString &anim) {
	for (const auto &r : _rooms)
		if (r->getResRef().equalsIgnoreCase(room))
			return r->playAnimation(anim);

	return false;
}

void Area::loadRooms() {
	const Aurora::LYTFile::RoomArray &rooms = _lyt.getRooms();
	for (Aurora::LYTFile::RoomArray::const_iterator r = rooms.begin(); r != rooms.end(); ++r) {
		_rooms.emplace_back(std::make_unique<Room>(r->model, r->x, r->y, r->z));
		_pathfinding->addRoom(_rooms.back().get());
	}

	_pathfinding->connectRooms();
}

void Area::loadObject(std::unique_ptr<Object> &&object) {
	_objects.push_back(std::move(object));
	_module->addObject(*_objects.back());

	if (!_objects.back()->isStatic())
		addToObjectMap(_objects.back().get());

	// Creatures, placeables, doors and triggers get an OnHeartbeat every round.
	// (Encounters run their own.)
	switch (_objects.back()->getType()) {
		case kObjectTypeCreature:
		case kObjectTypePlaceable:
		case kObjectTypeDoor:
		case kObjectTypeTrigger:
			_heartbeats.add(_objects.back()->getID(), EventMan.getTimestamp());
			break;
		default:
			break;
	}

	notifyObjectMoved(*_objects.back());

	// Objects added after the area went visible (scripts spawning things)
	// would otherwise stay hidden until the leader changes rooms.
	if (_visible) {
		Object &added = *_objects.back();
		const Room *room = added.getRoom();
		if (ObjectContainer::toDoor(&added) || (room && room->isVisible()))
			added.show();
	}
}

Placeable *Area::spawnPlaceable(const Common::UString &templateResRef, float x, float y, float z, float facing) {
	// Build a minimal GIT-style instance for the blueprint.
	Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
	Aurora::GFF3WriterStructPtr instance = writer.getTopLevel();
	instance->addResRef("TemplateResRef", templateResRef);
	instance->addFloat("X", x);
	instance->addFloat("Y", y);
	instance->addFloat("Z", z);
	instance->addFloat("Bearing", Common::deg2rad(facing));

	try {
		std::shared_ptr<Aurora::GFF3File> gff = finishStateGFF(writer);

		loadObject(std::make_unique<Placeable>(gff->getTopLevel()));

		Placeable *placeable = static_cast<Placeable *>(_objects.back().get());
		_situatedObjects.push_back(placeable);

		ObjectWalkmesh *walkmesh = new ObjectWalkmesh(placeable);
		_localPathfinding->addStaticObjects(walkmesh);
		_staticWalkmeshes[placeable] = walkmesh;

		return placeable;
	} catch (Common::Exception &e) {
		e.add("Failed to spawn placeable \"%s\"", templateResRef.c_str());
		printException(e, "WARNING: ");
	}

	return nullptr;
}

void Area::loadWaypoints(const Aurora::GFF3List &list) {
	for (auto &waypoint : list)
		if (waypoint)
			loadObject(std::make_unique<Waypoint>(*waypoint));
}

void Area::loadPlaceables(const Aurora::GFF3List &list) {
	for (auto &placeable : list) {
		if (placeable) {
			loadObject(std::make_unique<Placeable>(*placeable));

			Placeable *obj = static_cast<Placeable *>(_objects.back().get());
			obj->setPersistent(true);
			_situatedObjects.push_back(obj);

			ObjectWalkmesh *walkmesh = new ObjectWalkmesh(obj);
			_localPathfinding->addStaticObjects(walkmesh);
			_staticWalkmeshes[obj] = walkmesh;
		}
	}
}

void Area::loadStores(const Aurora::GFF3List &list) {
	for (auto &store : list) {
		if (store) {
			loadObject(std::make_unique<Store>(*store));

			Store *obj = static_cast<Store *>(_objects.back().get());
			obj->setPersistent(true);
		}
	}
}

Store *Area::spawnStore(const Common::UString &templateResRef, float x, float y, float z) {
	std::unique_ptr<Store> store = std::make_unique<Store>(templateResRef);
	store->setPosition(x, y, z);
	Store *ptr = store.get();
	loadObject(std::move(store));
	return ptr;
}

void Area::loadDoors(const Aurora::GFF3List &list) {
	for (auto &door : list) {
		if (door) {
			loadObject(std::make_unique<Door>(*_module, *door));

			Door *obj = static_cast<Door *>(_objects.back().get());
			obj->setPersistent(true);
			_situatedObjects.push_back(obj);

			DoorWalkmesh *walkmesh = new DoorWalkmesh(obj);
			_localPathfinding->addStaticObjects(walkmesh);
			_staticWalkmeshes[obj] = walkmesh;
		}
	}
}

void Area::loadCreatures(const Aurora::GFF3List &list) {
	for (auto &creature : list) {
		if (creature) {
			Creature *obj = _module->createCreature(*creature);
			addCreature(obj);
			obj->setPersistent(true);
		}
	}
}

void Area::loadTriggers(const Aurora::GFF3List &list) {
	for (auto &trigger : list) {
		if (trigger) {
			loadObject(std::make_unique<Trigger>(*trigger));

			Trigger *obj = static_cast<Trigger *>(_objects.back().get());
			// Scripts keep state on triggers (fire-once flags), and mines get disarmed.
			obj->setPersistent(true);
			_triggers.push_back(obj);
		}
	}
}

void Area::loadEncounters(const Aurora::GFF3List &list) {
	for (auto &encounter : list) {
		if (encounter) {
			loadObject(std::make_unique<Encounter>(*encounter));

			Encounter *obj = static_cast<Encounter *>(_objects.back().get());
			obj->setPersistent(true);
			_encounters.push_back(obj);
		}
	}
}

void Area::updateEncounters() {
	// Encounter scripts may destroy encounters (deferred), never mid-loop.
	for (size_t i = 0; i < _encounters.size(); ++i)
		_encounters[i]->update(*this, *_module);
}

Encounter *Area::findEncounterOwning(const Object &creature) const {
	for (Encounter *encounter : _encounters)
		if (encounter->ownsCreature(creature))
			return encounter;

	return nullptr;
}

void Area::loadSounds(const Aurora::GFF3List &list) {
	for (auto &soundObject : list)
		if (soundObject)
			loadObject(std::make_unique<SoundObject>(*soundObject));
}

void Area::addEvent(const Events::Event &event) {
	_eventQueue.push_back(event);
}

void Area::processEventQueue() {
	bool hasMove = false;
	for (std::list<Events::Event>::const_iterator e = _eventQueue.begin();
	     e != _eventQueue.end(); ++e) {

		if        (e->type == Events::kEventMouseMove) { // Moving the mouse
			hasMove = true;
		} else if (e->type == Events::kEventMouseUp) { // Clicking
			if (e->button.button == SDL_BUTTON_LMASK) {
				checkActive(e->button.x, e->button.y);
				click(e->button.x, e->button.y);
			}
		} else if (e->type == Events::kEventKeyDown) { // Holding down Left Shift
			if (e->key.keysym.sym == SDLK_LSHIFT)
				highlightAll(true);
		} else if (e->type == Events::kEventKeyUp) {   // Releasing Left Shift
			if (e->key.keysym.sym == SDLK_LSHIFT)
				highlightAll(false);
		}
	}

	_eventQueue.clear();

	if (hasMove)
		checkActive();
}

Object *Area::getObjectAt(int x, int y) {
	const Graphics::Renderable *obj = GfxMan.getObjectAt(x, y);
	if (!obj)
		return 0;

	ObjectMap::iterator o = _objectMap.find(obj->getID());
	if (o == _objectMap.end())
		return 0;

	return o->second;
}

void Area::setActive(Object *object) {
	if (object == _activeObject)
		return;

	if (_activeObject)
		_activeObject->leave();

	_module->leaveObject(_activeObject);

	_activeObject = object;

	if (_activeObject)
		_activeObject->enter();

	_module->enterObject(_activeObject);
}

void Area::checkActive(int x, int y) {
	if (_highlightAll)
		return;

	std::lock_guard<std::recursive_mutex> lock(_mutex);

	if ((x < 0) || (y < 0))
		CursorMan.getPosition(x, y);

	setActive(getObjectAt(x, y));
}

void Area::click(int x, int y) {
	std::lock_guard<std::recursive_mutex> lock(_mutex);

	Object *o = getObjectAt(x, y);
	if (!o)
		return;

	_module->clickObject(o);
}

void Area::highlightAll(bool enabled) {
	if (_highlightAll == enabled)
		return;

	_highlightAll = enabled;

	for (ObjectMap::iterator o = _objectMap.begin(); o != _objectMap.end(); ++o)
		if (o->second->isClickable())
			o->second->highlight(enabled);
}

void Area::removeFocus() {
	if (_activeObject)
		_activeObject->leave();

	_activeObject = 0;
}

void Area::notifyCameraMoved() {
	if (!_module->isConversationActive())
		checkActive();
}

float Area::evaluateElevation(float x, float y) {
	return _pathfinding->getHeight(x, y, true);
}

bool Area::getGroundPointAtScreen(int screenX, int screenY, float &outX, float &outY, float &outZ) {
	float x1, y1, z1, x2, y2, z2;
	if (!GfxMan.unproject(screenX, screenY, x1, y1, z1, x2, y2, z2))
		return false;

	glm::vec3 intersect;
	if (rayTest(glm::vec3(x1, y1, z1), glm::vec3(x2, y2, z2), intersect)) {
		outX = intersect.x;
		outY = intersect.y;
		outZ = intersect.z;
		return true;
	}

	float refZ = 0.0f;
	if (Creature *leader = _module->getPartyLeader())
		leader->getPosition(outX, outY, refZ);
	else
		refZ = z1;

	const float dz = z2 - z1;
	if (std::fabs(dz) < 0.0001f)
		return false;

	const float t = (refZ - z1) / dz;
	if (t < 0.0f || t > 1.0f)
		return false;

	outX = x1 + t * (x2 - x1);
	outY = y1 + t * (y2 - y1);
	const float elevation = evaluateElevation(outX, outY);
	if (elevation == FLT_MIN)
		return false;

	outZ = elevation;
	return true;
}

bool Area::walkable(const glm::vec3 &orig, const glm::vec3 &dest) const {
	std::vector<glm::vec3> path;
	path.push_back(orig);
	path.push_back(dest);
	_localPathfinding->buildWalkmeshAround(path, 0.1f);
	_localPathfinding->showWalkmesh(!_walkmeshInvisible);

	return _localPathfinding->walkable(dest);
}

bool Area::findPath(const glm::vec2 &from, const glm::vec2 &to, std::vector<glm::vec2> &waypoints) {
	waypoints.clear();

	if ((evaluateElevation(from.x, from.y) == FLT_MIN) || (evaluateElevation(to.x, to.y) == FLT_MIN))
		return false;

	std::vector<glm::vec3> route;
	try {
		std::vector<uint32_t> faces;
		if (!_pathfinding->findPath(from.x, from.y, to.x, to.y, faces, 0.0f, 4000) || faces.empty())
			return false;

		_pathfinding->smoothPath(from.x, from.y, to.x, to.y, faces, route);
	} catch (...) {
		return false;
	}

	// The route starts where we stand; keep what comes after.
	for (size_t i = 1; i < route.size(); i++)
		waypoints.push_back(glm::vec2(route[i].x, route[i].y));

	if (waypoints.empty() || (glm::length(waypoints.back() - to) > 0.01f))
		waypoints.push_back(to);

	waypoints.insert(waypoints.begin(), from);
	pushPathOffCorners(waypoints, 0.5f, [this](const glm::vec2 &p) {
		return evaluateElevation(p.x, p.y) != FLT_MIN;
	});
	waypoints.erase(waypoints.begin());

	return true;
}

void Area::toggleWalkmesh() {
	_walkmeshInvisible = !_walkmeshInvisible;
	_pathfinding->showWalkmesh(!_walkmeshInvisible);
	_localPathfinding->showWalkmesh(!_walkmeshInvisible);
}

bool Area::rayTest(const glm::vec3 &orig, const glm::vec3 &dest, glm::vec3 &intersect) const {
	return _localPathfinding->findIntersection(orig, dest, intersect);
}

void Area::toggleTriggers() {
	_triggersVisible = !_triggersVisible;
	for (std::vector<Trigger *>::const_iterator it = _triggers.begin();
			it != _triggers.end();
			++it) {
		(*it)->setVisible(_triggersVisible);
	}

	for (Encounter *encounter : _encounters)
		encounter->setVisible(_triggersVisible);
}

const std::vector<Trigger *> &Area::getTriggers() const {
	return _triggers;
}

Trigger *Area::findTrigger(uint32_t id) const {
	for (Trigger *trigger : _triggers)
		if (trigger->getID() == id)
			return trigger;

	return nullptr;
}

Creature *Area::findCreature(uint32_t id) const {
	for (Creature *creature : _creatures)
		if (creature->getID() == id)
			return creature;

	return nullptr;
}

void Area::queueTriggerCheck(const Object &creature, bool allowTransitions) {
	if (creature.getType() != kObjectTypeCreature)
		return;

	// A creature teleported into a transition this frame must not use it,
	// however else it moved.
	auto pending = _pendingTriggerChecks.find(creature.getID());
	if (pending != _pendingTriggerChecks.end())
		pending->second = pending->second && allowTransitions;
	else
		_pendingTriggerChecks.emplace(creature.getID(), allowTransitions);
}

void Area::seedTriggerOccupants() {
	// As in KotOR.js: creatures the GIT placed inside a trigger are simply in
	// it. Only walking in later runs OnEnter. (The party arrives afterwards,
	// and does get OnEnter for the triggers it lands in.)
	for (Creature *creature : _creatures) {
		if (creature->isDead())
			continue;

		float x, y, z;
		creature->getPosition(x, y, z);

		for (Trigger *trigger : _triggers)
			if (trigger->contains(x, y))
				trigger->getOccupancy().addSilently(creature->getID());

		_pendingTriggerChecks.erase(creature->getID());
	}
}

void Area::forgetTriggerOccupant(uint32_t id) {
	// Destroyed, or gone to another area: no OnExit, as there is no object
	// left for GetExitingObject() to return.
	for (Trigger *trigger : _triggers)
		trigger->getOccupancy().removeSilently(id);
}

void Area::processTriggerChecks() {
	// A script run from here that moves creatures queues more checks; they
	// are done by the loop below, not by a nested call.
	if (_processingTriggers)
		return;

	_processingTriggers = true;

	// Scripts teleporting creatures back and forth between triggers must not
	// hang the game: stop after a few rounds, the rest waits for the next frame.
	static const int kMaxRounds = 8;
	for (int round = 0; (round < kMaxRounds) && !_pendingTriggerChecks.empty(); ++round) {
		std::map<uint32_t, bool> pending;
		pending.swap(_pendingTriggerChecks);

		for (const auto &check : pending)
			checkTriggers(check.first, check.second);
	}

	_processingTriggers = false;
}

void Area::checkTriggers(uint32_t creatureID, bool allowTransitions) {
	Creature *creature = findCreature(creatureID);
	if (!creature || creature->isDead())
		return; // The dead stay where they fell, inside or not.

	if (!creature->isInCombat())
		detectTraps(*creature, false);

	// Scripts may destroy triggers or move the creature: work on IDs, look
	// everything up again after every script.
	std::vector<uint32_t> triggerIDs;
	triggerIDs.reserve(_triggers.size());
	for (Trigger *trigger : _triggers)
		triggerIDs.push_back(trigger->getID());

	// First the triggers it left, then those it entered, so that walking from
	// one into an overlapping one exits the first before entering the second.
	for (int pass = 0; pass < 2; ++pass) {
		const bool entering = pass == 1;

		for (uint32_t triggerID : triggerIDs) {
			creature = findCreature(creatureID);
			if (!creature || creature->isDead())
				return;

			Trigger *trigger = findTrigger(triggerID);
			if (!trigger)
				continue;

			float x, y, z;
			creature->getPosition(x, y, z);

			const bool inside = trigger->contains(x, y);
			if (inside != entering)
				continue;

			const TriggerOccupancy::Change change = trigger->getOccupancy().update(creatureID, inside);

			if (change == TriggerOccupancy::kChangeExited) {
				trigger->setLastExitedID(creatureID);
				trigger->runScript(kScriptExit, trigger, creature);
				continue;
			}

			if (change != TriggerOccupancy::kChangeEntered)
				continue;

			trigger->setLastEnteredID(creatureID);
			trigger->runScript(kScriptEnter, trigger, creature);

			// The OnEnter script may have destroyed the trigger or moved the creature.
			trigger  = findTrigger(triggerID);
			creature = findCreature(creatureID);
			if (!trigger || !creature || creature->isDead())
				continue;

			if (trigger->isTrap())
				enterTrap(*trigger, *creature);

			// Area transition triggers (map edges) move the party on, when its
			// leader walks in (not when it was teleported there).
			trigger  = findTrigger(triggerID);
			creature = findCreature(creatureID);
			if (!trigger || !creature || !trigger->isTransition() || !allowTransitions)
				continue;

			if ((creature != _module->getPartyLeader()) ||
			    !trigger->getOccupancy().contains(creatureID))
				continue;

			_module->moveParty(trigger->getLinkedToModule(), trigger->getLinkedTo(),
			                   static_cast<ObjectType>(kObjectTypeDoor | kObjectTypeWaypoint));

			// The party is somewhere else now; its new position was checked anew.
			return;
		}
	}
}

void Area::enterTrap(Trigger &trigger, Creature &creature) {
	// Mines go off for those their faction is hostile to: the party for the
	// module's mines, the enemies for the mines the party laid.
	if (!trigger.isTrapActive())
		return;

	if (!ReputationMan.isHostile(static_cast<int>(trigger.getFaction()), static_cast<int>(creature.getFaction())))
		return;

	debugC(Common::kDebugEngineLogic, 1, "Mine \"%s\" set off by \"%s\"",
	       trigger.getTag().c_str(), creature.getTag().c_str());

	trigger.fireTrap(&creature);
}

uint32_t Area::getLastTrapDetected(uint32_t creatureID) const {
	auto it = _lastTrapDetected.find(creatureID);
	return (it != _lastTrapDetected.end()) ? it->second : 0;
}

void Area::detectTraps(Creature &creature, bool rollDice) {
	// Only the party looks out for mines (the enemies know where theirs are).
	if (!creature.isPC() && !_module->isObjectPartyMember(&creature))
		return;

	const int awareness = creature.getSkillRank(kSkillAwareness);

	float x, y, z;
	creature.getPosition(x, y, z);

	for (Trigger *trigger : _triggers) {
		const Trap &trap = trigger->getTrap();
		if (!trap.isActive() || !trap.isDetectable() || trap.isDetectedBy(creature.getID()))
			continue;

		float tx, ty, tz;
		trigger->getPosition(tx, ty, tz);
		if (glm::distance(glm::vec2(x, y), glm::vec2(tx, ty)) > TrapRules::kDetectRange)
			continue;

		const int roll = TrapRules::checkRoll(rollDice, 10, RNG.getNext(1, 21));
		if (!TrapRules::detects(awareness, roll, trap.getDetectDC()))
			continue;

		debugC(Common::kDebugEngineLogic, 1, "\"%s\" spotted mine \"%s\" (Awareness %d + %d vs DC %d)",
		       creature.getTag().c_str(), trigger->getTag().c_str(), awareness, roll, trap.getDetectDC());

		const bool wasDetected = trigger->isTrapDetected();
		trigger->detectTrap(&creature);
		_lastTrapDetected[creature.getID()] = trigger->getID();

		// The mine's model can now be clicked on.
		if (!wasDetected) {
			addToObjectMap(trigger);
			if (_module)
				_module->showFloatingText(trigger, "Mine Detected");
		}
	}

	// Also detect traps armed on doors and placeables (containers, consoles).
	for (const auto &obj : _objects) {
		Situated *situated = ObjectContainer::toSituated(obj.get());
		if (!situated)
			continue;

		const Trap &trap = situated->getTrap();
		if (!trap.isActive() || !trap.isDetectable() || trap.isDetectedBy(creature.getID()))
			continue;

		float tx, ty, tz;
		situated->getPosition(tx, ty, tz);
		if (glm::distance(glm::vec2(x, y), glm::vec2(tx, ty)) > TrapRules::kDetectRange)
			continue;

		const int roll = TrapRules::checkRoll(rollDice, 10, RNG.getNext(1, 21));
		if (!TrapRules::detects(awareness, roll, trap.getDetectDC()))
			continue;

		debugC(Common::kDebugEngineLogic, 1, "\"%s\" spotted trap on \"%s\" (Awareness %d + %d vs DC %d)",
		       creature.getTag().c_str(), situated->getTag().c_str(), awareness, roll, trap.getDetectDC());

		const bool wasDetected = trap.isDetected();
		situated->setTrapDetectedBy(&creature);
		_lastTrapDetected[creature.getID()] = situated->getID();

		if (!wasDetected && _module)
			_module->showFloatingText(situated, "Trap Detected");
	}
}

void Area::showAllRooms() {
	GfxMan.pauseAnimations();

	for (RoomList::iterator r = _rooms.begin();
			r != _rooms.end(); ++r) {
		if (!(*r)->isVisible())
			(*r)->show();
	}

	for (ObjectList::iterator o = _objects.begin();
			o != _objects.end(); ++o) {
		if (!(*o)->isVisible())
			(*o)->show();
	}

	GfxMan.resumeAnimations();
}

void Area::notifyObjectMoved(Object &o) {
	float x, y, _;
	o.getPosition(x, y, _);
	o.setRoom(_pathfinding->getRoomAt(x, y));

	if (o.getType() == kObjectTypeCreature) {
		updatePerception((Creature &)o);
		queueTriggerCheck(o);
	}
}

void Area::updatePerception(Creature &subject) {
	for (auto &object : _creatures) {
		if (object == &subject || object->isDead())
			continue;

		subject.updatePerception(*object);
	}
}

void Area::notifyPartyLeaderMoved() {
	Creature *partyLeader = _module->getPartyLeader();
	if (!partyLeader)
		return;

	const Room *prevRoom = partyLeader->getRoom();
	notifyObjectMoved(*partyLeader);
	const Room *currentRoom = partyLeader->getRoom();

	if (currentRoom != prevRoom)
		updateRoomsVisiblity();
}

bool Area::isMinigame() {
	return _are->getTopLevel().hasField("MiniGame");
}

const Aurora::GFF3Struct &Area::getMinigame() {
	return _are->getTopLevel().getStruct("MiniGame");
}

std::set<Common::UString> Area::getRoomsVisibleByPartyLeader() const {
	Creature *partyLeader = _module->getPartyLeader();
	const Room *room = partyLeader ? partyLeader->getRoom() : nullptr;
	if (!room) {
		// The leader is off every room's walkmesh (e.g. a badly placed entry
		// waypoint): show everything rather than crash or blank the area.
		std::set<Common::UString> all;
		for (auto &r : _rooms)
			all.insert(r->getResRef());

		return all;
	}

	Common::UString currentRoom = room->getResRef();

	std::set<Common::UString> rooms { currentRoom };

	for (auto &resRef : getRoomsVisibleFrom(currentRoom)) {
		Common::UString lcResRef(resRef.toLower());
		if (rooms.find(lcResRef) == rooms.end())
			rooms.insert(lcResRef);
	}

	return rooms;
}

void Area::updateRoomsVisiblity() {
	std::set<Common::UString> visibleRooms(getRoomsVisibleByPartyLeader());

	GfxMan.pauseAnimations();

	for (auto &r : _rooms) {
		bool shouldBeVisible = visibleRooms.find(r->getResRef()) != visibleRooms.end();
		bool visible = r->isVisible();

		if (visible && !shouldBeVisible)
			r->hide();
		else if (shouldBeVisible && !visible)
			r->show();
	}

	for (auto &o : _objects) {
		const Room *room = o->getRoom();
		// Keep objects sitting on indoor doorway seams or walls (room == nullptr)
		// from vanishing when transitioning between rooms.
		bool shouldBeVisible = !room || room->isVisible();
		bool visible = o->isVisible();

		if (visible && !shouldBeVisible)
			o->notifyNotSeen();
		else if (shouldBeVisible && !visible && room)
			o->show();
	}

	GfxMan.resumeAnimations();
}

const Area::CameraStyle &Area::getCameraStyle() const {
	return _cameraStyle;
}

const std::vector<Common::UString> &Area::getRoomsVisibleFrom(const Common::UString &room) const {
	return _vis.getVisibilityArray(room);
}

Object *Area::getActiveObject() {
	return _activeObject;
}

Object *Area::getObjectByTag(const Common::UString &tag) {
	for (auto &object : _objects)
		if (tag.equalsIgnoreCase(object->getTag()))
			return object.get();

	return nullptr;
}

Creature *Area::getNearestCreature(const Object *target, int nth, const CreatureSearchCriteria &criteria) const {
	// Return the Nth (1-based, like retail) nearest creature matching the
	// criteria, or nullptr if there are fewer than nth matches. Scripts
	// commonly loop GetNearestCreature(..., nNth++) until OBJECT_INVALID, so
	// ignoring nth here would never terminate such loops.
	if (!target)
		return nullptr;

	if (nth < 1)
		nth = 1;

	float x, y, z;
	target->getPosition(x, y, z);
	glm::vec3 targetPosition(x, y, z);

	std::vector<std::pair<float, Creature *>> matches;
	for (auto c = _creatures.begin(); c != _creatures.end(); ++c) {
		if (*c == target || (*c)->isDead())
			continue;

		if (!(*c)->matchSearchCriteria(target, criteria))
			continue;

		(*c)->getPosition(x, y, z);
		matches.emplace_back(glm::distance(targetPosition, glm::vec3(x, y, z)), *c);
	}

	if (matches.size() < static_cast<size_t>(nth))
		return nullptr;

	std::stable_sort(matches.begin(), matches.end(),
	                 [](const std::pair<float, Creature *> &a, const std::pair<float, Creature *> &b) {
		return a.first < b.first;
	});

	return matches[nth - 1].second;
}

const std::vector<Creature *> &Area::getCreatures() const {
	return _creatures;
}

void Area::processCreaturesActions(float dt) {
	// Creatures moved by the player or by scripts since the last frame.
	processTriggerChecks();

	ActionExecutor::ExecutionContext ctx;
	ctx.area = this;
	ctx.frameTime = dt;

	// Actions run scripts that may spawn creatures (reallocating _creatures),
	// so iterate by index rather than with iterators.
	_worldVisualEffects->update(dt);

	for (size_t i = 0; i < _creatures.size(); ++i) {
		Creature *c = _creatures[i];

		// Footsteps, weapon sounds and visual effects, the dead's included.
		c->updatePresentation(dt, this);

		if (c->isDead())
			continue;

		// Effects keep ticking (so stuns expire), but an incapacitated
		// creature neither thinks nor acts.
		c->update(dt);
		if (c->isIncapacitated())
			continue;

		const Action *action = c->getCurrentAction();
		if (!action) {
			c->think(this);
			action = c->getCurrentAction();
		}

		if (action) {
			ctx.creature = c;
			ActionExecutor::execute(*const_cast<Action *>(action), ctx);
		}
	}

	// Trigger scripts run here, outside of the loop over the creatures.
	processTriggerChecks();
}

uint32_t Area::getSurfaceAt(float x, float y) const {
	if (!_pathfinding)
		return UINT32_MAX;

	return _pathfinding->getSurfaceAt(x, y);
}

void Area::playVisualEffectAt(int id, float x, float y, float z, float duration) {
	VisualEffectInfo effect;
	try {
		if (!loadVisualEffect(TwoDAReg.get2DA("visualeffects"), id, effect))
			return;
	} catch (...) {
		Common::exceptionDispatcherWarning("Failed to read visual effect %d", id);
		return;
	}

	if (effect.isBeam()) {
		_worldVisualEffects->playBeam(x, y, z + 1.2f, x, y, z + 2.5f, effect.label, duration > 0.0f ? duration : 1.2f);
		playSoundAt(effect.impactSound, x, y, z, Sound::kSoundTypeSFX, 3.0f, 30.0f);
		return;
	}

	_worldVisualEffects->playEffect(effect, x, y, z, effect.isDuration() ? duration : 0.0f);
	playSoundAt(effect.impactSound, x, y, z, Sound::kSoundTypeSFX, 3.0f, 30.0f);
}

void Area::playBeamEffect(int id, Object *source, Object *target, float duration) {
	if (!source || !target)
		return;

	Common::UString label = "lightning";
	Common::UString impactSound;
	try {
		VisualEffectInfo effect;
		if (loadVisualEffect(TwoDAReg.get2DA("visualeffects"), id, effect)) {
			label = effect.label;
			impactSound = effect.impactSound;
		}
	} catch (...) {
	}

	float sx = 0.0f, sy = 0.0f, sz = 0.0f;
	float tx = 0.0f, ty = 0.0f, tz = 0.0f;
	source->getPosition(sx, sy, sz);
	target->getPosition(tx, ty, tz);

	_worldVisualEffects->playBeam(sx, sy, sz + 1.25f, tx, ty, tz + 1.15f,
	                              label, duration > 0.0f ? duration : 1.2f);
	if (!impactSound.empty())
		playSoundAt(impactSound, tx, ty, tz, Sound::kSoundTypeSFX, 3.0f, 30.0f);
}

void Area::collectDynamicVisualEffectLights(std::vector<Graphics::GraphicsManager::WorldPointLight> &out) const {
	if (_worldVisualEffects)
		_worldVisualEffects->collectDynamicLights(out);
}

Creature *Area::findNearestEnemy(Creature *origin) {
	if (!origin)
		return nullptr;

	Creature *nearest = nullptr;
	float minDistance = FLT_MAX;

	float ox, oy, oz;
	origin->getPosition(ox, oy, oz);
	glm::vec3 pos(ox, oy, oz);

	for (auto &c : _creatures) {
		if (c == origin || c->isDead())
			continue;

		if (!ReputationMan.isHostile(static_cast<int>(origin->getFaction()), static_cast<int>(c->getFaction())))
			continue;

		float cx, cy, cz;
		c->getPosition(cx, cy, cz);
		float dist = glm::distance(pos, glm::vec3(cx, cy, cz));

		if (dist < minDistance) {
			minDistance = dist;
			nearest = c;
		}
	}

	return nearest;
}

bool Area::segmentIntersectsCircle(float x0, float y0, float x1, float y1,
                                   float cx, float cy, float radius) {
	const float dx = x1 - x0;
	const float dy = y1 - y0;
	const float lenSq = dx * dx + dy * dy;
	if (lenSq < 0.0001f) {
		const float ddx = cx - x0;
		const float ddy = cy - y0;
		return (ddx * ddx + ddy * ddy) <= (radius * radius);
	}

	float t = ((cx - x0) * dx + (cy - y0) * dy) / lenSq;
	if (t < 0.0f)
		t = 0.0f;
	else if (t > 1.0f)
		t = 1.0f;

	const float px = x0 + t * dx;
	const float py = y0 + t * dy;
	const float ex = cx - px;
	const float ey = cy - py;
	return (ex * ex + ey * ey) <= (radius * radius);
}

bool Area::hasLineOfSight(float x0, float y0, float x1, float y1) const {
	for (Situated *situated : _situatedObjects) {
		Door *door = dynamic_cast<Door *>(situated);
		if (!door || door->isOpen())
			continue;

		float dx, dy, dz;
		door->getPosition(dx, dy, dz);

		const float distStart = std::sqrt((dx - x0) * (dx - x0) + (dy - y0) * (dy - y0));
		const float distEnd   = std::sqrt((dx - x1) * (dx - x1) + (dy - y1) * (dy - y1));
		// Standing in a doorway does not count as blocked.
		if (distStart <= 0.6f || distEnd <= 0.6f)
			continue;

		if (segmentIntersectsCircle(x0, y0, x1, y1, dx, dy, 1.0f))
			return false;
	}

	return true;
}

bool Area::hasLineOfSight(const Object *from, const Object *to) const {
	if (!from || !to)
		return false;

	float x0, y0, z0, x1, y1, z1;
	from->getPosition(x0, y0, z0);
	to->getPosition(x1, y1, z1);
	return hasLineOfSight(x0, y0, x1, y1);
}

void Area::handleCreaturesDeath() {
	// Creature event scripts are queued by combat/effects and run here, never
	// from inside a loop over _creatures. They may spawn creatures (so iterate
	// by index); DestroyObject is deferred to the end of the frame.
	runHeartbeats();

	for (size_t i = 0; i < _creatures.size(); ++i) {
		Creature *c = _creatures[i];

		if (c->consumeSpawnEvent() && c->hasScript(kScriptSpawn))
			c->runScript(kScriptSpawn, c, c);

		c->handleDeath();

		if (c->consumeDeathEvent()) {
			// Nobody keeps fighting a corpse; attackers pick new targets.
			Creature::stopAttacksOn(_creatures, c, false);

			Object *killer = c->getLastKiller();
			if (c->hasScript(kScriptDeath))
				c->runScript(kScriptDeath, c, killer ? killer : c);
			else
				_module->signalUserDefinedEvent(c, 1007);
			continue;
		}

		if (c->consumeDamagedEvent() && c->hasScript(kScriptDamaged)) {
			Object *damager = c->getLastHostileActor();
			c->runScript(kScriptDamaged, c, damager ? damager : c);
		}

		if (c->consumeHeartbeatEvent() && !c->isDead()) {
			// Creature blueprints store it as "ScriptHeartbeat".
			if (c->hasScript(kScriptHeartbeart))
				c->runScript(kScriptHeartbeart, c, c);
			else if (c->hasScript(kScriptHeartbeat))
				c->runScript(kScriptHeartbeat, c, c);
			else if (c->isPC() || _module->isObjectPartyMember(c)) {
				// A party member without one (the player character made in
				// character generation) runs what the companions' heartbeat
				// (k_hen_heartbt01) does: the party AI, as a henchman heartbeat.
				_module->setRunScriptVar(kHenchmanHeartbeatEvent);
				c->runScript("k_ai_master", c, c);
			}

			// In combat, the party gets a fresh (rolled) chance to spot mines each round.
			if (!c->isDead() && c->isInCombat())
				detectTraps(*c, true);
		}

		// The scripts above may have spawned creatures (reallocating
		// _creatures) or killed this one; re-check before each event.
		Object *attacker = nullptr;
		if (c->consumeAttackedEvent(attacker) && !c->isDead() && c->hasScript(kScriptAttacked))
			c->runScript(kScriptAttacked, c, attacker ? attacker : c);

		Creature::PerceptionEvent perception;
		while (!c->isDead() && c->consumePerceptionEvent(perception)) {
			if (c->hasScript(kScriptNotice))
				c->runScript(kScriptNotice, c, perception.object ? perception.object : c);
		}

		if (c->consumeEndRoundEvent() && !c->isDead() && c->hasScript(kScriptEndRound))
			c->runScript(kScriptEndRound, c, c);
	}

	handleSituatedEvents();

	// As in the original: when the leader falls, a living party member takes
	// over (the fallen get up after the fight); only when the whole party is
	// down is the game lost.
	Creature *leader = _module->getPartyLeader();
	if (leader && leader->isDead()) {
		const int partySize = _module->getPartyMemberCount();
		int living = -1;
		for (int i = 1; i < partySize && living < 0; ++i) {
			Creature *member = _module->getPartyMemberByIndex(i);
			if (member && !member->isDead())
				living = i;
		}

		if (living > 0)
			_module->setPartyLeaderByIndex(living);
		else
			_module->startDeathSequence();
	}
}

void Area::handleSituatedEvents() {
	// Doors and containers being bashed: their scripts may destroy objects, so
	// work on IDs and look each one up again.
	std::vector<uint32_t> ids;
	for (Situated *situated : _situatedObjects)
		ids.push_back(situated->getID());

	for (uint32_t id : ids) {
		Situated *situated = ObjectContainer::toSituated(ObjectMan.findObject(id));
		if (!situated)
			continue;

		Object *attacker = situated->getLastHostileActor();

		if (situated->consumeAttackedEvent() && situated->hasScript(kScriptAttacked))
			situated->runScript(kScriptAttacked, situated, attacker ? attacker : situated);

		situated = ObjectContainer::toSituated(ObjectMan.findObject(id));
		if (situated && situated->consumeDamagedEvent() && situated->hasScript(kScriptDamaged))
			situated->runScript(kScriptDamaged, situated, attacker ? attacker : situated);

		situated = ObjectContainer::toSituated(ObjectMan.findObject(id));
		if (!situated || !situated->consumeDeathEvent())
			continue;

		debugC(Common::kDebugEngineLogic, 1, "\"%s\" was bashed open", situated->getTag().c_str());

		// As KotOR.js' destroyDoor: OnDeath first, then it breaks open.
		if (situated->hasScript(kScriptDeath))
			situated->runScript(kScriptDeath, situated, attacker ? attacker : situated);

		situated = ObjectContainer::toSituated(ObjectMan.findObject(id));
		if (situated)
			situated->breakOpen(situated->getLastHostileActor());
	}
}

Item *Area::spawnDroppedItem(const Common::UString &tag, float x, float y, float z) {
	try {
		std::unique_ptr<Item> item = std::make_unique<Item>(tag);
		item->prepareWorldDrop(tag);
		item->setPosition(x, y, z);

		Item *itemPtr = item.get();
		loadObject(std::move(item));
		if (!itemPtr->isVisible())
			itemPtr->show();
		return itemPtr;
	} catch (Common::Exception &e) {
		warning("Area::spawnDroppedItem: %s", e.what());
	} catch (...) {
		warning("Area::spawnDroppedItem: failed to spawn \"%s\"", tag.c_str());
	}

	return nullptr;
}

void Area::addCreature(Creature *creature) {
	loadObject(std::unique_ptr<Creature>(creature));
	_creatures.push_back(creature);

	if (_visible) {
		GfxMan.lockFrame();
		creature->show();
		GfxMan.unlockFrame();
	}

	// OnSpawn sets up AI and the user-defined event flags OnDeath & co rely on.
	if (!creature->isPC())
		creature->queueSpawnEvent();
}

void Area::runPendingSpawnEvents() {
	for (size_t i = 0; i < _creatures.size(); ++i) {
		Creature *creature = _creatures[i];
		if (creature->consumeSpawnEvent() && creature->hasScript(kScriptSpawn))
			creature->runScript(kScriptSpawn, creature, creature);
	}
}

void Area::runHeartbeats() {
	std::vector<uint32_t> due;
	_heartbeats.collectDue(EventMan.getTimestamp(), due);

	// Look every object up again: an earlier heartbeat may have destroyed it.
	for (uint32_t id : due) {
		Object *object = ObjectContainer::toObject(ObjectMan.findObject(id));
		if (object)
			runHeartbeat(*object);
	}
}

void Area::runHeartbeat(Object &object) {
	if (object.getType() == kObjectTypeCreature) {
		// Runs with the creature's other events, in handleCreaturesDeath().
		Creature *creature = findCreature(object.getID());
		if (creature && !creature->isDead())
			creature->queueHeartbeatEvent();

		return;
	}

	// Only objects of this area.
	bool ours = false;
	if (object.getType() == kObjectTypeTrigger)
		ours = findTrigger(object.getID()) != nullptr;
	else
		ours = std::find(_situatedObjects.begin(), _situatedObjects.end(), &object) != _situatedObjects.end();

	if (!ours)
		return;

	// Trigger blueprints store it as "ScriptHeartbeat", doors and placeables as "OnHeartbeat".
	if (object.hasScript(kScriptHeartbeart))
		object.runScript(kScriptHeartbeart, &object, &object);
	else if (object.hasScript(kScriptHeartbeat))
		object.runScript(kScriptHeartbeat, &object, &object);
}

void Area::addToObjectMap(Object *object) {
	const std::list<uint32_t> &ids = object->getIDs();
	for (std::list<uint32_t>::const_iterator id = ids.begin(); id != ids.end(); ++id)
		_objectMap.insert(std::make_pair(*id, object));
}

void Area::destroyObjectDeferred(Object *object, float delay) {
	if (!object)
		return;

	const uint32_t due = EventMan.getTimestamp() + static_cast<uint32_t>(MAX(delay, 0.0f) * 1000.0f);
	_pendingDestruction.emplace_back(object->getID(), due);
}

void Area::processPendingDestruction() {
	if (_pendingDestruction.empty())
		return;

	const uint32_t now = EventMan.getTimestamp();

	std::vector<std::pair<uint32_t, uint32_t>> due;
	for (auto it = _pendingDestruction.begin(); it != _pendingDestruction.end(); ) {
		if (it->second <= now) {
			due.push_back(*it);
			it = _pendingDestruction.erase(it);
		} else
			++it;
	}

	for (const auto &pending : due) {
		// Look the object up again: it may already be gone.
		Object *object = ObjectContainer::toObject(ObjectMan.findObject(pending.first));
		if (!object)
			continue;

		Creature *creature = ObjectContainer::toCreature(object);
		if (creature && (creature == _module->getPC() || _module->isObjectPartyMember(creature))) {
			warning("Area::processPendingDestruction(): Not destroying party member \"%s\"",
			        creature->getTag().c_str());
			continue;
		}

		// SetIsDestroyable(FALSE): DestroyObject fails. Scripts make the creature
		// destroyable first with an AssignCommand queued before the DestroyObject,
		// so wait for its commands due by then before deciding.
		if (creature && !creature->isDestroyable()) {
			if (_module->hasDelayedScriptFor(creature, pending.second))
				_pendingDestruction.push_back(pending);
			else
				debugC(Common::kDebugEngineLogic, 1, "Not destroying non-destroyable creature \"%s\"",
				       creature->getTag().c_str());
			continue;
		}

		const bool owned = std::any_of(_objects.begin(), _objects.end(),
				[object](const std::unique_ptr<Object> &o) { return o.get() == object; });
		if (owned) {
			removeObject(object);
		} else if (Item *item = ObjectContainer::toItem(object)) {
			// DestroyObject on a script Item owned by a Creature or Placeable
			// removes one stack unit from its owner's inventory.
			bool destroyed = false;
			Common::UString templateResRef;
			for (Creature *c : _creatures) {
				if (!c)
					continue;
				// Check equipped slots first (e.g. DestroyObject(GetItemInSlot(...))).
				for (int s = 0; s < kInventorySlotMAX; ++s) {
					const InventorySlot slot = static_cast<InventorySlot>(s);
					if (c->getEquipedItem(slot) == item) {
						c->equipItem("", slot);
						destroyed = true;
						break;
					}
				}
				if (destroyed)
					break;
				if (c->removeScriptItem(item, templateResRef)) {
					if (!templateResRef.empty())
						_module->getInventoryOf(*c).removeItem(templateResRef, 1);
					destroyed = true;
					break;
				}
			}
			if (!destroyed) {
				for (Situated *situated : _situatedObjects) {
					if (Placeable *p = ObjectContainer::toPlaceable(situated)) {
						if (p->removeScriptItem(item, templateResRef)) {
							if (!templateResRef.empty())
								p->getInventory().removeItem(templateResRef, 1);
							break;
						}
					}
				}
			}
		}
	}
}

void Area::delayPendingDestruction(uint32_t ms) {
	for (auto &pending : _pendingDestruction)
		pending.second += ms;
}

void Area::delayHeartbeats(uint32_t ms) {
	_heartbeats.delay(ms);
}

void Area::releaseFromPersistence(Object &object) {
	// Mark the GIT instance as gone for future visits, and stop tracking it.
	if (object.isPersistent() && !object.getPersistenceKey().empty()) {
		Aurora::GFF3Writer writer(MKTAG('G', 'F', 'F', ' '));
		writer.getTopLevel()->addByte("Destroyed", 1);
		_module->setAreaObjectSave(object.getPersistenceKey(), finishStateGFF(writer));
	}

	object.setPersistent(false);
	object.setPersistenceKey("");
}

void Area::removeObject(Object *object) {
	// A GIT object removed for good (DestroyObject, picked up, ...) must not
	// come back from the GIT on the next visit.
	releaseFromPersistence(*object);

	// Scrub references other objects hold before the object is deleted.
	for (Creature *creature : _creatures)
		if (creature != object)
			creature->forgetObject(object);
	for (Situated *situated : _situatedObjects)
		if (situated != object)
			situated->forgetObject(object);

	if (object == _activeObject) {
		_activeObject->leave();
		_module->leaveObject(_activeObject);
		_activeObject = 0;
	}

	std::vector<Creature *>::iterator crit = std::find(_creatures.begin(), _creatures.end(), object);
	if (crit != _creatures.end())
		_creatures.erase(crit);

	std::vector<Trigger *>::iterator tit = std::find(_triggers.begin(), _triggers.end(), object);
	if (tit != _triggers.end())
		_triggers.erase(tit);

	// It no longer stands in any trigger, and has no heartbeat any more.
	forgetTriggerOccupant(object->getID());
	_pendingTriggerChecks.erase(object->getID());
	_heartbeats.remove(object->getID());

	auto eit = std::find(_encounters.begin(), _encounters.end(), object);
	if (eit != _encounters.end())
		_encounters.erase(eit);

	std::list<Situated *>::iterator soit = std::find(_situatedObjects.begin(), _situatedObjects.end(), object);
	if (soit != _situatedObjects.end())
		_situatedObjects.erase(soit);

	// Door walkmeshes point at their door; placeables would leave a ghost obstacle.
	auto walkmesh = _staticWalkmeshes.find(object);
	if (walkmesh != _staticWalkmeshes.end()) {
		_localPathfinding->removeStaticObject(walkmesh->second);
		_staticWalkmeshes.erase(walkmesh);
	}

	if (!object->isStatic()) {
		const std::list<uint32_t> &ids = object->getIDs();

		for (std::list<uint32_t>::const_iterator id = ids.begin(); id != ids.end(); ++id)
			_objectMap.erase(*id);
	}

	_module->removeObject(*object);
	_objects.remove_if([&object](std::unique_ptr<Object> &o) {
		return o.get() == object;
	});
}

} // End of namespace KotORBase

} // End of namespace Engines
