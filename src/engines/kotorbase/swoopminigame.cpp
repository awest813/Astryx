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
 *  Swoop racing / turret minigame simulation (SWMG) for KotOR games.
 */

#include <algorithm>
#include <cmath>

#include "external/glm/geometric.hpp"
#include "external/glm/matrix.hpp"

#include "src/common/debug.h"
#include "src/common/system.h"
#include "src/common/random.h"
#include "src/common/maths.h"

#include "src/engines/kotorbase/swoopminigame.h"
#include "src/engines/kotorbase/objectcontainer.h"
#include "src/engines/kotorbase/types.h"

namespace Engines {

namespace KotORBase {

namespace {

/** Mouse movement, in pixels a frame, that counts as a full axis (KotOR.js MG_MOUSE_POLL_SCALE). */
const float kMousePollScale = 20.0f;

/** How often the player is pushed out of enemies in a frame (KotOR.js FOLLOWER_HIT_PASSES). */
const int kBumpPasses = 3;

/** Followers without a Sphere_Radius still collide, with this radius. */
const float kDefaultSphereRadius = 1.0f;

/** Death animations, as KotOR.js plays them. */
const char *const kAnimationDamage = "damage";
const char *const kAnimationDie    = "die";

float followerRadius(const MinigameFollower &follower) {
	return (follower.sphereRadius > 0.0f) ? follower.sphereRadius : kDefaultSphereRadius;
}

bool hasBounds(const MinigameObstacle &obstacle) {
	return (obstacle.boundsMax.x >= obstacle.boundsMin.x) &&
	       (obstacle.boundsMax.y >= obstacle.boundsMin.y) &&
	       (obstacle.boundsMax.z >= obstacle.boundsMin.z);
}

Common::UString followerName(const MinigameFollowerDesc &desc) {
	return desc.models.empty() ? Common::UString() : desc.models.front().model;
}

} // End of anonymous namespace

// .--- MinigameObject

MinigameObject::MinigameObject(MinigameObjectKind kind, size_t index, const Common::UString &name) :
	Object(kObjectTypePlaceable), _kind(kind), _index(index) {

	setTag(name);
	_name = name;
}

// '---

// .--- Geometry helpers

bool segmentHitsSphere(const glm::vec3 &a, const glm::vec3 &b, const glm::vec3 &center, float radius) {
	const glm::vec3 ab = b - a;
	const float lengthSquared = glm::dot(ab, ab);

	float t = 0.0f;
	if (lengthSquared > 0.0f)
		t = std::max(0.0f, std::min(1.0f, glm::dot(center - a, ab) / lengthSquared));

	const glm::vec3 closest = a + ab * t;
	const glm::vec3 d = center - closest;

	return glm::dot(d, d) <= radius * radius;
}

bool segmentHitsBox(const glm::vec3 &a, const glm::vec3 &b,
                    const glm::vec3 &min, const glm::vec3 &max, float margin) {

	// Slab test against the grown box.
	float tMin = 0.0f, tMax = 1.0f;

	for (int axis = 0; axis < 3; ++axis) {
		const float lo = min[axis] - margin;
		const float hi = max[axis] + margin;
		const float d  = b[axis] - a[axis];

		if (std::fabs(d) < 1e-6f) {
			if ((a[axis] < lo) || (a[axis] > hi))
				return false;

			continue;
		}

		float t1 = (lo - a[axis]) / d;
		float t2 = (hi - a[axis]) / d;
		if (t1 > t2)
			std::swap(t1, t2);

		tMin = std::max(tMin, t1);
		tMax = std::min(tMax, t2);
		if (tMin > tMax)
			return false;
	}

	return true;
}

bool rayHitsSphere(const glm::vec3 &origin, const glm::vec3 &direction,
                   const glm::vec3 &center, float radius, float range) {

	const float length = glm::length(direction);
	if (length <= 0.0f)
		return false;

	const glm::vec3 dir = direction / length;
	const float along = glm::dot(center - origin, dir);
	if (along < -radius)
		return false;
	if ((range > 0.0f) && (along - radius > range))
		return false;

	const glm::vec3 closest = origin + dir * std::max(0.0f, along);
	const glm::vec3 d = center - closest;

	return glm::dot(d, d) <= radius * radius;
}

float clampToTunnel(float value, float origin, float neg, float pos, bool infinite, bool wrapDegrees) {
	if (infinite) {
		if (!wrapDegrees)
			return value;

		value = std::fmod(value, 360.0f);
		return (value < 0.0f) ? (value + 360.0f) : value;
	}

	if (value > (origin + pos))
		return origin + pos;
	if (value < (origin + neg))
		return origin + neg;

	return value;
}

// '---

SwoopMinigame &SwoopMinigame::get() {
	static SwoopMinigame instance;
	return instance;
}

SwoopMinigame::SwoopMinigame() {
	reset();
}

void SwoopMinigame::reset() {
	_active = false;
	_desc = MinigameDesc();

	_player = MinigameFollower();
	_enemies.clear();
	_obstacles.clear();
	_bullets.clear();
	_nextBulletID = 1;

	_input = MinigameInput();
	_mouseMotion = glm::vec2(0.0f);

	_lateralAccel = 0.0f;
	_speed        = 0.0f;
	_maxSpeed     = 0.0f;
	_minSpeed     = 0.0f;
	_accelPerSec  = 0.0f;
	_movementPerSec  = 6.0f;
	_lateralVelocity = glm::vec3(0.0f);
	_lastAxis        = glm::vec3(0.0f);
	_skipAccel       = false;
	resetInertia();

	_offset         = glm::vec3(0.0f);
	_tunnelNeg      = glm::vec3(0.0f);
	_tunnelPos      = glm::vec3(0.0f);
	_tunnelInfinite = glm::vec3(0.0f);
	_origin         = glm::vec3(0.0f);

	_nearClip = 0.0f;
	_farClip  = 0.0f;
	_speedBlur = false;
	_speedBlurRatio = 0.0f;

	_lastEvent.clear();
	_lastEventModelName.clear();
	_lastHPChange = 0;
	_lastBulletHitDamage = 0;
	_lastBulletHitTarget = 0;
	_lastBulletHitShooter = nullptr;
	_lastBulletFiredDamage = 0;
	_lastBulletFiredTarget = 0;
	_lastFollowerHit = nullptr;
	_lastObstacleHit = nullptr;

	// The player's script object is created when it's first asked for
	// (getPlayer()), so none outlives the object manager at exit.
	_player.object.reset();
}

void SwoopMinigame::initFollower(MinigameFollower &follower, const MinigameFollowerDesc &desc,
                                 MinigameObjectKind kind, size_t index) {

	follower.desc = desc;
	follower.object = std::make_unique<MinigameObject>(kind, index, followerName(desc));

	follower.hitPoints    = desc.hitPoints;
	follower.maxHitPoints = desc.maxHitPoints;
	follower.hadHitPoints = desc.hitPoints > 0;
	follower.alive        = true;
	follower.sphereRadius = desc.sphereRadius;
	follower.numLoops     = desc.numLoops;

	follower.gunBanks.clear();
	for (const MinigameGunBankDesc &bank : desc.gunBanks) {
		MinigameGunBank state;
		state.desc = bank;
		follower.gunBanks.push_back(state);
	}
}

void SwoopMinigame::start(const MinigameDesc &desc, const std::vector<Common::UString> &obstacleNames) {
	reset();

	_desc = desc;
	_active = true;

	initFollower(_player, desc.player, kMinigameObjectPlayer, 0);

	for (size_t i = 0; i < desc.enemies.size(); ++i) {
		_enemies.push_back(std::make_unique<MinigameFollower>());
		initFollower(*_enemies.back(), desc.enemies[i], kMinigameObjectEnemy, i);
	}

	for (size_t i = 0; i < obstacleNames.size(); ++i) {
		std::unique_ptr<MinigameObstacle> obstacle = std::make_unique<MinigameObstacle>();

		obstacle->desc.name = obstacleNames[i];
		for (const MinigameObstacleDesc &obstacleDesc : desc.obstacles) {
			if (obstacleDesc.name.equalsIgnoreCase(obstacleNames[i])) {
				obstacle->desc = obstacleDesc;
				break;
			}
		}

		// No bounds until the runtime knows where the obstacle is.
		obstacle->boundsMin = glm::vec3( 1.0f);
		obstacle->boundsMax = glm::vec3(-1.0f);

		obstacle->object = std::make_unique<MinigameObject>(kMinigameObjectObstacle, i, obstacleNames[i]);
		_obstacles.push_back(std::move(obstacle));
	}

	_lateralAccel   = desc.lateralAccel;
	_movementPerSec = desc.movementPerSec;

	// As CSWMiniPlayer (KotOR.js MiniGamePlayer): the speed starts at 100,
	// as do the minimum and maximum unless the ARE has them; the
	// acceleration takes Accel_Secs from the minimum to the maximum.
	const float minRaw = desc.player.minSpeed;
	const float maxRaw = desc.player.maxSpeed;

	_speed    = 100.0f;
	_minSpeed = (minRaw >= 0.0f) ? minRaw : 100.0f;
	_maxSpeed = (maxRaw >= 0.0f) ? maxRaw : 100.0f;

	float accel = -1.0f;
	if (desc.player.accelSecs == 0.0f)
		accel = maxRaw - minRaw;
	else if (desc.player.accelSecs > 0.0f)
		accel = (maxRaw - minRaw) / desc.player.accelSecs;
	_accelPerSec = (accel >= 0.0f) ? accel : 0.0f;

	_offset = desc.player.startOffset;
	_origin = desc.player.startOffset;

	_tunnelNeg      = desc.player.tunnelNeg;
	_tunnelPos      = desc.player.tunnelPos;
	_tunnelInfinite = desc.player.tunnelInfinite;

	_nearClip = desc.nearClip;
	_farClip  = desc.farClip;
}

// .--- Objects

MinigameObject *SwoopMinigame::getPlayer() {
	// SWMG_GetPlayer() always has something to return.
	if (!_player.object)
		_player.object = std::make_unique<MinigameObject>(kMinigameObjectPlayer, 0, "");

	return _player.object.get();
}

MinigameObject *SwoopMinigame::getEnemy(size_t index) {
	return (index < _enemies.size()) ? _enemies[index]->object.get() : nullptr;
}

MinigameObject *SwoopMinigame::getObstacle(size_t index) {
	return (index < _obstacles.size()) ? _obstacles[index]->object.get() : nullptr;
}

MinigameFollower *SwoopMinigame::getEnemyState(size_t index) {
	return (index < _enemies.size()) ? _enemies[index].get() : nullptr;
}

MinigameObstacle *SwoopMinigame::getObstacleState(size_t index) {
	return (index < _obstacles.size()) ? _obstacles[index].get() : nullptr;
}

MinigameObject *SwoopMinigame::getObjectByName(const Common::UString &name) {
	if (name.empty())
		return nullptr;

	for (std::unique_ptr<MinigameObstacle> &obstacle : _obstacles)
		if (obstacle->object->getTag().equalsIgnoreCase(name))
			return obstacle->object.get();

	for (std::unique_ptr<MinigameFollower> &enemy : _enemies)
		if (enemy->object->getTag().equalsIgnoreCase(name))
			return enemy->object.get();

	if (_player.object && _player.object->getTag().equalsIgnoreCase(name))
		return _player.object.get();

	return nullptr;
}

MinigameObject *SwoopMinigame::toMinigameObject(Aurora::NWScript::Object *object) {
	MinigameObject *minigameObject = dynamic_cast<MinigameObject *>(object);
	if (!minigameObject)
		return nullptr;

	// Only objects of the current minigame.
	switch (minigameObject->getMinigameKind()) {
		case kMinigameObjectPlayer:
			return (minigameObject == _player.object.get()) ? minigameObject : nullptr;

		case kMinigameObjectEnemy:
			return (getEnemy(minigameObject->getMinigameIndex()) == minigameObject) ? minigameObject : nullptr;

		case kMinigameObjectObstacle:
			return (getObstacle(minigameObject->getMinigameIndex()) == minigameObject) ? minigameObject : nullptr;
	}

	return nullptr;
}

MinigameFollower *SwoopMinigame::getFollower(Aurora::NWScript::Object *object) {
	MinigameObject *minigameObject = toMinigameObject(object);
	if (!minigameObject)
		return nullptr;

	if (minigameObject->getMinigameKind() == kMinigameObjectPlayer)
		return &_player;
	if (minigameObject->getMinigameKind() == kMinigameObjectEnemy)
		return getEnemyState(minigameObject->getMinigameIndex());

	return nullptr;
}

MinigameObstacle *SwoopMinigame::getObstacleOf(Aurora::NWScript::Object *object) {
	MinigameObject *minigameObject = toMinigameObject(object);
	if (!minigameObject || (minigameObject->getMinigameKind() != kMinigameObjectObstacle))
		return nullptr;

	return getObstacleState(minigameObject->getMinigameIndex());
}

Common::UString SwoopMinigame::getObjectName(Aurora::NWScript::Object *object) {
	MinigameObject *minigameObject = toMinigameObject(object);
	if (minigameObject)
		return minigameObject->getTag();

	Object *kotorObject = ObjectContainer::toObject(object);
	return kotorObject ? kotorObject->getTag() : Common::UString();
}

bool SwoopMinigame::isTrigger(Aurora::NWScript::Object *object) {
	MinigameObject *minigameObject = toMinigameObject(object);
	if (!minigameObject || (minigameObject->getMinigameKind() != kMinigameObjectEnemy))
		return false;

	MinigameFollower *enemy = getEnemyState(minigameObject->getMinigameIndex());
	return enemy && enemy->desc.trigger;
}

const MinigameScripts *SwoopMinigame::getScripts(MinigameObject &object) {
	switch (object.getMinigameKind()) {
		case kMinigameObjectPlayer:
			return &_player.desc.scripts;

		case kMinigameObjectEnemy: {
			MinigameFollower *enemy = getEnemyState(object.getMinigameIndex());
			return enemy ? &enemy->desc.scripts : nullptr;
		}

		case kMinigameObjectObstacle: {
			MinigameObstacle *obstacle = getObstacleState(object.getMinigameIndex());
			return obstacle ? &obstacle->desc.scripts : nullptr;
		}
	}

	return nullptr;
}

// '---

// .--- Per-frame simulation

void SwoopMinigame::step(float dt) {
	if (!_active || (dt <= 0.0f))
		return;

	auto tickFollower = [dt](MinigameFollower &follower) {
		follower.invulnerability = std::max(0.0f, follower.invulnerability - dt);

		for (MinigameGunBank &bank : follower.gunBanks)
			bank.fireTimer = std::max(0.0f, bank.fireTimer - dt);
	};

	tickFollower(_player);
	for (std::unique_ptr<MinigameFollower> &enemy : _enemies)
		tickFollower(*enemy);

	for (std::unique_ptr<MinigameObstacle> &obstacle : _obstacles)
		obstacle->invulnerability = std::max(0.0f, obstacle->invulnerability - dt);

	movePlayer(dt);
	moveBullets(dt);

	checkDeath(_player);
	for (std::unique_ptr<MinigameFollower> &enemy : _enemies)
		checkDeath(*enemy);
}

void SwoopMinigame::movePlayer(float dt) {
	if (!_player.alive)
		return;

	glm::vec3 offset = _offset;

	if (isSwoop()) {
		// CSWMiniPlayer::Control (KotOR.js applyAutoAcceleration): the speed
		// moves towards the maximum, up or down, by the acceleration. The
		// track's animation carries the player forward; the offset is only
		// the steering within the tunnel.
		if (!_skipAccel && (_speed != _maxSpeed)) {
			const float step = _accelPerSec * dt;
			if (_speed > _maxSpeed)
				_speed = std::max(_speed - step, _maxSpeed);
			else
				_speed = std::min(_speed + step, _maxSpeed);
		}

		glm::vec3 axis(0.0f);
		if (_input.left)
			axis.x -= 1.0f;
		if (_input.right)
			axis.x += 1.0f;

		_skipAccel = false;

		offset += steer(axis, dt);

	} else if (_desc.type == kMinigameTypeTurret) {
		// KotOR.js MiniGame.updateAxis: the turret turns with the same
		// easing as a swoop steers (MovementPerSec in degrees a second),
		// left/right around Z and up/down around X.
		float horizontal = 0.0f, vertical = 0.0f;
		if (_input.left)
			horizontal -= 1.0f;
		if (_input.right)
			horizontal += 1.0f;
		if (_input.up)
			vertical += 1.0f;
		if (_input.down)
			vertical -= 1.0f;

		if (_reverseVertical)
			vertical = -vertical;

		offset += steer(glm::vec3(vertical, 0.0f, -horizontal), dt);

		// KotOR.js MiniGame.updateMouse: up to MovementPerSec along the
		// ARE's mouse axes (1/2/3: X/Y/Z, negative: reversed).
		auto clampAxis = [](float v) { return std::max(-1.0f, std::min(1.0f, v / kMousePollScale)); };

		const float mouseX = clampAxis(_mouseMotion.x);
		const float mouseY = clampAxis(_mouseMotion.y) * (_reverseVertical ? -1.0f : 1.0f);
		const float scale  = _movementPerSec * dt;

		auto applyMouse = [&](int axis, float amount) {
			const int which = std::abs(axis);
			if ((which < 1) || (which > 3) || (amount == 0.0f))
				return;

			offset[which - 1] -= ((axis < 0) ? -amount : amount) * scale;
		};

		applyMouse(_desc.mouseAxisX * (_desc.mouseFlipX ? -1 : 1), mouseX);
		applyMouse(_desc.mouseAxisY * (_desc.mouseFlipY ? -1 : 1), mouseY);
	}

	_mouseMotion = glm::vec2(0.0f);

	setPlayerOffset(offset);
}

float SwoopMinigame::getTrackRate() const {
	return std::max(0.0f, _speed) * 0.01f;
}

void SwoopMinigame::applyInertia(const glm::vec3 &hookPosition, const glm::mat3 &hookOrientation, float dt) {
	if (!_active || !isSwoop() || !_desc.useInertia || (dt <= 0.0f))
		return;

	// The first sample has no velocity yet, the second no change of it:
	// the swoop doesn't jolt as the race starts.
	if (_inertiaFrames < 2) {
		if (_inertiaFrames == 1)
			_hookVelocity = (hookPosition - _inertiaHook) / dt;

		_inertiaHook = hookPosition;
		_inertiaFrames++;
		return;
	}

	const glm::vec3 velocity = (hookPosition - _inertiaHook) / dt;

	glm::vec3 change = _hookVelocity - velocity;

	if ((_desc.bumpPlane >= 1) && (_desc.bumpPlane <= 3)) {
		glm::vec3 normal = hookOrientation[_desc.bumpPlane - 1];
		if (glm::length(normal) > 0.0f) {
			normal = glm::normalize(normal);
			change -= normal * glm::dot(change, normal);
		}
	}

	_hookVelocity = velocity;
	_inertiaHook  = hookPosition;

	_lateralVelocity += glm::inverse(hookOrientation) * change;
}

void SwoopMinigame::resetInertia() {
	_inertiaFrames = 0;
	_inertiaHook   = glm::vec3(0.0f);
	_hookVelocity  = glm::vec3(0.0f);
}

glm::vec3 SwoopMinigame::steer(const glm::vec3 &axis, float dt) {
	// KotOR.js MiniGame.axisAcceleration, RK4 on the sideways velocity v and
	// the distance moved p: v' = A * axis - (A / MovementPerSec) * v, p' = v.
	// Steps are kept short; a long frame would make it unstable.
	const float accel = _lateralAccel;
	const float damp  = (_movementPerSec > 0.0f) ? (accel / _movementPerSec) : 0.0f;

	auto velocityChange = [&](const glm::vec3 &velocity, const glm::vec3 &input) {
		return accel * input - damp * velocity;
	};

	glm::vec3 moved(0.0f);

	const int steps = std::max(1, static_cast<int>(std::ceil(dt / 0.02f)));
	const float h = dt / steps;

	for (int i = 0; i < steps; i++) {
		// The input eases from last frame's to this one's over the frame.
		const float t0 = static_cast<float>(i) / steps;
		const float t1 = static_cast<float>(i + 1) / steps;
		const glm::vec3 a0 = _lastAxis + (axis - _lastAxis) * t0;
		const glm::vec3 a1 = _lastAxis + (axis - _lastAxis) * t1;
		const glm::vec3 am = (a0 + a1) * 0.5f;

		const glm::vec3 &v0 = _lateralVelocity;

		const glm::vec3 k1v = velocityChange(v0, a0) * h;
		const glm::vec3 k1p = v0 * h;
		const glm::vec3 k2v = velocityChange(v0 + k1v * 0.5f, am) * h;
		const glm::vec3 k2p = (v0 + k1v * 0.5f) * h;
		const glm::vec3 k3v = velocityChange(v0 + k2v * 0.5f, am) * h;
		const glm::vec3 k3p = (v0 + k2v * 0.5f) * h;
		const glm::vec3 k4v = velocityChange(v0 + k3v, a1) * h;
		const glm::vec3 k4p = (v0 + k3v) * h;

		moved            += (k1p + 2.0f * k2p + 2.0f * k3p + k4p) / 6.0f;
		_lateralVelocity += (k1v + 2.0f * k2v + 2.0f * k3v + k4v) / 6.0f;
	}

	_lastAxis = axis;
	return moved;
}

void SwoopMinigame::moveBullets(float dt) {
	for (std::list<MinigameBullet>::iterator b = _bullets.begin(); b != _bullets.end(); ) {
		if (b->spent) {
			b = _bullets.erase(b);
			continue;
		}

		b->age += dt;
		if (b->age >= b->lifespan) {
			b = _bullets.erase(b);
			continue;
		}

		b->previous  = b->position;
		b->position += b->direction * (b->speed * dt);
		++b;
	}
}

void SwoopMinigame::setFollowerPose(MinigameObject &object, const glm::vec3 &position, const glm::vec3 &forward,
                                    const glm::mat3 &orientation) {
	MinigameFollower *follower = getFollower(&object);
	if (!follower)
		return;

	follower->lastPosition = follower->hasPosition ? follower->position : position;
	follower->position     = position;
	follower->hasPosition  = true;

	if (glm::length(forward) > 0.0f)
		follower->forward = glm::normalize(forward);

	follower->orientation = orientation;

	object.setPosition(position.x, position.y, position.z);
}

void SwoopMinigame::setObstacleBounds(size_t index, const glm::vec3 &min, const glm::vec3 &max) {
	MinigameObstacle *obstacle = getObstacleState(index);
	if (!obstacle)
		return;

	obstacle->boundsMin = min;
	obstacle->boundsMax = max;

	const glm::vec3 center = (min + max) * 0.5f;
	obstacle->object->setPosition(center.x, center.y, center.z);
}

glm::vec3 SwoopMinigame::collisionPoint(const glm::vec3 &position) const {
	// A swoop race runs on the track plane: what matters is where along the
	// track and how far to the side, not at which height the models sit.
	if (isSwoop())
		return glm::vec3(position.x, position.y, 0.0f);

	return position;
}

std::vector<MinigameHit> SwoopMinigame::detectHits() {
	std::vector<MinigameHit> hits;
	if (!_active)
		return hits;

	if (_player.alive && _player.hasPosition) {
		const glm::vec3 from = collisionPoint(_player.lastPosition);
		const glm::vec3 to   = collisionPoint(_player.position);
		const float radius   = followerRadius(_player);

		for (std::unique_ptr<MinigameObstacle> &obstacle : _obstacles) {
			if (!hasBounds(*obstacle))
				continue;

			glm::vec3 min = obstacle->boundsMin, max = obstacle->boundsMax;
			if (isSwoop()) {
				min.z = -1.0f;
				max.z =  1.0f;
			}

			const bool touching = segmentHitsBox(from, to, min, max, radius);
			const MinigameObject *other = obstacle->object.get();

			if (!touching) {
				_player.contacts.erase(other);
			} else if (_player.contacts.insert(other).second) {
				MinigameHit hit;
				hit.type    = MinigameHit::kFollowerHitObstacle;
				hit.subject = _player.object.get();
				hit.other   = obstacle->object.get();
				hits.push_back(hit);
			}
		}

		// KotOR.js only lets the player bump into enemies (and triggers) in a race.
		if (isSwoop())
			bumpEnemies(hits);
	}

	// Player bullets hit enemies, enemy bullets hit the player.
	for (MinigameBullet &bullet : _bullets) {
		if (bullet.spent || !bullet.shooter)
			continue;

		const glm::vec3 &from = bullet.previous;
		const glm::vec3 &to   = bullet.position;

		auto test = [&](MinigameFollower &target) {
			if (!target.alive || !target.hasPosition || (target.object.get() == bullet.shooter))
				return false;

			if (!segmentHitsSphere(from, to, target.position, followerRadius(target)))
				return false;

			bullet.spent = true;

			MinigameHit hit;
			hit.type    = MinigameHit::kBulletHitFollower;
			hit.subject = target.object.get();
			hit.bullet  = bullet;
			hits.push_back(hit);
			return true;
		};

		if (bullet.shooter->getMinigameKind() == kMinigameObjectPlayer) {
			for (std::unique_ptr<MinigameFollower> &enemy : _enemies)
				if (!enemy->desc.trigger && test(*enemy))
					break;
		} else {
			test(_player);
		}
	}

	return hits;
}

void SwoopMinigame::bumpEnemies(std::vector<MinigameHit> &hits) {
	// CSWMiniPlayer::DoFollowerHitCheck, as KotOR.js has it: the player and
	// an enemy touch if their relative motion this frame passes within the
	// sum of their radii. A trigger is only reported. Without DoBumping,
	// enemies are passed through; with it, the player is pushed out of them,
	// sideways on the bump plane, and the scripts run (on the first pass).
	const float playerRadius = followerRadius(_player);

	glm::vec3 normal(0.0f);
	if ((_desc.bumpPlane >= 1) && (_desc.bumpPlane <= 3))
		normal = _player.orientation[_desc.bumpPlane - 1];
	if (glm::length(normal) > 0.0f)
		normal = glm::normalize(normal);

	for (int pass = 0; pass < kBumpPasses; ++pass) {
		const bool firstPass = pass == 0;

		const glm::vec3 playerFrom = collisionPoint(_player.lastPosition);
		const glm::vec3 playerTo   = collisionPoint(_player.position);

		glm::vec3 push(0.0f);
		int count = 0;

		for (std::unique_ptr<MinigameFollower> &enemy : _enemies) {
			const MinigameObject *other = enemy->object.get();
			if (!enemy->alive || !enemy->hasPosition || (!enemy->desc.trigger && !_desc.doBumping)) {
				_player.contacts.erase(other);
				continue;
			}

			const glm::vec3 enemyFrom = collisionPoint(enemy->lastPosition);
			const glm::vec3 enemyTo   = collisionPoint(enemy->position);
			const float radius = playerRadius + followerRadius(*enemy);

			const bool touching = segmentHitsSphere(playerFrom - enemyFrom, playerTo - enemyTo,
			                                        glm::vec3(0.0f), radius);

			if (enemy->desc.trigger) {
				if (!firstPass)
					continue;

				if (!touching) {
					_player.contacts.erase(other);
				} else if (_player.contacts.insert(other).second) {
					MinigameHit hit;
					hit.type    = MinigameHit::kFollowerHitFollower;
					hit.subject = _player.object.get();
					hit.other   = enemy->object.get();
					hits.push_back(hit);
				}

				continue;
			}

			// A bump is a new collision each time: the push separates them.
			_player.contacts.erase(other);
			if (!touching)
				continue;

			// The enemy, projected onto the bump plane through the player;
			// the player ends up just outside of it, away from it.
			const glm::vec3 projected = enemyTo - normal * glm::dot(normal, enemyTo - playerTo);

			glm::vec3 away = playerTo - projected;
			if (glm::length(away) > 0.0f)
				away = glm::normalize(away);

			push += projected + away * (radius + 0.1f) - playerTo;
			++count;

			if (firstPass) {
				MinigameHit hit;
				hit.type    = MinigameHit::kFollowerHitFollower;
				hit.subject = _player.object.get();
				hit.other   = enemy->object.get();
				hit.bump    = true;
				hits.push_back(hit);
			}
		}

		if (count == 0)
			break;

		push /= static_cast<float>(count);

		// The steering offset is in the frame of the player's models.
		const glm::mat3 toLocal = glm::inverse(_player.orientation);
		const glm::vec3 before = _offset;
		setPlayerOffset(_offset + toLocal * push);

		_player.position += _player.orientation * (_offset - before);
	}
}

void SwoopMinigame::bumpPlayer(int bumpDamage) {
	if (!_player.alive || (_player.invulnerability > 0.0f))
		return;

	// KotOR.js: back to the minimum speed, invulnerable for a while, no
	// acceleration next frame. The bump damage is only reported to OnDamage
	// (SWMG_GetLastHPChange); the player's hit points are the script's to take.
	_speed = _minSpeed;
	_player.invulnerability = _player.desc.invincePeriod;
	_skipAccel = true;

	_lastHPChange = -bumpDamage;

	if (_host)
		_host->playAnimation(*_player.object, kAnimationDamage, false);

	if (!runEvent(*_player.object, kMinigameScriptOnDamage))
		defaultDamage(*_player.object);
}

void SwoopMinigame::dispatchHits(const std::vector<MinigameHit> &hits) {
	bool bumped = false;
	int bumpDamage = 0;

	for (const MinigameHit &hit : hits) {
		if (!hit.subject || !_active)
			continue;

		switch (hit.type) {
			case MinigameHit::kFollowerHitObstacle:
				if (!hit.other)
					break;

				debugC(Common::kDebugEngineLogic, 1, "SWMG: \"%s\" hit obstacle \"%s\"",
				       hit.subject->getTag().c_str(), hit.other->getTag().c_str());

				_lastObstacleHit = hit.other;
				_lastFollowerHit = hit.subject;
				if (!runEvent(*hit.subject, kMinigameScriptOnHitObstacle))
					defaultObstacleHit(*hit.subject);

				_lastObstacleHit = hit.other;
				_lastFollowerHit = hit.subject;
				runEvent(*hit.other, kMinigameScriptOnHitFollower);
				break;

			case MinigameHit::kFollowerHitFollower:
				if (!hit.other)
					break;

				debugC(Common::kDebugEngineLogic, 1, "SWMG: \"%s\" hit follower \"%s\"",
				       hit.subject->getTag().c_str(), hit.other->getTag().c_str());

				if (hit.bump) {
					// The enemy takes the player's bump damage, unless invulnerable.
					MinigameFollower *enemy = getFollower(hit.other);
					if (enemy && enemy->alive) {
						if (enemy->invulnerability <= 0.0f) {
							if (_host)
								_host->playAnimation(*hit.other, kAnimationDamage, false);

							enemy->hitPoints -= _player.desc.bumpDamage;
							enemy->invulnerability = enemy->desc.invincePeriod;
						}

						bumpDamage = std::max(bumpDamage, enemy->desc.bumpDamage);
					}

					bumped = true;
				}

				_lastFollowerHit = hit.other;
				runEvent(*hit.subject, kMinigameScriptOnHitFollower);

				_lastFollowerHit = hit.subject;
				runEvent(*hit.other, kMinigameScriptOnHitFollower);
				break;

			case MinigameHit::kBulletHitFollower:
				_lastBulletHitDamage  = hit.bullet.damage;
				_lastBulletHitTarget  = hit.bullet.targetType;
				_lastBulletHitShooter = hit.bullet.shooter;

				if (!runEvent(*hit.subject, kMinigameScriptOnHitBullet))
					defaultBulletHit(*hit.subject);
				break;
		}
	}

	if (bumped && _active)
		bumpPlayer(bumpDamage);
}

std::vector<MinigameFireRequest> SwoopMinigame::getEnemyFireRequests() {
	std::vector<MinigameFireRequest> requests;
	if (!_active || !_player.alive || !_player.hasPosition)
		return requests;

	for (std::unique_ptr<MinigameFollower> &enemy : _enemies) {
		if (!enemy->alive || !enemy->hasPosition || enemy->desc.trigger)
			continue;

		for (size_t i = 0; i < enemy->gunBanks.size(); ++i) {
			MinigameGunBank &bank = enemy->gunBanks[i];

			// Only targeting banks (with a Sensing_Radius) fire on their own (KotOR.js).
			bank.targeting = isInSensingRange(bank, enemy->position, enemy->forward);

			if (bank.targeting && (bank.fireTimer <= 0.0f)) {
				MinigameFireRequest request;
				request.shooter = enemy->object.get();
				request.bank    = i;
				requests.push_back(request);
			}
		}
	}

	return requests;
}

glm::vec3 SwoopMinigame::getTargetAimPoint(const MinigameFollower &follower) const {
	return follower.position + follower.orientation * follower.desc.targetOffset;
}

bool SwoopMinigame::isInSensingRange(const MinigameGunBank &bank, const glm::vec3 &origin,
                                     const glm::vec3 &forward) const {

	const float radius = bank.desc.sensingRadius;
	if ((radius <= 0.0f) || !_player.alive || !_player.hasPosition)
		return false;

	const glm::vec3 toTarget = getTargetAimPoint(_player) - origin;
	const float distance = glm::length(toTarget);
	if (distance > radius)
		return false;

	// The fire cone; a spread of 0 (or -1) doesn't limit.
	const float hSpread = bank.desc.horizontalSpread;
	const float vSpread = bank.desc.verticalSpread;
	if (((hSpread <= 0.0f) && (vSpread <= 0.0f)) || (glm::length(forward) <= 0.0f) || (distance <= 0.0f))
		return true;

	const glm::vec3 front = glm::normalize(forward);

	glm::vec3 right = glm::cross(front, glm::vec3(0.0f, 0.0f, 1.0f));
	if (glm::length(right) < 1e-4f)
		right = glm::cross(front, glm::vec3(1.0f, 0.0f, 0.0f));
	right = glm::normalize(right);

	const glm::vec3 up = glm::normalize(glm::cross(right, front));
	const glm::vec3 direction = toTarget / distance;

	const float ahead = glm::dot(direction, front);
	if (ahead <= 0.0f)
		return false;

	if ((hSpread > 0.0f) && (std::fabs(Common::rad2deg(std::atan2(glm::dot(direction, right), ahead))) > hSpread))
		return false;
	if ((vSpread > 0.0f) && (std::fabs(Common::rad2deg(std::atan2(glm::dot(direction, up), ahead))) > vSpread))
		return false;

	return true;
}

glm::vec3 SwoopMinigame::aimWithInaccuracy(const glm::vec3 &origin, glm::vec3 aimPoint,
                                           const glm::vec3 &jitter, float radius) {

	glm::vec3 direction = aimPoint - origin;
	if (glm::length(direction) <= 0.0f)
		return glm::vec3(0.0f);

	direction = glm::normalize(direction);

	if ((radius > 0.0f) && (glm::length(jitter) > 0.0f)) {
		glm::vec3 offset = glm::normalize(jitter) * radius;
		offset -= direction * glm::dot(offset, direction);

		aimPoint += offset;
		if (glm::length(aimPoint - origin) > 0.0f)
			direction = glm::normalize(aimPoint - origin);
	}

	return direction;
}

glm::vec3 SwoopMinigame::getFireDirection(MinigameObject &shooter, size_t bankIndex, const glm::vec3 &origin) {
	MinigameFollower *follower = getFollower(&shooter);
	if (!follower)
		return glm::vec3(0.0f, 1.0f, 0.0f);

	// KotOR.js FireGunCallback: a targeting bank aims at the player; others
	// fire along their bullet hook, the follower's forward here.
	if ((shooter.getMinigameKind() == kMinigameObjectEnemy) && (bankIndex < follower->gunBanks.size()) &&
	    (follower->gunBanks[bankIndex].desc.sensingRadius > 0.0f) && _player.alive && _player.hasPosition) {

		const float inaccuracy = follower->gunBanks[bankIndex].desc.inaccuracy;

		glm::vec3 jitter(0.0f);
		if (inaccuracy > 0.0f)
			jitter = glm::vec3(RNG.getNext(-1.0f, 1.0f), RNG.getNext(-1.0f, 1.0f), RNG.getNext(-1.0f, 1.0f));

		const glm::vec3 direction = aimWithInaccuracy(origin, getTargetAimPoint(_player), jitter,
		                                              followerRadius(_player) * inaccuracy);
		if (glm::length(direction) > 0.0f)
			return direction;
	}

	return follower->forward;
}

bool SwoopMinigame::fire(MinigameObject &shooter, size_t bankIndex, const glm::vec3 &origin,
                         const glm::vec3 &direction) {

	MinigameFollower *follower = getFollower(&shooter);
	if (!follower || !follower->alive || (bankIndex >= follower->gunBanks.size()))
		return false;

	MinigameGunBank &bank = follower->gunBanks[bankIndex];
	if (bank.fireTimer > 0.0f)
		return false;

	bank.fireTimer = bank.desc.bullet.rateOfFire;

	_lastBulletFiredDamage = bank.desc.bullet.damage;
	_lastBulletFiredTarget = bank.desc.bullet.targetType;

	if (_host && !bank.desc.fireSound.empty())
		_host->playSound(bank.desc.fireSound, &shooter);

	if ((bank.desc.bullet.speed <= 0.0f) || (bank.desc.bullet.lifespan <= 0.0f) ||
	    (glm::length(direction) <= 0.0f))
		return true;

	MinigameBullet bullet;
	bullet.id         = _nextBulletID++;
	bullet.shooter    = &shooter;
	bullet.bank       = bankIndex;
	bullet.position   = origin;
	bullet.previous   = origin;
	bullet.direction  = glm::normalize(direction);
	bullet.speed      = bank.desc.bullet.speed;
	bullet.lifespan   = bank.desc.bullet.lifespan;
	bullet.damage     = bank.desc.bullet.damage;
	bullet.targetType = bank.desc.bullet.targetType;

	_bullets.push_back(bullet);
	return true;
}

// '---

// .--- Script events

bool SwoopMinigame::runEvent(MinigameObject &object, MinigameScript script) {
	const MinigameScripts *scripts = getScripts(object);
	if (!scripts || (script < 0) || (script >= kMinigameScriptMAX))
		return false;

	const Common::UString &resRef = (*scripts)[script];
	if (resRef.empty())
		return false;

	if (_host)
		_host->runScript(resRef, object);

	return true;
}

void SwoopMinigame::runCreateEvents() {
	for (size_t i = 0; i < _enemies.size(); ++i)
		runEvent(*_enemies[i]->object, kMinigameScriptOnCreate);

	for (size_t i = 0; i < _obstacles.size(); ++i)
		runEvent(*_obstacles[i]->object, kMinigameScriptOnCreate);

	runEvent(*_player.object, kMinigameScriptOnCreate);
}

void SwoopMinigame::runHeartbeats() {
	if (!_active)
		return;

	runEvent(*_player.object, kMinigameScriptOnHeartbeat);

	for (size_t i = 0; i < _enemies.size() && _active; ++i)
		if (_enemies[i]->alive)
			runEvent(*_enemies[i]->object, kMinigameScriptOnHeartbeat);

	for (size_t i = 0; i < _obstacles.size() && _active; ++i)
		runEvent(*_obstacles[i]->object, kMinigameScriptOnHeartbeat);
}

void SwoopMinigame::onTrackLoop(MinigameObject &follower) {
	runEvent(follower, kMinigameScriptOnTrackLoop);
}

bool SwoopMinigame::onAnimEvent(MinigameObject &follower, const Common::UString &event,
                                const Common::UString &modelName) {

	// KotOR.js handleAnimPlayEvent: the event's name after "custom_".
	static const size_t kPrefixLength = 7;
	if ((event.size() <= kPrefixLength) || !event.toLower().beginsWith("custom_"))
		return false;

	setLastAnimEvent(event.substr(event.getPosition(kPrefixLength), event.end()), modelName);
	runEvent(follower, kMinigameScriptOnAnimEvent);
	return true;
}

void SwoopMinigame::onAccelerate() {
	runEvent(*_player.object, kMinigameScriptOnAccelerate);
}

void SwoopMinigame::onBrake() {
	runEvent(*_player.object, kMinigameScriptOnBrake);
}

void SwoopMinigame::onFire(MinigameObject &shooter) {
	runEvent(shooter, kMinigameScriptOnFire);
}

void SwoopMinigame::playAnimation(MinigameObject &object, const Common::UString &animation, bool loop) {
	if (_host && !animation.empty())
		_host->playAnimation(object, animation, loop);
}

void SwoopMinigame::removeAnimation(MinigameObject &object, const Common::UString &animation) {
	if (_host && !animation.empty())
		_host->removeAnimation(object, animation);
}

// '---

// .--- Default behaviour

void SwoopMinigame::defaultBulletHit(MinigameObject &self) {
	damage(self, _lastBulletHitDamage);
}

void SwoopMinigame::defaultObstacleHit(MinigameObject &self) {
	MinigameFollower *follower = getFollower(&self);
	if (follower && (follower->desc.bumpDamage > 0))
		damage(self, follower->desc.bumpDamage);
}

void SwoopMinigame::defaultDamage(MinigameObject &self) {
	if (MinigameFollower *follower = getFollower(&self))
		checkDeath(*follower);
}

void SwoopMinigame::defaultDeath(MinigameObject &self) {
	MinigameFollower *follower = getFollower(&self);
	if (follower) {
		follower->alive = false;
		follower->hitPoints = std::min(follower->hitPoints, 0);
	}

	if (_host) {
		_host->playAnimation(self, kAnimationDie, false);
		_host->onDeath(self);

		if (follower && !follower->desc.deathSound.empty())
			_host->playSound(follower->desc.deathSound, &self);
	}
}

void SwoopMinigame::damage(MinigameObject &self, int amount) {
	MinigameFollower *follower = getFollower(&self);
	if (!follower || !follower->alive || (amount <= 0))
		return;

	if (follower->invulnerability > 0.0f)
		return;

	follower->hitPoints -= amount;
	_lastHPChange = -amount;

	if (_host)
		_host->playAnimation(self, kAnimationDamage, false);

	if (!runEvent(self, kMinigameScriptOnDamage))
		defaultDamage(self);

	checkDeath(*follower);
}

void SwoopMinigame::checkDeath(MinigameFollower &follower) {
	if (follower.hitPoints > 0)
		follower.hadHitPoints = true;

	if (!follower.alive || !follower.hadHitPoints || (follower.hitPoints > 0))
		return;

	follower.alive = false;

	debugC(Common::kDebugEngineLogic, 1, "SWMG: \"%s\" died", follower.object->getTag().c_str());

	if (!runEvent(*follower.object, kMinigameScriptOnDeath))
		defaultDeath(*follower.object);
}

// '---

// .--- Player movement

void SwoopMinigame::setPlayerOffset(const glm::vec3 &offset) {
	for (int axis = 0; axis < 3; ++axis)
		_offset[axis] = clampToTunnel(offset[axis], _origin[axis], _tunnelNeg[axis], _tunnelPos[axis],
		                              _tunnelInfinite[axis] != 0.0f, _desc.type == kMinigameTypeTurret);
}

void SwoopMinigame::setTunnelPos(const glm::vec3 &bound) {
	_tunnelPos = bound;
	setPlayerOffset(_offset);
}

void SwoopMinigame::setTunnelNeg(const glm::vec3 &bound) {
	_tunnelNeg = bound;
	setPlayerOffset(_offset);
}

void SwoopMinigame::setTunnelInfinite(const glm::vec3 &infinite) {
	_tunnelInfinite = infinite;
	setPlayerOffset(_offset);
}

void SwoopMinigame::setPlayerInvincibility(float seconds) {
	_player.invulnerability = std::max(0.0f, seconds);
}

float SwoopMinigame::getPlayerInvincibility() const {
	return _player.invulnerability;
}

// '---

// .--- Per-object state

int SwoopMinigame::getHitPoints(Aurora::NWScript::Object *object) {
	if (MinigameFollower *follower = getFollower(object))
		return follower->hitPoints;
	if (MinigameObstacle *obstacle = getObstacleOf(object))
		return obstacle->hitPoints;

	return 0;
}

int SwoopMinigame::getMaxHitPoints(Aurora::NWScript::Object *object) {
	if (MinigameFollower *follower = getFollower(object))
		return follower->maxHitPoints;

	return 0;
}

void SwoopMinigame::setMaxHitPoints(Aurora::NWScript::Object *object, int hp) {
	if (MinigameFollower *follower = getFollower(object))
		follower->maxHitPoints = hp;
}

int SwoopMinigame::adjustHitPoints(Aurora::NWScript::Object *object, int hp, bool absolute) {
	if (MinigameFollower *follower = getFollower(object)) {
		const int before = follower->hitPoints;

		follower->hitPoints = absolute ? hp : (follower->hitPoints + hp);
		if ((follower->maxHitPoints > 0) && (follower->hitPoints > follower->maxHitPoints))
			follower->hitPoints = follower->maxHitPoints;

		_lastHPChange = follower->hitPoints - before;
		if (follower->hitPoints > 0)
			follower->hadHitPoints = true;

		return follower->hitPoints;
	}

	if (MinigameObstacle *obstacle = getObstacleOf(object)) {
		const int before = obstacle->hitPoints;

		obstacle->hitPoints = absolute ? hp : (obstacle->hitPoints + hp);
		_lastHPChange = obstacle->hitPoints - before;

		return obstacle->hitPoints;
	}

	return 0;
}

float SwoopMinigame::getSphereRadius(Aurora::NWScript::Object *object) {
	MinigameFollower *follower = getFollower(object);
	return follower ? follower->sphereRadius : 0.0f;
}

void SwoopMinigame::setSphereRadius(Aurora::NWScript::Object *object, float radius) {
	if (MinigameFollower *follower = getFollower(object))
		follower->sphereRadius = radius;
}

int SwoopMinigame::getNumLoops(Aurora::NWScript::Object *object) {
	MinigameFollower *follower = getFollower(object);
	return follower ? follower->numLoops : 0;
}

void SwoopMinigame::setNumLoops(Aurora::NWScript::Object *object, int loops) {
	if (MinigameFollower *follower = getFollower(object))
		follower->numLoops = loops;
}

glm::vec3 SwoopMinigame::getPosition(Aurora::NWScript::Object *object) {
	if (MinigameFollower *follower = getFollower(object))
		return follower->position;

	if (MinigameObstacle *obstacle = getObstacleOf(object))
		if (hasBounds(*obstacle))
			return (obstacle->boundsMin + obstacle->boundsMax) * 0.5f;

	return glm::vec3(0.0f);
}

bool SwoopMinigame::isInvulnerable(Aurora::NWScript::Object *object) {
	if (MinigameFollower *follower = getFollower(object))
		return follower->invulnerability > 0.0f;
	if (MinigameObstacle *obstacle = getObstacleOf(object))
		return obstacle->invulnerability > 0.0f;

	return false;
}

void SwoopMinigame::startInvulnerability(Aurora::NWScript::Object *object) {
	if (MinigameFollower *follower = getFollower(object))
		follower->invulnerability = std::max(follower->invulnerability, follower->desc.invincePeriod);
}

MinigameGunBank *SwoopMinigame::getGunBank(Aurora::NWScript::Object *object, int bank) {
	MinigameFollower *follower = getFollower(object);
	if (!follower || (bank < 0) || (static_cast<size_t>(bank) >= follower->gunBanks.size()))
		return nullptr;

	return &follower->gunBanks[bank];
}

int SwoopMinigame::getGunBankCount(Aurora::NWScript::Object *object) {
	MinigameFollower *follower = getFollower(object);
	return follower ? static_cast<int>(follower->gunBanks.size()) : 0;
}

MinigameSoundSettings &SwoopMinigame::getSound(Aurora::NWScript::Object *object, int sound) {
	MinigameFollower *follower = getFollower(object);
	if (!follower) {
		_noSound = MinigameSoundSettings();
		return _noSound;
	}

	return follower->sounds[sound];
}

// '---

void SwoopMinigame::setCameraClip(float nearClip, float farClip) {
	_nearClip = nearClip;
	_farClip  = farClip;

	if (_host)
		_host->onCameraClipChanged();
}

void SwoopMinigame::setLastAnimEvent(const Common::UString &event, const Common::UString &modelName) {
	_lastEvent = event;
	_lastEventModelName = modelName;
}

} // End of namespace KotORBase

} // End of namespace Engines
