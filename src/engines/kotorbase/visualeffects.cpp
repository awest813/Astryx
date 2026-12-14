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
 *  Visual effects (visualeffects.2da, spells.2da casting visuals) for KotOR games.
 */

#include <cctype>
#include <cmath>

#include <algorithm>

#include "external/glm/vec3.hpp"
#include "external/glm/geometric.hpp"

#include "src/common/util.h"
#include "src/common/debug.h"

#include "src/aurora/2dafile.h"
#include "src/aurora/resman.h"

#include "src/graphics/camera.h"
#include "src/graphics/graphics.h"
#include "src/graphics/renderable.h"
#include "src/events/events.h"

#include "src/graphics/aurora/model.h"

#include "src/engines/aurora/model.h"

#include "src/engines/kotorbase/visualeffects.h"

namespace Engines {

namespace KotORBase {

/** How long a model without animations stays, in seconds. */
static const float kDefaultEffectLength = 2.0f;
/** The longest a fire-and-forget effect stays, in seconds. */
static const float kMaxEffectLength = 8.0f;

bool loadVisualEffect(const Aurora::TwoDAFile &visualEffects, int id, VisualEffectInfo &info) {
	if ((id < 0) || (static_cast<size_t>(id) >= visualEffects.getRowCount()))
		return false;

	const Aurora::TwoDARow &row = visualEffects.getRow(id);

	info = VisualEffectInfo();
	info.id = id;

	const Common::UString &type = row.getString("type_fd");
	if (!type.empty())
		info.type = static_cast<char>(toupper(*type.begin()));

	info.impactModel    = row.getString("imp_impact_node");
	info.headModel      = row.getString("imp_headcon_node");
	info.rootModels[0]  = row.getString("imp_root_s_node");
	info.rootModels[1]  = row.getString("imp_root_m_node");
	info.rootModels[2]  = row.getString("imp_root_l_node");
	info.rootModels[3]  = row.getString("imp_root_h_node");
	info.impactSound    = row.getString("soundimpact");

	info.label          = row.getString("label");
	info.shakeType      = row.getInt("shaketype");
	info.shakeDelay     = row.getFloat("shakedelay");
	info.shakeDuration  = row.getFloat("shakeduration");

	return true;
}

/** How long a screen shake without a duration lasts, in seconds. */
static const float kDefaultShakeDuration = 1.0f;
/** How far the camera moves about in a screen shake. */
static const float kShakeIntensity = 0.25f;

bool getVisualEffectShake(const VisualEffectInfo &info, float &duration, float &intensity) {
	const bool shakeColumns = (info.shakeType > 0) || (info.shakeDuration > 0.0f);
	const bool shakeLabel   = info.label.toLower().contains("shake");
	if (!shakeColumns && !shakeLabel)
		return false;

	duration = (info.shakeDuration > 0.0f) ? info.shakeDuration : kDefaultShakeDuration;
	if (duration > 30.0f)
		duration /= 1000.0f; // In milliseconds, then.

	intensity = kShakeIntensity * CLIP(info.shakeType, 1, 3);
	return true;
}

const Common::UString &getVisualEffectRootModel(const VisualEffectInfo &info, int sizeCategory) {
	switch (sizeCategory) {
		case 1: // Tiny
		case 2: // Small
			return info.rootModels[0];
		case 4: // Large
			return info.rootModels[2];
		case 5: // Huge
			return info.rootModels[3];
		default:
			break;
	}

	return info.rootModels[1];
}

Common::UString chooseVisualEffectNode(VisualEffectHook hook,
                                       const std::function<bool(const Common::UString &)> &hasNode) {

	static const char * const kImpactNodes[] = { "impact" };
	static const char * const kHeadNodes  [] = { "headconjure", "headhook", "impact" };
	static const char * const kHandNodes  [] = { "handconjure", "lhand", "rhand", "impact" };

	const char * const *nodes = nullptr;
	size_t count = 0;

	switch (hook) {
		case kVisualEffectHookImpact:
			nodes = kImpactNodes;
			count = ARRAYSIZE(kImpactNodes);
			break;
		case kVisualEffectHookHead:
			nodes = kHeadNodes;
			count = ARRAYSIZE(kHeadNodes);
			break;
		case kVisualEffectHookHand:
			nodes = kHandNodes;
			count = ARRAYSIZE(kHandNodes);
			break;
		case kVisualEffectHookRoot:
		default:
			break;
	}

	for (size_t i = 0; i < count; i++)
		if (hasNode(nodes[i]))
			return nodes[i];

	return "";
}

bool SpellCastVisuals::empty() const {
	return conjureHand.empty() && conjureHead.empty() && conjureGround.empty() &&
	       castHand.empty() && castHead.empty() && castGround.empty() &&
	       conjureSound.empty() && conjureSoundMale.empty() && conjureSoundFemale.empty() &&
	       castSound.empty();
}

/** A cell of either spelling of a spells.2da visual column. */
static Common::UString getSpellVisual(const Aurora::TwoDARow &row, const char *prefix) {
	const Common::UString &vfx = row.getString(Common::UString(prefix) + "vfx");
	if (!vfx.empty())
		return vfx;

	return row.getString(Common::UString(prefix) + "visual");
}

bool loadSpellCastVisuals(const Aurora::TwoDAFile &spells, int spell, SpellCastVisuals &visuals) {
	if ((spell < 0) || (static_cast<size_t>(spell) >= spells.getRowCount()))
		return false;

	const Aurora::TwoDARow &row = spells.getRow(spell);

	visuals = SpellCastVisuals();

	visuals.conjureHand   = getSpellVisual(row, "conjhand");
	visuals.conjureHead   = getSpellVisual(row, "conjhead");
	visuals.conjureGround = getSpellVisual(row, "conjgrnd");
	visuals.castHand      = getSpellVisual(row, "casthand");
	visuals.castHead      = getSpellVisual(row, "casthead");
	visuals.castGround    = getSpellVisual(row, "castgrnd");

	visuals.conjureSound       = row.getString("conjsoundvfx");
	visuals.conjureSoundMale   = row.getString("conjsoundmale");
	visuals.conjureSoundFemale = row.getString("conjsoundfemale");
	visuals.castSound          = row.getString("castsound");

	// In milliseconds
	visuals.conjureTime = MAX(row.getFloat("conjtime"), 0.0f) / 1000.0f;

	return true;
}

Graphics::Aurora::Model *loadVisualEffectModel(const Common::UString &name) {
	if (name.empty() || !ResMan.hasResource(name, Aurora::kFileTypeMDL))
		return nullptr;

	return loadModelObject(name);
}

float playVisualEffectAnimation(Graphics::Aurora::Model &model, bool lasting) {
	if (lasting) {
		static const char * const kLastingAnimations[] = { "duration", "impact" };

		for (const char *anim : kLastingAnimations) {
			if (model.canPlayAnimation(anim)) {
				model.playAnimation(anim, true, -1.0f);
				return -1.0f;
			}
		}

		if (!model.getAnimationNames().empty())
			model.playAnimation(model.getAnimationNames().front(), true, -1.0f);

		return -1.0f;
	}

	static const char * const kAnimations[] = { "impact", "cast01", "conjure", "duration" };

	Common::UString anim;
	for (const char *candidate : kAnimations) {
		if (model.canPlayAnimation(candidate)) {
			anim = candidate;
			break;
		}
	}

	if (anim.empty() && !model.getAnimationNames().empty())
		anim = model.getAnimationNames().front();

	if (anim.empty())
		return kDefaultEffectLength;

	model.playAnimation(anim, true);

	const float length = model.getAnimationLength(anim);
	if (length <= 0.0f)
		return kDefaultEffectLength;

	return MIN(length, kMaxEffectLength);
}


CreatureVisualEffects::CreatureVisualEffects() : _target(nullptr) {
}

CreatureVisualEffects::~CreatureVisualEffects() {
	// The effect models are owned by the creature's model, which deletes them
}

void CreatureVisualEffects::setTarget(Graphics::Aurora::Model *target) {
	if (target == _target)
		return;

	/* The creature's model changed: the effect models went with the old one.
	 * Put the lasting effects on the new model, forget the others. */

	std::vector<Active> lasting;
	for (Active &active : _active) {
		if (!active.lasting)
			continue;

		active.model = nullptr;
		lasting.push_back(active);
	}

	_active.swap(lasting);
	_target = target;

	if (!_target)
		return;

	for (Active &active : _active)
		if (active.delay <= 0.0f)
			start(*_target, active);
}

void CreatureVisualEffects::start(Graphics::Aurora::Model &target, Active &active) {
	active.delay = 0.0f;

	Graphics::Aurora::Model *model = loadVisualEffectModel(active.modelName);
	if (!model) {
		active.timeLeft = 0.0f;
		return;
	}

	const Common::UString node = chooseVisualEffectNode(active.hook, [&target](const Common::UString &name) {
		return target.hasNode(name);
	});

	const float length = playVisualEffectAnimation(*model, active.lasting);
	if (!active.lasting)
		active.timeLeft = length;

	if (!target.addEffectModel(node, model)) {
		// addEffectModel() deleted the model
		active.timeLeft = 0.0f;
		return;
	}

	active.model = model;

	debugC(Common::kDebugEngineGraphics, 2, "Visual effect model \"%s\" on \"%s\" node \"%s\"",
	       active.modelName.c_str(), target.getName().c_str(), node.c_str());
}

void CreatureVisualEffects::stop(Graphics::Aurora::Model *target, Active &active) {
	if (active.model && target && (target == _target))
		target->removeEffectModel(active.model);

	active.model = nullptr;
}

void CreatureVisualEffects::playEffect(Graphics::Aurora::Model &target, const VisualEffectInfo &effect,
                                       int sizeCategory, bool lasting) {

	setTarget(&target);

	const struct {
		const Common::UString &model;
		VisualEffectHook hook;
	} kModels[] = {
		{ effect.impactModel                                   , kVisualEffectHookImpact },
		{ effect.headModel                                     , kVisualEffectHookHead   },
		{ getVisualEffectRootModel(effect, sizeCategory)       , kVisualEffectHookRoot   }
	};

	for (const auto &m : kModels) {
		if (m.model.empty())
			continue;

		Active active;
		active.id        = effect.id;
		active.modelName = m.model;
		active.hook      = m.hook;
		active.lasting   = lasting;

		start(target, active);
		if (active.model)
			_active.push_back(active);
	}
}

void CreatureVisualEffects::stopEffect(Graphics::Aurora::Model *target, int id) {
	setTarget(target);

	/* An effect has up to three models (impact, head, root). Stop the first
	 * instance of each, so that the same effect applied twice keeps one. */
	std::vector<VisualEffectHook> stopped;
	for (std::vector<Active>::iterator a = _active.begin(); a != _active.end(); ) {
		if (!a->lasting || (a->id != id) ||
		    (std::find(stopped.begin(), stopped.end(), a->hook) != stopped.end())) {
			++a;
			continue;
		}

		stopped.push_back(a->hook);
		stop(target, *a);
		a = _active.erase(a);
	}
}

void CreatureVisualEffects::playModel(Graphics::Aurora::Model &target, const Common::UString &model,
                                      VisualEffectHook hook, float delay) {

	if (model.empty())
		return;

	setTarget(&target);

	Active active;
	active.modelName = model;
	active.hook      = hook;
	active.delay     = MAX(delay, 0.0f);

	if (active.delay <= 0.0f) {
		start(target, active);
		if (!active.model)
			return;
	}

	_active.push_back(active);
}

void CreatureVisualEffects::update(Graphics::Aurora::Model *target, float dt) {
	if (_active.empty() && (target == _target))
		return;

	setTarget(target);

	for (std::vector<Active>::iterator a = _active.begin(); a != _active.end(); ) {
		if (a->delay > 0.0f) {
			a->delay -= dt;
			if ((a->delay <= 0.0f) && _target)
				start(*_target, *a);

			if (!a->model && (a->delay <= 0.0f)) {
				a = _active.erase(a);
				continue;
			}

			++a;
			continue;
		}

		if (a->lasting) {
			++a;
			continue;
		}

		a->timeLeft -= dt;
		if (a->timeLeft > 0.0f) {
			++a;
			continue;
		}

		stop(_target, *a);
		a = _active.erase(a);
	}
}

void CreatureVisualEffects::clear(Graphics::Aurora::Model *target) {
	if (target == _target)
		for (Active &active : _active)
			stop(target, active);

	_active.clear();
}

size_t CreatureVisualEffects::getCount() const {
	return _active.size();
}


WorldVisualEffects::WorldVisualEffects() {
}

WorldVisualEffects::~WorldVisualEffects() {
	clear();
}

void WorldVisualEffects::playEffect(const VisualEffectInfo &effect, float x, float y, float z, float duration) {
	const Common::UString *models[] = { &effect.impactModel, &effect.rootModels[1] };
	const Common::UString lower = effect.label.toLower();

	// Pick an appropriate transient point-light color for explosions, Force impacts, and plasma/ion bursts.
	float lr = 0.85f, lg = 0.72f, lb = 0.48f;
	float lrad = 6.5f;
	if (lower.contains("expl") || lower.contains("fire") || lower.contains("frag") ||
	    lower.contains("thermal") || lower.contains("plasma") || lower.contains("grenade") ||
	    lower.contains("mine") || lower.contains("flame")) {
		lr = 1.0f; lg = 0.55f; lb = 0.16f;
		lrad = 9.0f;
	} else if (lower.contains("ion") || lower.contains("lightning") || lower.contains("shock") ||
	           lower.contains("stun") || lower.contains("cold") || lower.contains("cryo")) {
		lr = 0.32f; lg = 0.75f; lb = 1.0f;
		lrad = 7.5f;
	} else if (lower.contains("heal") || lower.contains("cure") || lower.contains("poison") ||
	           lower.contains("acid") || lower.contains("green")) {
		lr = 0.25f; lg = 0.95f; lb = 0.42f;
		lrad = 6.0f;
	} else if (lower.contains("dark") || lower.contains("drain") || lower.contains("death") ||
	           lower.contains("horror") || lower.contains("fear") || lower.contains("red")) {
		lr = 0.92f; lg = 0.18f; lb = 0.28f;
		lrad = 7.0f;
	}

	for (const Common::UString *name : models) {
		std::unique_ptr<Graphics::Aurora::Model> model(loadVisualEffectModel(*name));
		if (!model)
			continue;

		const bool lasting = duration > 0.0f;

		Active active;
		active.timeLeft = playVisualEffectAnimation(*model, lasting);
		if (lasting)
			active.timeLeft = duration;
		active.totalTime = std::max(active.timeLeft, 0.25f);
		active.x = x;
		active.y = y;
		active.z = z + 0.8f;
		active.r = lr;
		active.g = lg;
		active.b = lb;
		active.radius = lrad;

		model->setPosition(x, y, z);
		model->show();

		active.model = std::move(model);
		_active.push_back(std::move(active));
	}
}

namespace {

/** Animated 3D additive Force Lightning / Drain / Energy beam renderable. */
class BeamRenderable : public Graphics::Renderable {
public:
	BeamRenderable(const glm::vec3 &start, const glm::vec3 &end,
	               float r, float g, float b, bool jagged) :
			Graphics::Renderable(Graphics::kRenderableTypeObject),
			_start(start), _end(end), _r(r), _g(g), _b(b), _jagged(jagged) {
	}

	~BeamRenderable() {
		hide();
	}

	void calculateDistance() override {
		_distance = 0.0f;
	}

	void render(Graphics::RenderPass pass) override {
		if (pass != Graphics::kRenderPassTransparent)
			return;

		const glm::vec3 dir = _end - _start;
		const float len = glm::length(dir);
		if (len < 0.05f)
			return;

		const glm::vec3 fwd = dir / len;
		const glm::vec3 upRef = (std::fabs(fwd.z) < 0.9f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(1.0f, 0.0f, 0.0f);
		const glm::vec3 side = glm::normalize(glm::cross(fwd, upRef));
		const glm::vec3 up = glm::normalize(glm::cross(side, fwd));

		const float t = static_cast<float>(EventMan.getTimestamp()) * 0.015f;
		const int segs = _jagged ? 12 : 6;

		// Camera position for view-aligned billboarded energy ribbons (immune to 1px GL_LINE_WIDTH clamping).
		const float *cam = CameraMan.getPosition();
		const glm::vec3 camPos(cam[0], cam[1], cam[2]);

		glDisable(GL_TEXTURE_2D);
		glDepthMask(GL_FALSE);
		const GLboolean wasCull = glIsEnabled(GL_CULL_FACE);
		if (wasCull)
			glDisable(GL_CULL_FACE);
		const GLboolean wasAlphaTest = glIsEnabled(GL_ALPHA_TEST);
		if (wasAlphaTest)
			glDisable(GL_ALPHA_TEST);

		const bool restoreFogColor = GfxMan.isFogEnabled();
		GLfloat prevFogColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		if (restoreFogColor) {
			glGetFloatv(GL_FOG_COLOR, prevFogColor);
			const GLfloat blackFog[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			glFogfv(GL_FOG_COLOR, blackFog);
		}

		glBlendFunc(GL_SRC_ALPHA, GL_ONE);

		auto drawRibbon = [&](float halfWidth, float cr, float cg, float cb, float ca,
		                      float phaseOffset, float jitterScale) {
			glColor4f(cr, cg, cb, ca);
			glBegin(GL_QUAD_STRIP);
			for (int i = 0; i <= segs; ++i) {
				const float u = static_cast<float>(i) / static_cast<float>(segs);
				glm::vec3 p = _start + dir * u;
				const float env = std::sin(u * 3.1415926f);
				if (_jagged && i > 0 && i < segs) {
					const float j1 = std::sin(t * 7.3f + phaseOffset + static_cast<float>(i) * 4.1f) * jitterScale * env;
					const float j2 = std::cos(t * 5.9f + phaseOffset * 1.3f + static_cast<float>(i) * 6.7f) * jitterScale * env;
					p += side * j1 + up * j2;
				}
				glm::vec3 toCam = camPos - p;
				glm::vec3 perp = glm::cross(fwd, toCam);
				const float pLen = glm::length(perp);
				if (pLen > 0.0001f)
					perp /= pLen;
				else
					perp = side;
				const float taper = 0.55f + 0.45f * env;
				const glm::vec3 off = perp * (halfWidth * taper);
				glVertex3f(p.x - off.x, p.y - off.y, p.z - off.z);
				glVertex3f(p.x + off.x, p.y + off.y, p.z + off.z);
			}
			glEnd();
		};

		// Outer colored energy halo + bright white-hot core + secondary jagged fork for Force Lightning.
		drawRibbon(_jagged ? 0.095f : 0.13f, _r, _g, _b, 0.65f, 0.0f, 0.22f);
		drawRibbon(_jagged ? 0.035f : 0.045f, 1.0f, 1.0f, 1.0f, 0.92f, 0.0f, 0.22f);
		if (_jagged)
			drawRibbon(0.045f, _r * 0.85f + 0.15f, _g * 0.85f + 0.15f, _b * 0.85f + 0.15f, 0.48f, 2.7f, 0.34f);

		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		if (restoreFogColor)
			glFogfv(GL_FOG_COLOR, prevFogColor);
		if (wasAlphaTest)
			glEnable(GL_ALPHA_TEST);
		if (wasCull)
			glEnable(GL_CULL_FACE);
		glDepthMask(GL_TRUE);
		glEnable(GL_TEXTURE_2D);
	}

private:
	glm::vec3 _start;
	glm::vec3 _end;
	float _r, _g, _b;
	bool _jagged;
};

} // End of anonymous namespace

void WorldVisualEffects::playBeam(float x0, float y0, float z0, float x1, float y1, float z1,
                                  const Common::UString &label, float duration) {
	const Common::UString lower = label.toLower();
	float r = 0.45f, g = 0.72f, b = 1.0f; // Default electric blue (Force Lightning / Storm)
	bool jagged = true;
	if (lower.contains("drain") || lower.contains("death") || lower.contains("red") || lower.contains("evil")) {
		r = 0.95f; g = 0.18f; b = 0.28f;
		jagged = lower.contains("lightning");
	} else if (lower.contains("stun") || lower.contains("cold") || lower.contains("droid")) {
		r = 0.35f; g = 0.85f; b = 1.0f;
		jagged = true;
	} else if (lower.contains("heal") || lower.contains("green") || lower.contains("poison")) {
		r = 0.25f; g = 0.95f; b = 0.45f;
		jagged = false;
	} else if (!lower.contains("lightning") && !lower.contains("shock") && !lower.contains("storm")) {
		jagged = false;
	}

	ActiveBeam beam;
	beam.timeLeft = (duration > 0.0f) ? CLIP(duration, 0.25f, kMaxEffectLength) : 1.2f;
	beam.totalTime = std::max(beam.timeLeft, 0.25f);
	beam.x = (x0 + x1) * 0.5f;
	beam.y = (y0 + y1) * 0.5f;
	beam.z = (z0 + z1) * 0.5f;
	beam.r = r;
	beam.g = g;
	beam.b = b;
	beam.radius = 8.0f;
	beam.jagged = jagged;
	beam.renderable = std::make_unique<BeamRenderable>(
		glm::vec3(x0, y0, z0), glm::vec3(x1, y1, z1), r, g, b, jagged);
	beam.renderable->show();
	_beams.push_back(std::move(beam));
}

void WorldVisualEffects::collectDynamicLights(std::vector<Graphics::GraphicsManager::WorldPointLight> &out) const {
	const float flickerPhase = static_cast<float>(EventMan.getTimestamp()) * 0.025f;

	for (const ActiveBeam &beam : _beams) {
		if (beam.timeLeft <= 0.0f)
			continue;
		const float fade = CLIP(beam.timeLeft / std::max(beam.totalTime, 0.1f), 0.15f, 1.0f);
		const float flicker = beam.jagged ? (0.78f + 0.22f * std::sin(flickerPhase * 5.7f)) : 1.0f;
		const float scale = 0.85f * fade * flicker;

		Graphics::GraphicsManager::WorldPointLight pl;
		pl.x = beam.x;
		pl.y = beam.y;
		pl.z = beam.z;
		pl.r = beam.r * scale;
		pl.g = beam.g * scale;
		pl.b = beam.b * scale;
		pl.radius = beam.radius;
		out.push_back(pl);
	}

	for (const Active &active : _active) {
		if (active.timeLeft <= 0.0f)
			continue;
		const float fade = CLIP(active.timeLeft / std::max(active.totalTime, 0.1f), 0.0f, 1.0f);
		const float scale = 0.75f * fade;
		if (scale < 0.05f)
			continue;

		Graphics::GraphicsManager::WorldPointLight pl;
		pl.x = active.x;
		pl.y = active.y;
		pl.z = active.z;
		pl.r = active.r * scale;
		pl.g = active.g * scale;
		pl.b = active.b * scale;
		pl.radius = active.radius;
		out.push_back(pl);
	}
}

void WorldVisualEffects::update(float dt) {
	for (std::vector<Active>::iterator a = _active.begin(); a != _active.end(); ) {
		a->timeLeft -= dt;
		if (a->timeLeft > 0.0f) {
			++a;
			continue;
		}

		GfxMan.lockFrame();
		a->model->hide();
		a = _active.erase(a);
		GfxMan.unlockFrame();
	}

	for (std::vector<ActiveBeam>::iterator b = _beams.begin(); b != _beams.end(); ) {
		b->timeLeft -= dt;
		if (b->timeLeft > 0.0f) {
			++b;
			continue;
		}

		GfxMan.lockFrame();
		b->renderable->hide();
		b = _beams.erase(b);
		GfxMan.unlockFrame();
	}
}

void WorldVisualEffects::clear() {
	if (_active.empty() && _beams.empty())
		return;

	GfxMan.lockFrame();

	for (Active &active : _active)
		active.model->hide();
	for (ActiveBeam &beam : _beams)
		beam.renderable->hide();

	_active.clear();
	_beams.clear();

	GfxMan.unlockFrame();
}

size_t WorldVisualEffects::getCount() const {
	return _active.size() + _beams.size();
}

} // End of namespace KotORBase

} // End of namespace Engines
