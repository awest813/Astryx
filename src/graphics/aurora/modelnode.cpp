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
 *  A node within a 3D model.
 */

#include <cassert>
#include <cmath>
#include <cstring>

#include <SDL_timer.h>

#include "external/glm/gtc/type_ptr.hpp"
#include "external/glm/gtc/matrix_transform.hpp"
#include "external/glm/gtx/matrix_decompose.hpp"

#include "src/common/util.h"
#include "src/common/maths.h"
#include "src/common/error.h"

#include "src/graphics/camera.h"
#include "src/graphics/graphics.h"

#include "src/graphics/images/txi.h"

#include "src/graphics/aurora/modelnode.h"
#include "src/graphics/aurora/textureman.h"
#include "src/graphics/aurora/texture.h"
#include "src/graphics/aurora/model.h"

#include "src/graphics/shader/materialman.h"
#include "src/graphics/shader/surfaceman.h"

#include "src/graphics/render/renderman.h"

#include "src/graphics/images/decoder.h"

namespace Graphics {

namespace Aurora {

static bool nodeComp(ModelNode *a, ModelNode *b) {
	return a->isInFrontOf(*b);
}

ModelNode::Skin::Skin() : boneMappingCount(0) {
}

ModelNode::Dangly::Dangly() : period(1.0f), tightness(1.0f), displacement(1.0f),
	data(0) {
}

ModelNode::MeshData::MeshData() : rawMesh(0), envMapMode(kModeEnvironmentBlendedUnder) {
}

ModelNode::Light::Light() : radius(0.0f), multiplier(1.0f), priority(5),
	ambientOnly(false), dynamic(false), affectDynamic(true),
	flareRadius(0.0f), generateFlare(false) {
	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
}

ModelNode::Emitter::Emitter() {
}

ModelNode::Mesh::Mesh() : shininess(1.0f), alpha(1.0f), tilefade(0), render(false),
	shadow(false), beaming(false), inheritcolor(false), rotatetexture(false),
	isTransparent(false), hasTransparencyHint(false), transparencyHint(false),
	isBackgroundGeometry(false), data(0), dangly(0), skin(0) {
	wirecolor[0] = wirecolor[1] = wirecolor[2] = 0.0f;
	ambient[0]   = ambient[1]   = ambient[2]   = 1.0f;
	diffuse[0]   = diffuse[1]   = diffuse[2]   = 1.0f;
	specular[0]  = specular[1]  = specular[2]  = 0.0f;
	selfIllum[0] = selfIllum[1] = selfIllum[2] = 0.0f;
}

ModelNode::MaterialConfiguration::MaterialConfiguration() :
		pmesh(0),
		phandles(0),
		penvmap(0),
		envmapmode(kModeEnvironmentBlendedUnder),
		textureCount(0),
		material(0),
		materialFlags(0) {
}

ModelNode::ModelNode(Model &model) :
		_model(&model),
		_parent(0),
		_attachedModel(0),
		_level(0),
		_alpha(1.0f),
		_render(false),
		_dirtyRender(true),
		_mesh(0),
		_rootStateNode(0),
		_nodeNumber(0),
		_positionBuffered(false),
		_orientationBuffered(false),
		_vertexCoordsBuffered(false) {

	_position[0] = 0.0f; _position[1] = 0.0f; _position[2] = 0.0f;
	_rotation[0] = 0.0f; _rotation[1] = 0.0f; _rotation[2] = 0.0f;

	_orientation[0] = 0.0f;
	_orientation[1] = 0.0f;
	_orientation[2] = 0.0f;
	_orientation[3] = 0.0f;

	_scale[0] = 1.0f;
	_scale[1] = 1.0f;
	_scale[2] = 1.0f;

	_positionBuffer[0] = 0.0f;
	_positionBuffer[1] = 0.0f;
	_positionBuffer[2] = 0.0f;

	_orientationBuffer[0] = 0.0f;
	_orientationBuffer[1] = 0.0f;
	_orientationBuffer[2] = 0.0f;
	_orientationBuffer[3] = 0.0f;
}

ModelNode::~ModelNode() {
	if (_mesh) {
		if (_mesh->dangly) {
			delete _mesh->dangly->data;
			delete _mesh->dangly;
		}
		if (_mesh->skin) {
			delete _mesh->skin;
		}
		if (_mesh->data) {
			delete _mesh->data;
		}
	}

	delete _mesh;
	_mesh = 0;

	delete _attachedModel;
	_attachedModel = 0;
}

ModelNode *ModelNode::getParent() {
	return _parent;
}

const ModelNode *ModelNode::getParent() const {
	return _parent;
}

void ModelNode::setParent(ModelNode *parent) {
	_parent = parent;

	if (_parent) {
		_level = parent->_level + 1;
		_parent->_children.push_back(this);
	}
}

void ModelNode::reparentTo(ModelNode *parent) {
	if (!parent || _parent == parent)
		return;

	glm::mat4 transform;

	if (_parent) {
		_parent->_children.remove(this);

		std::vector<const ModelNode *> oldToNew(getPath(_parent, parent));
		for (std::vector<const ModelNode *>::reverse_iterator n = oldToNew.rbegin(); n != oldToNew.rend(); ++n) {
			transform *= (*n)->_localTransform;
		}

		transform *= _parent->_localTransform;
	}

	transform *= _localTransform;

	glm::vec3 scale;
	glm::quat rotation;
	glm::vec3 translation;
	glm::vec3 skew;
	glm::vec4 perspective;
	glm::decompose(transform, scale, rotation, translation, skew, perspective);

	setBasePosition(translation);
	setBaseOrientation(rotation);

	parent->_children.push_back(this);

	_level = parent->_level + 1;
	_parent = parent;
}

std::list<ModelNode *> &ModelNode::getChildren() {
	return _children;
}

const Common::UString &ModelNode::getName() const {
	return _name;
}

float ModelNode::getWidth() const {
	return _boundBox.getWidth() * _model->_scale[0];
}

float ModelNode::getHeight() const {
	return _boundBox.getHeight() * _model->_scale[1];
}

float ModelNode::getDepth() const {
	return _boundBox.getDepth() * _model->_scale[2];
}

bool ModelNode::isInFrontOf(const ModelNode &node) const {
	assert(_model == node._model);

	if (_model->getType() == kModelTypeGUIFront)
		return _position[2] > node._position[2];

	return _position[2] < node._position[2];
}

void ModelNode::getPosition(float &x, float &y, float &z) const {
	x = _position[0] * _model->_scale[0];
	y = _position[1] * _model->_scale[1];
	z = _position[2] * _model->_scale[2];
}

void ModelNode::getRotation(float &x, float &y, float &z) const {
	x = _rotation[0];
	y = _rotation[1];
	z = _rotation[2];
}

void ModelNode::getOrientation(float &x, float &y, float &z, float &a) const {
	x = _orientation[0];
	y = _orientation[1];
	z = _orientation[2];
	a = _orientation[3];
}

void ModelNode::getAbsolutePosition(float &x, float &y, float &z) const {
	x = _absolutePosition[3][0] * _model->_scale[0];
	y = _absolutePosition[3][1] * _model->_scale[1];
	z = _absolutePosition[3][2] * _model->_scale[2];
}

glm::mat4 ModelNode::getAbsolutePosition() const {
	glm::mat4 absolutePosition = _absolutePosition;
	absolutePosition = glm::scale(absolutePosition, glm::vec3(_model->_scale[0], _model->_scale[1], _model->_scale[2]));

	return absolutePosition;
}

uint16_t ModelNode::getNodeNumber() const {
	return _nodeNumber;
}

void ModelNode::setPosition(float x, float y, float z) {
	lockFrameIfVisible();

	_position[0] = x / _model->_scale[0];
	_position[1] = y / _model->_scale[1];
	_position[2] = z / _model->_scale[2];

	if (_parent)
		_parent->orderChildren();

	unlockFrameIfVisible();
}

void ModelNode::setRotation(float x, float y, float z) {
	lockFrameIfVisible();

	_rotation[0] = x;
	_rotation[1] = y;
	_rotation[2] = z;

	unlockFrameIfVisible();
}

void ModelNode::setOrientation(float x, float y, float z, float a) {
	lockFrameIfVisible();

	_orientation[0] = x;
	_orientation[1] = y;
	_orientation[2] = z;
	_orientation[3] = a;

	unlockFrameIfVisible();
}

void ModelNode::move(float x, float y, float z) {
	float curX, curY, curZ;
	getPosition(curX, curY, curZ);

	setPosition(curX + x, curY + y, curZ + z);
}

void ModelNode::rotate(float x, float y, float z) {
	setRotation(_rotation[0] + x, _rotation[1] + y, _rotation[2] + z);
}

glm::vec3 ModelNode::getBasePosition() const {
	if (_positionFrames.empty())
		return glm::vec3();

	const PositionKeyFrame &pos = _positionFrames[0];

	return glm::vec3(pos.x, pos.y, pos.z);
}

glm::quat ModelNode::getBaseOrientation() const {
	if (_orientationFrames.empty())
		return glm::quat();

	const QuaternionKeyFrame &ori = _orientationFrames[0];

	return glm::quat(ori.q, ori.x, ori.y, ori.z);
}

bool ModelNode::hasPositionFrames() const {
	return !_positionFrames.empty();
}

bool ModelNode::hasOrientationFrames() const {
	return !_orientationFrames.empty();
}

void ModelNode::setBasePosition(const glm::vec3 &pos) {
	_position[0] = pos.x;
	_position[1] = pos.y;
	_position[2] = pos.z;

	_positionBuffer[0] = pos.x;
	_positionBuffer[1] = pos.y;
	_positionBuffer[2] = pos.z;

	if (_positionFrames.empty()) {
		_positionFrames.push_back(PositionKeyFrame { 0.0f, pos.x, pos.y, pos.z });
		return;
	}

	PositionKeyFrame &frame = _positionFrames[0];
	frame.x = pos.x;
	frame.y = pos.y;
	frame.z = pos.z;
}

void ModelNode::setBaseOrientation(const glm::quat &ori) {
	_orientation[0] = ori.x;
	_orientation[1] = ori.y;
	_orientation[2] = ori.z;
	_orientation[3] = Common::rad2deg(acosf(ori.w) * 2.0f);

	std::memcpy(_orientationBuffer, _orientation, 4 * sizeof(float));

	if (_orientationFrames.empty()) {
		_orientationFrames.push_back(QuaternionKeyFrame { 0.0f, ori.x, ori.y, ori.z, ori.w });
		return;
	}

	QuaternionKeyFrame &frame = _orientationFrames[0];
	frame.x = ori.x;
	frame.y = ori.y;
	frame.z = ori.z;
	frame.q = ori.w;
}

void ModelNode::inheritPosition(ModelNode &node) const {
	node._position[0] = _position[0];
	node._position[1] = _position[1];
	node._position[2] = _position[2];
}

void ModelNode::inheritOrientation(ModelNode &node) const {
	node._orientation[0] = _orientation[0];
	node._orientation[1] = _orientation[1];
	node._orientation[2] = _orientation[2];
	node._orientation[3] = _orientation[3];
}

void ModelNode::setEnvironmentMap(const Common::UString &environmentMap) {
	if (_attachedModel)
		_attachedModel->setEnvironmentMap(environmentMap);

	if (!_mesh || !_mesh->data)
		return;

	_mesh->data->envMap.clear();

	if (!environmentMap.empty()) {
		Common::UString resolved = environmentMap;
		resolved.trim();
		if (resolved.equalsIgnoreCase("default") || resolved.equalsIgnoreCase("mycubemap"))
			resolved = "CM_BareMetal";
		try {
			_mesh->data->envMap = TextureMan.get(resolved);
		} catch (...) {
			if (!resolved.equalsIgnoreCase("CM_BareMetal")) {
				try {
					_mesh->data->envMap = TextureMan.get("CM_BareMetal");
				} catch (...) {
				}
			}
		}
	}
	_mesh->data->cachedFlagsReady = true;
	_mesh->data->isSkybox = _mesh->isBackgroundGeometry ||
	                        _name.toLower().contains("sky") ||
	                        (_model && _model->getName().toLower().contains("sky"));
	_mesh->data->isWater          = false;
	_mesh->data->isWet            = false;
	_mesh->data->isDecal          = false;
	_mesh->data->additiveBlending = false;
	_mesh->data->additiveHasAlpha = false;
	_mesh->data->punchThrough     = false;
	_mesh->data->waterAlpha       = 1.0f;
	_mesh->data->waterSpeed       = 0.04f;
	_mesh->data->hasCycleAnim     = false;
	_mesh->data->cycleNumX        = 0;
	_mesh->data->cycleNumY        = 0;
	_mesh->data->cycleFps         = 10.0f;

	for (size_t t = 0; t != _mesh->data->textures.size(); ++t) {
		if (_mesh->data->textures[t].empty())
			continue;
		const Graphics::Aurora::Texture &tex = _mesh->data->textures[t].getTexture();
		const TXI::Features &feat = tex.getTXI().getFeatures();
		if (feat.blending == TXI::kBlendingAdditive) {
			_mesh->data->additiveBlending = true;
			if (tex.hasAlpha())
				_mesh->data->additiveHasAlpha = true;
		} else if (feat.blending == TXI::kBlendingPunchThrough) {
			_mesh->data->punchThrough = true;
		}
		if (t == 0) {
			if (!_mesh->data->isSkybox && _mesh->data->textures[0].getName().toLower().contains("sky"))
				_mesh->data->isSkybox = true;
			if (feat.decal)
				_mesh->data->isDecal = true;
			if (feat.waterAlpha > 0.0f && feat.waterAlpha < 0.999f)
				_mesh->data->waterAlpha = feat.waterAlpha;
			if (!feat.bumpMapTexture.empty() || feat.isBumpMap ||
			    _mesh->data->textures[0].getName().toLower().contains("wet"))
				_mesh->data->isWet = true;
		}
		if (feat.procedureType.equalsIgnoreCase("cycle") && feat.numX > 0 && feat.numY > 0) {
			_mesh->data->hasCycleAnim = true;
			_mesh->data->cycleNumX    = feat.numX;
			_mesh->data->cycleNumY    = feat.numY;
			_mesh->data->cycleFps     = (feat.fps > 0.0f) ? feat.fps : 10.0f;
		} else if (feat.procedureType.equalsIgnoreCase("water") ||
		           (t == 0 && (feat.waterWidth > 0 || feat.waterHeight > 0))) {
			_mesh->data->isWater    = true;
			_mesh->data->waterSpeed = (feat.speed > 0.0f) ? feat.speed : 0.04f;
		}
	}

	_dirtyRender = true;
}

void ModelNode::setInvisible(bool invisible) {
	_render = !invisible;
}

void ModelNode::setTextures(const std::vector<Common::UString> &textures) {
	if (!_mesh || !_mesh->data)
		return;

	lockFrameIfVisible();

	// NOTE: loadTextures() will automatically disable rendering of the node
	//       again when texture loading fails.
	_render = true;
	loadTextures(textures);

	unlockFrameIfVisible();
}

void ModelNode::setMaterial(Shader::ShaderMaterial *material) {
	_material = material;
	if (_shaderRenderable) {
		_shaderRenderable->setMaterial(_material);
	}
}

float ModelNode::getAlpha() {
	if (!_mesh) {
		return _alpha;
	} else {
		return _mesh->alpha;
	}
}

void ModelNode::setAlpha(float alpha, bool isRecursive) {
	if (!_mesh) {
		_alpha = alpha;
	} else {
		_mesh->alpha = alpha;
	}

	if (isRecursive) {
		for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c) {
			(*c)->setAlpha(alpha, true);
		}
	}
}

void ModelNode::loadTextures(const std::vector<Common::UString> &textures) {
	bool hasTexture = false;

	_mesh->data->textures.resize(textures.size());

	bool hasAlpha = true;
	bool isDecal  = true;

	Common::UString envMap;

	for (size_t t = 0; t != textures.size(); t++) {

		try {

			if (!textures[t].empty() && (textures[t] != "NULL")) {
				_mesh->data->textures[t] = TextureMan.get(textures[t]);
				if (_mesh->data->textures[t].empty())
					continue;

				hasTexture = true;

				if (!_mesh->data->textures[t].getTexture().hasAlpha())
					hasAlpha = false;
				if (_mesh->data->textures[t].getTexture().getTXI().getFeatures().alphaMean == 1.0f)
					hasAlpha = false;

				if (!_mesh->data->textures[t].getTexture().getTXI().getFeatures().decal)
					isDecal = false;

				if (!_mesh->data->textures[t].getTexture().getTXI().getFeatures().bumpyShinyTexture.empty())
					envMap = _mesh->data->textures[t].getTexture().getTXI().getFeatures().bumpyShinyTexture;
				if (!_mesh->data->textures[t].getTexture().getTXI().getFeatures().envMapTexture.empty())
					envMap = _mesh->data->textures[t].getTexture().getTXI().getFeatures().envMapTexture;
			}

		} catch (...) {
			Common::exceptionDispatcherWarning();
		}

	}

	envMap.trim();
	if (!envMap.empty()) {
		if (envMap.equalsIgnoreCase("default") || envMap.equalsIgnoreCase("mycubemap"))
			envMap = "CM_BareMetal";
		try {
			_mesh->data->envMap = TextureMan.get(envMap);
		} catch (...) {
			if (!envMap.equalsIgnoreCase("CM_BareMetal")) {
				try {
					_mesh->data->envMap = TextureMan.get("CM_BareMetal");
				} catch (...) {
					Common::exceptionDispatcherWarning();
				}
			}
		}
	}

	if (_mesh->hasTransparencyHint) {
		_mesh->isTransparent = _mesh->transparencyHint;
		if (isDecal)
			_mesh->isTransparent = true;
	} else {
		_mesh->isTransparent = hasAlpha;
	}

	_mesh->data->cachedFlagsReady = true;
	_mesh->data->isSkybox = _mesh->isBackgroundGeometry ||
	                        _name.toLower().contains("sky") ||
	                        (_model && _model->getName().toLower().contains("sky"));
	_mesh->data->isWater          = false;
	_mesh->data->isWet            = false;
	_mesh->data->isDecal          = false;
	_mesh->data->additiveBlending = false;
	_mesh->data->additiveHasAlpha = false;
	_mesh->data->punchThrough     = false;
	_mesh->data->waterAlpha       = 1.0f;
	_mesh->data->waterSpeed       = 0.04f;
	_mesh->data->hasCycleAnim     = false;
	_mesh->data->cycleNumX        = 0;
	_mesh->data->cycleNumY        = 0;
	_mesh->data->cycleFps         = 10.0f;

	for (size_t t = 0; t != _mesh->data->textures.size(); ++t) {
		if (_mesh->data->textures[t].empty())
			continue;
		const Graphics::Aurora::Texture &tex = _mesh->data->textures[t].getTexture();
		const TXI::Features &feat = tex.getTXI().getFeatures();
		if (feat.blending == TXI::kBlendingAdditive) {
			_mesh->data->additiveBlending = true;
			if (tex.hasAlpha())
				_mesh->data->additiveHasAlpha = true;
		} else if (feat.blending == TXI::kBlendingPunchThrough) {
			_mesh->data->punchThrough = true;
		}
		if (t == 0) {
			if (!_mesh->data->isSkybox && _mesh->data->textures[0].getName().toLower().contains("sky"))
				_mesh->data->isSkybox = true;
			if (feat.decal)
				_mesh->data->isDecal = true;
			if (feat.waterAlpha > 0.0f && feat.waterAlpha < 0.999f)
				_mesh->data->waterAlpha = feat.waterAlpha;
			if (!feat.bumpMapTexture.empty() || feat.isBumpMap ||
			    _mesh->data->textures[0].getName().toLower().contains("wet"))
				_mesh->data->isWet = true;
		}
		if (feat.procedureType.equalsIgnoreCase("cycle") && feat.numX > 0 && feat.numY > 0) {
			_mesh->data->hasCycleAnim = true;
			_mesh->data->cycleNumX    = feat.numX;
			_mesh->data->cycleNumY    = feat.numY;
			_mesh->data->cycleFps     = (feat.fps > 0.0f) ? feat.fps : 10.0f;
		} else if (feat.procedureType.equalsIgnoreCase("water") ||
		           (t == 0 && (feat.waterWidth > 0 || feat.waterHeight > 0))) {
			_mesh->data->isWater    = true;
			_mesh->data->waterSpeed = (feat.speed > 0.0f) ? feat.speed : 0.04f;
		}
	}

	_dirtyRender = true;
	// If the node has no actual texture, we just assume
	// that the geometry shouldn't be rendered.
	if (!hasTexture)
		_render = false;
}

void ModelNode::createBound() {
	_boundBox.clear();

	if (!_mesh || !_mesh->data)
		return;

	VertexBuffer *vertexBuffer = _mesh->data->rawMesh->getVertexBuffer();

	const VertexDecl &vertexDecl = vertexBuffer->getVertexDecl();
	for (VertexDecl::const_iterator vA = vertexDecl.begin(); vA != vertexDecl.end(); ++vA) {
		if (vA->pointer) {
			if ((vA->index != VPOSITION) || (vA->type != GL_FLOAT))
				continue;

			const uint32_t stride = MAX<uint32_t>(vA->size, vA->stride / sizeof(float));

			const float *vertexData = reinterpret_cast<const float *>(vA->pointer);

			const float *vX = vertexData + 0;
			const float *vY = vertexData + 1;
			const float *vZ = vertexData + 2;

			for (uint32_t v = 0; v < vertexBuffer->getCount(); v++)
				_boundBox.add(vX[v * stride], vY[v * stride], vZ[v * stride]);
		}
	}

	createCenter();
}

void ModelNode::createCenter() {

	float minX, minY, minZ, maxX, maxY, maxZ;
	_boundBox.getMin(minX, minY, minZ);
	_boundBox.getMax(maxX, maxY, maxZ);

	_center[0] = minX + ((maxX - minX) / 2.0f);
	_center[1] = minY + ((maxY - minY) / 2.0f);
	_center[2] = minZ + ((maxZ - minZ) / 2.0f);
}

const Common::BoundingBox &ModelNode::getAbsoluteBound() const {
	return _absoluteBoundBox;
}

void ModelNode::createAbsoluteBound() {
	Common::BoundingBox bound;

	createAbsoluteBound(bound);
}

void ModelNode::createAbsoluteBound(Common::BoundingBox parentPosition) {
	// Transform by our position/orientation/rotation
	parentPosition.translate(_position[0], _position[1], _position[2]);
	parentPosition.rotate(_orientation[3], _orientation[0], _orientation[1], _orientation[2]);

	parentPosition.rotate(_rotation[0], 1.0f, 0.0f, 0.0f);
	parentPosition.rotate(_rotation[1], 0.0f, 1.0f, 0.0f);
	parentPosition.rotate(_rotation[2], 0.0f, 0.0f, 1.0f);

	parentPosition.scale(_scale[0], _scale[1], _scale[2]);

	// That's our absolute position
	_absolutePosition = parentPosition.getOrigin();


	// Add our bounding box, creating the absolute bounding box
	_absoluteBoundBox = parentPosition;
	_absoluteBoundBox.add(_boundBox);

	// If this node is empty, add the root state node
	if (_boundBox.empty()) {
		ModelNode *rootStateNode = _model->getNode("", _name);
		if (rootStateNode)
			_absoluteBoundBox.add(rootStateNode->_boundBox);
	}

	_absoluteBoundBox.absolutize();

	// Recurse into the children
	for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c) {
		(*c)->createAbsoluteBound(parentPosition);

		_absoluteBoundBox.add((*c)->getAbsoluteBound());
	}

	if (_attachedModel) {
		glm::mat4 modelPosition = _absoluteBoundBox.getOrigin();

		modelPosition = glm::translate(modelPosition, glm::vec3(_attachedModel->_position[0],
		                                                        _attachedModel->_position[1],
		                                                        _attachedModel->_position[2]));

		if (_attachedModel->_orientation[0] != 0 ||
				_attachedModel->_orientation[1] != 0 ||
				_attachedModel->_orientation[2] != 0)
			modelPosition = glm::rotate(modelPosition,
					Common::deg2rad(_attachedModel->_orientation[3]),
					glm::vec3(_attachedModel->_orientation[0],
					          _attachedModel->_orientation[1],
					          _attachedModel->_orientation[2]));

		modelPosition = glm::scale(modelPosition, glm::vec3(_attachedModel->_scale[0],
		                                                    _attachedModel->_scale[1],
		                                                    _attachedModel->_scale[2]));


		/**
		 * @todo So this is a great big dirty hack to keep relative positioning
		 * in place for rendering purposes, while still allowing bounding volumes
		 * to be properly created.
		 * This should be replaced by a _globalTransform / _localTransform system
		 * one day.
		 */
		glm::mat4 apos = _attachedModel->_absolutePosition;  // Hack part A.
		_attachedModel->_absolutePosition = modelPosition;
		_attachedModel->createBound();

		_absoluteBoundBox.add(_attachedModel->_absoluteBoundBox);
		_attachedModel->_absolutePosition = apos;  // Hack part B.
	}
}

void ModelNode::orderChildren() {
	_children.sort(nodeComp);

	// Order the children's children
	for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c)
		(*c)->orderChildren();
}

void ModelNode::renderGeometry(ModelNode::Mesh &mesh) {
	TextureHandle *penvmap = 0;
	EnvironmentMapMode envmapmode;
	penvmap = getEnvironmentMap(envmapmode);

	if (penvmap) {
		if (envmapmode == kModeEnvironmentBlendedUnder)
			renderGeometryEnvMappedUnder(mesh);
		else
			renderGeometryEnvMappedOver(mesh);
		return;
	}

	renderGeometryNormal(mesh);
}

void ModelNode::renderGeometryNormal(Mesh &mesh) {
	const MeshData &md = *mesh.data;
	const bool additiveBlending = md.additiveBlending;
	const bool additiveHasAlpha = md.additiveHasAlpha;
	const bool punchThrough     = md.punchThrough;
	const bool isDecal          = md.isDecal;
	const bool isWater          = md.isWater;
	const bool isWetSurface     = md.isWet;
	const bool isSkybox         = md.isSkybox || mesh.isBackgroundGeometry;
	const float waterAlpha      = md.waterAlpha;

	size_t animatedUnits[4];
	size_t animatedCount = 0;

	for (size_t t = 0; t < md.textures.size(); t++) {
		TextureMan.activeTexture(t);
		TextureMan.set(md.textures[t]);

		if (t == 0 && !md.textures[t].empty()) {
			if (md.hasCycleAnim && md.cycleNumX > 0 && md.cycleNumY > 0) {
				const uint32_t totalFrames = md.cycleNumX * md.cycleNumY;
				const uint32_t frame = static_cast<uint32_t>(SDL_GetTicks() * 0.001f * md.cycleFps) % totalFrames;
				const uint32_t col = frame % md.cycleNumX;
				const uint32_t row = (md.cycleNumY - 1) - (frame / md.cycleNumX);
				glMatrixMode(GL_TEXTURE);
				glPushMatrix();
				glLoadIdentity();
				glTranslatef(static_cast<float>(col) / static_cast<float>(md.cycleNumX),
				             static_cast<float>(row) / static_cast<float>(md.cycleNumY), 0.0f);
				glScalef(1.0f / static_cast<float>(md.cycleNumX),
				         1.0f / static_cast<float>(md.cycleNumY), 1.0f);
				glMatrixMode(GL_MODELVIEW);
				if (animatedCount < 4)
					animatedUnits[animatedCount++] = t;
			} else if (isWater) {
				const float secs = SDL_GetTicks() * 0.001f;
				const float uOff = std::fmod(secs * md.waterSpeed, 1.0f);
				const float vOff = 0.025f * std::sin(secs * 1.4f);
				glMatrixMode(GL_TEXTURE);
				glPushMatrix();
				glLoadIdentity();
				glTranslatef(uOff, vOff, 0.0f);
				glMatrixMode(GL_MODELVIEW);
				if (animatedCount < 4)
					animatedUnits[animatedCount++] = t;
			}
		}
	}

	if (md.textures.empty())
		glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);

	const bool disableFog = isSkybox && GfxMan.isFogEnabled();
	if (disableFog)
		glDisable(GL_FOG);

	if (isDecal) {
		glEnable(GL_POLYGON_OFFSET_FILL);
		glPolygonOffset(-1.0f, -1.0f);
	}

	const float effectiveAlpha = CLIP(mesh.alpha, 0.0f, 1.0f) * CLIP(waterAlpha, 0.0f, 1.0f);
	const bool customAlpha = (effectiveAlpha > 0.0f && effectiveAlpha < 0.999f);
	if (customAlpha)
		glColor4f(1.0f, 1.0f, 1.0f, effectiveAlpha);

	// Apply world-space directional + room MDL point lighting to unlightmapped
	// dynamic objects (creatures, placeables, doors, items — single-texture non-skybox/VFX)
	// and specular sun glints to water / wet bump-mapped surfaces.
	const bool applyObjectLighting =
		GfxMan.isWorldLightingEnabled() &&
		(mesh.data->textures.size() == 1 || isWater) &&
		!isSkybox && !additiveBlending && !punchThrough && !isDecal;
	const size_t activePointLights = applyObjectLighting ? GfxMan.getActiveWorldPointLightCount() : 0;
	const bool hasSelfIllum = applyObjectLighting &&
		(mesh.selfIllum[0] > 0.001f || mesh.selfIllum[1] > 0.001f || mesh.selfIllum[2] > 0.001f);
	const bool applyWetSpecular = applyObjectLighting && (isWater || isWetSurface);
	if (applyObjectLighting) {
		glEnable(GL_LIGHTING);
		glEnable(GL_LIGHT0);
		for (size_t k = 0; k < activePointLights; ++k)
			glEnable(static_cast<GLenum>(GL_LIGHT1 + k));
		glEnable(GL_NORMALIZE);
		glEnable(GL_COLOR_MATERIAL);
		glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
		if (applyWetSpecular) {
			const GLfloat spec[4] = {
				isWater ? 0.72f : 0.36f,
				isWater ? 0.75f : 0.38f,
				isWater ? 0.80f : 0.42f,
				1.0f
			};
			glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
			glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, isWater ? 72.0f : 44.0f);
		} else {
			static const GLfloat kSoftSpec[4] = { 0.16f, 0.16f, 0.18f, 1.0f };
			glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, kSoftSpec);
			glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 24.0f);
		}
		if (hasSelfIllum) {
			const GLfloat emission[4] = {
				CLIP(mesh.selfIllum[0], 0.0f, 1.0f),
				CLIP(mesh.selfIllum[1], 0.0f, 1.0f),
				CLIP(mesh.selfIllum[2], 0.0f, 1.0f),
				1.0f
			};
			glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emission);
		}
	}

	const GLboolean wasAlphaTest = additiveBlending ? glIsEnabled(GL_ALPHA_TEST) : GL_FALSE;
	const bool restoreAdditiveFog = additiveBlending && !disableFog && GfxMan.isFogEnabled();
	GLfloat prevAdditiveFog[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	if (additiveBlending) {
		if (wasAlphaTest)
			glDisable(GL_ALPHA_TEST);
		if (restoreAdditiveFog) {
			glGetFloatv(GL_FOG_COLOR, prevAdditiveFog);
			static const GLfloat kBlackFog[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			glFogfv(GL_FOG_COLOR, kBlackFog);
		}
		glDepthMask(GL_FALSE);
		glBlendFunc(additiveHasAlpha ? GL_SRC_ALPHA : GL_SRC_COLOR, GL_ONE);
	} else if (punchThrough) {
		glAlphaFunc(GL_GREATER, 0.5f);
	}

	mesh.data->rawMesh->renderImmediate();

	if (applyObjectLighting) {
		static const GLfloat kZeroMat[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, kZeroMat);
		glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 0.0f);
		if (hasSelfIllum)
			glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, kZeroMat);
		glDisable(GL_COLOR_MATERIAL);
		glDisable(GL_NORMALIZE);
		for (size_t k = 0; k < activePointLights; ++k)
			glDisable(static_cast<GLenum>(GL_LIGHT1 + k));
		glDisable(GL_LIGHT0);
		glDisable(GL_LIGHTING);
	}

	if (customAlpha)
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	if (isDecal)
		glDisable(GL_POLYGON_OFFSET_FILL);

	if (disableFog)
		glEnable(GL_FOG);

	for (size_t i = 0; i < animatedCount; ++i) {
		TextureMan.activeTexture(animatedUnits[i]);
		glMatrixMode(GL_TEXTURE);
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	}

	for (size_t t = 0; t < mesh.data->textures.size(); t++) {
		TextureMan.activeTexture(t);
		TextureMan.set();
	}

	if (mesh.data->textures.empty())
		glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

	if (additiveBlending) {
		glDepthMask(GL_TRUE);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		if (restoreAdditiveFog)
			glFogfv(GL_FOG_COLOR, prevAdditiveFog);
		if (wasAlphaTest)
			glEnable(GL_ALPHA_TEST);
	} else if (punchThrough) {
		glAlphaFunc(GL_GREATER, 0.0f);
	}
}

void ModelNode::renderGeometryEnvMappedUnder(Mesh &mesh) {
	/* First draw the node with only the environment map, then simply
	 * blend a semi-transparent diffuse texture on top.
	 *
	 * Neverwinter Nights uses this method.
	 */

	mesh.data->rawMesh->renderBind();

	TextureMan.set(mesh.data->envMap, TextureManager::kModeEnvironmentMapReflective);
	mesh.data->rawMesh->render();

	for (size_t t = 0; t < mesh.data->textures.size(); t++) {
		TextureMan.activeTexture(t);
		TextureMan.set(mesh.data->textures[t], TextureManager::kModeDiffuse);
	}

	mesh.data->rawMesh->render();

	for (size_t t = 0; t < mesh.data->textures.size(); t++) {
		TextureMan.activeTexture(t);
		TextureMan.set();
	}

	mesh.data->rawMesh->renderUnbind();
}

void ModelNode::renderGeometryEnvMappedOver(Mesh &mesh) {
	/* First draw the node with diffuse textures, then draw it again with
	 * only the environment map. This performs a more complex blending of
	 * the textures, allowing the color of a transparent diffuse texture
	 * to modulate the color of the environment map.
	 *
	 * KotOR and KotOR2 use this method.
	 */

	mesh.data->rawMesh->renderBind();

	const MeshData &md = *mesh.data;
	size_t animatedUnits[4];
	size_t animatedCount = 0;
	const bool isWater = md.isWater;
	const float waterAlpha = md.waterAlpha;
	if (!md.textures.empty()) {
		for (size_t t = 0; t < md.textures.size(); t++) {
			TextureMan.activeTexture(t);
			TextureMan.set(md.textures[t], TextureManager::kModeDiffuse);

			if (t == 0 && !md.textures[t].empty()) {
				if (md.hasCycleAnim && md.cycleNumX > 0 && md.cycleNumY > 0) {
					const uint32_t totalFrames = md.cycleNumX * md.cycleNumY;
					const uint32_t frame = static_cast<uint32_t>(SDL_GetTicks() * 0.001f * md.cycleFps) % totalFrames;
					const uint32_t col = frame % md.cycleNumX;
					const uint32_t row = (md.cycleNumY - 1) - (frame / md.cycleNumX);
					glMatrixMode(GL_TEXTURE);
					glPushMatrix();
					glLoadIdentity();
					glTranslatef(static_cast<float>(col) / static_cast<float>(md.cycleNumX),
					             static_cast<float>(row) / static_cast<float>(md.cycleNumY), 0.0f);
					glScalef(1.0f / static_cast<float>(md.cycleNumX),
					         1.0f / static_cast<float>(md.cycleNumY), 1.0f);
					glMatrixMode(GL_MODELVIEW);
					if (animatedCount < 4)
						animatedUnits[animatedCount++] = t;
				} else if (isWater) {
					const float secs = SDL_GetTicks() * 0.001f;
					const float uOff = std::fmod(secs * md.waterSpeed, 1.0f);
					const float vOff = 0.025f * std::sin(secs * 1.4f);
					glMatrixMode(GL_TEXTURE);
					glPushMatrix();
					glLoadIdentity();
					glTranslatef(uOff, vOff, 0.0f);
					glMatrixMode(GL_MODELVIEW);
					if (animatedCount < 4)
						animatedUnits[animatedCount++] = t;
				}
			}
		}

		const float effectiveAlpha = CLIP(mesh.alpha, 0.0f, 1.0f) * CLIP(waterAlpha, 0.0f, 1.0f);
		const bool customAlpha = (effectiveAlpha > 0.0f && effectiveAlpha < 0.999f);
		const bool isSkybox = md.isSkybox || mesh.isBackgroundGeometry;
		const bool applyObjectLighting =
			GfxMan.isWorldLightingEnabled() &&
			(md.textures.size() == 1 || isWater) &&
			!isSkybox;
		const size_t activePointLights = applyObjectLighting ? GfxMan.getActiveWorldPointLightCount() : 0;
		const bool hasSelfIllum = applyObjectLighting &&
			(mesh.selfIllum[0] > 0.001f || mesh.selfIllum[1] > 0.001f || mesh.selfIllum[2] > 0.001f);

		if (customAlpha) {
			glColor4f(1.0f, 1.0f, 1.0f, effectiveAlpha);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		} else {
			glBlendFunc(GL_ONE, GL_ZERO);
		}

		if (applyObjectLighting) {
			glEnable(GL_LIGHTING);
			glEnable(GL_LIGHT0);
			for (size_t k = 0; k < activePointLights; ++k)
				glEnable(static_cast<GLenum>(GL_LIGHT1 + k));
			glEnable(GL_NORMALIZE);
			glEnable(GL_COLOR_MATERIAL);
			glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
			const GLfloat spec[4] = {
				isWater ? 0.72f : 0.48f,
				isWater ? 0.75f : 0.48f,
				isWater ? 0.80f : 0.52f,
				1.0f
			};
			glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, spec);
			glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, isWater ? 72.0f : 42.0f);
			if (hasSelfIllum) {
				const GLfloat emission[4] = {
					CLIP(mesh.selfIllum[0], 0.0f, 1.0f),
					CLIP(mesh.selfIllum[1], 0.0f, 1.0f),
					CLIP(mesh.selfIllum[2], 0.0f, 1.0f),
					1.0f
				};
				glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emission);
			}
		}

		mesh.data->rawMesh->render();

		if (applyObjectLighting) {
			static const GLfloat kZeroMat[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, kZeroMat);
			glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 0.0f);
			if (hasSelfIllum)
				glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, kZeroMat);
			glDisable(GL_COLOR_MATERIAL);
			glDisable(GL_NORMALIZE);
			for (size_t k = 0; k < activePointLights; ++k)
				glDisable(static_cast<GLenum>(GL_LIGHT1 + k));
			glDisable(GL_LIGHT0);
			glDisable(GL_LIGHTING);
		}

		if (customAlpha)
			glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

		for (size_t i = 0; i < animatedCount; ++i) {
			TextureMan.activeTexture(animatedUnits[i]);
			glMatrixMode(GL_TEXTURE);
			glPopMatrix();
			glMatrixMode(GL_MODELVIEW);
		}

		for (size_t t = 0; t < mesh.data->textures.size(); t++) {
			TextureMan.activeTexture(t);
			TextureMan.set();
		}

		if (!customAlpha) {
			TextureMan.activeTexture(0);
			TextureMan.set(mesh.data->textures[0], TextureManager::kModeDiffuse);

			glDisable(GL_ALPHA_TEST);
			glDepthMask(GL_FALSE);
			glBlendFunc(GL_ZERO, GL_ONE);

			mesh.data->rawMesh->render();
		}
	}

	TextureMan.activeTexture(0);
	TextureMan.set(mesh.data->envMap, TextureManager::kModeEnvironmentMapReflective);
	glEnable(GL_NORMALIZE);
	glDepthMask(GL_FALSE);

	// Additive reflection passes must fade toward black in fog rather than adding fog color twice.
	const bool fogWasEnabled = GfxMan.isFogEnabled();
	GLfloat savedFogColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	if (fogWasEnabled) {
		glGetFloatv(GL_FOG_COLOR, savedFogColor);
		static const GLfloat kBlackFog[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		glFogfv(GL_FOG_COLOR, kBlackFog);
	}

	const float reflAlpha = CLIP(mesh.alpha, 0.0f, 1.0f) * CLIP(waterAlpha, 0.0f, 1.0f);
	if (reflAlpha < 0.999f) {
		const float strength = isWater ? 0.42f : (reflAlpha * 0.35f);
		glDisable(GL_ALPHA_TEST);
		glColor4f(strength, strength, strength, 1.0f);
		glBlendFunc(GL_ONE, GL_ONE);
	} else {
		glBlendFunc(GL_ONE_MINUS_DST_ALPHA, GL_ONE);
	}

	mesh.data->rawMesh->render();

	if (fogWasEnabled)
		glFogfv(GL_FOG_COLOR, savedFogColor);

	glDepthMask(GL_TRUE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_NORMALIZE);
	TextureMan.set();

	glEnable(GL_ALPHA_TEST);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	mesh.data->rawMesh->renderUnbind();
}

void ModelNode::renderEmitter(const Emitter &emitter) {
	if (emitter.texture.empty())
		return;

	GLfloat mv[16];
	glGetFloatv(GL_MODELVIEW_MATRIX, mv);

	// Camera right & up vectors in local emitter space (unit-normalized).
	glm::vec3 right(mv[0], mv[4], mv[8]);
	glm::vec3 up(mv[1], mv[5], mv[9]);
	const float rLen = glm::length(right);
	const float uLen = glm::length(up);
	if (rLen > 0.0001f) right /= rLen; else right = glm::vec3(1.0f, 0.0f, 0.0f);
	if (uLen > 0.0001f) up /= uLen;    else up = glm::vec3(0.0f, 0.0f, 1.0f);

	const float life = CLIP(emitter.lifeExp, 0.25f, 8.0f);
	const float secs = SDL_GetTicks() * 0.001f;
	const uint32_t xGrid = MAX<uint32_t>(emitter.xGrid, 1);
	const uint32_t yGrid = MAX<uint32_t>(emitter.yGrid, 1);
	const uint32_t totalFrames = xGrid * yGrid;

	int count = 1;
	if (!emitter.singleParticle) {
		const float desired = CLIP(emitter.birthRate, 1.0f, 24.0f) * life;
		count = CLIP(static_cast<int>(desired), 2, 12);
	}

	TextureMan.activeTexture(0);
	TextureMan.set(emitter.texture, TextureManager::kModeDiffuse);

	glDepthMask(GL_FALSE);
	const GLboolean wasCull = glIsEnabled(GL_CULL_FACE);
	if (wasCull)
		glDisable(GL_CULL_FACE);

	const GLboolean wasAlphaTest = glIsEnabled(GL_ALPHA_TEST);
	const bool restoreFogColor = emitter.additive && GfxMan.isFogEnabled();
	GLfloat prevFogColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	if (emitter.additive) {
		if (wasAlphaTest)
			glDisable(GL_ALPHA_TEST);
		if (restoreFogColor) {
			glGetFloatv(GL_FOG_COLOR, prevFogColor);
			const GLfloat blackFog[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
			glFogfv(GL_FOG_COLOR, blackFog);
		}
		glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	} else if (emitter.punchThrough) {
		glAlphaFunc(GL_GREATER, 0.4f);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	} else {
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	}

	auto eval3 = [](float s, float m, float e, bool hasMid, float t) -> float {
		if (!hasMid)
			return s + (e - s) * t;
		if (t < 0.5f)
			return s + (m - s) * (t * 2.0f);
		return m + (e - m) * ((t - 0.5f) * 2.0f);
	};

	const float halfX = CLIP(emitter.xSize, 0.0f, 12.0f) * 0.5f;
	const float halfY = CLIP(emitter.ySize, 0.0f, 12.0f) * 0.5f;

	glBegin(GL_QUADS);
	for (int i = 0; i < count; ++i) {
		const float phase = emitter.singleParticle ? 0.5f : (static_cast<float>(i) / static_cast<float>(count));
		const float t = emitter.singleParticle ? (0.5f + 0.15f * std::sin(secs * 3.0f))
		                                       : std::fmod(secs / life + phase, 1.0f);
		const float age = t * life;

		const float seed = static_cast<float>(i * 37 + (_nodeNumber & 255));
		const float angle = seed * 2.39996f;
		const float sx = emitter.singleParticle ? 0.0f : (std::sin(seed * 1.71f) * halfX);
		const float sy = emitter.singleParticle ? 0.0f : (std::cos(seed * 2.13f) * halfY);
		const float radial = emitter.singleParticle ? 0.0f : (CLIP(emitter.spread, 0.0f, 3.0f) * age * (0.35f + 0.65f * std::fmod(seed * 0.173f, 1.0f)));
		const float vel = CLIP(emitter.velocity, -4.0f, 6.0f);
		const float grav = CLIP(emitter.gravity, -4.0f, 9.8f);
		const float rise = emitter.singleParticle ? 0.0f : (vel * age - 0.5f * grav * age * age);

		const glm::vec3 center(sx + std::cos(angle) * radial, sy + std::sin(angle) * radial, rise);
		const float rawSize = eval3(emitter.sizeStart, emitter.sizeMid, emitter.sizeEnd, emitter.hasSizeMid, t);
		const float size = CLIP(rawSize, 0.02f, 2.2f) * 0.5f;
		const float r = CLIP(eval3(emitter.colorStart[0], emitter.colorMid[0], emitter.colorEnd[0], emitter.hasColorMid, t), 0.0f, 1.0f);
		const float g = CLIP(eval3(emitter.colorStart[1], emitter.colorMid[1], emitter.colorEnd[1], emitter.hasColorMid, t), 0.0f, 1.0f);
		const float b = CLIP(eval3(emitter.colorStart[2], emitter.colorMid[2], emitter.colorEnd[2], emitter.hasColorMid, t), 0.0f, 1.0f);
		const float rawAlpha = eval3(emitter.alphaStart, emitter.alphaMid, emitter.alphaEnd, emitter.hasAlphaMid, t);
		const float a = CLIP(rawAlpha * (emitter.additive ? 0.75f : 0.65f), 0.0f, 0.75f);
		if (a < 0.005f)
			continue;

		const uint32_t frame = (totalFrames > 1)
			? (static_cast<uint32_t>(t * static_cast<float>(totalFrames)) % totalFrames)
			: 0;
		const float u0 = static_cast<float>(frame % xGrid) / static_cast<float>(xGrid);
		const float u1 = u0 + 1.0f / static_cast<float>(xGrid);
		const float vRow = static_cast<float>((yGrid - 1) - (frame / xGrid));
		const float v0 = vRow / static_cast<float>(yGrid);
		const float v1 = v0 + 1.0f / static_cast<float>(yGrid);

		// Gentle per-particle billboard rotation so steam/mist clouds look organic.
		const float rot = emitter.singleParticle ? 0.0f : (seed * 0.85f + age * 0.35f);
		const float cs = std::cos(rot);
		const float sn = std::sin(rot);
		const glm::vec3 rRot = (right * cs + up * sn) * size;
		const glm::vec3 uRot = (-right * sn + up * cs) * size;

		const glm::vec3 p0 = center - rRot - uRot;
		const glm::vec3 p1 = center + rRot - uRot;
		const glm::vec3 p2 = center + rRot + uRot;
		const glm::vec3 p3 = center - rRot + uRot;

		glColor4f(r, g, b, a);
		glTexCoord2f(u0, v0); glVertex3f(p0.x, p0.y, p0.z);
		glTexCoord2f(u1, v0); glVertex3f(p1.x, p1.y, p1.z);
		glTexCoord2f(u1, v1); glVertex3f(p2.x, p2.y, p2.z);
		glTexCoord2f(u0, v1); glVertex3f(p3.x, p3.y, p3.z);
	}
	glEnd();

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	if (restoreFogColor)
		glFogfv(GL_FOG_COLOR, prevFogColor);
	if (emitter.additive && wasAlphaTest)
		glEnable(GL_ALPHA_TEST);
	if (emitter.punchThrough)
		glAlphaFunc(GL_GREATER, 0.0f);
	if (wasCull)
		glEnable(GL_CULL_FACE);
	glDepthMask(GL_TRUE);
	TextureMan.set();
}

void ModelNode::renderLensFlare(const Light &light) {
	if (!light.generateFlare || light.flares.empty())
		return;

	// Extract current modelview matrix to position flares in eye-aligned billboard space.
	GLfloat mv[16];
	glGetFloatv(GL_MODELVIEW_MATRIX, mv);

	// Node origin (0,0,0) in eye space is column 3 of the column-major modelview matrix.
	const glm::vec3 lightEye(mv[12], mv[13], mv[14]);
	if (lightEye.z >= -0.25f)
		return; // Behind camera or on near plane.

	const float dist = glm::length(lightEye);
	if (dist < 0.25f)
		return;

	// Distance attenuation against flareRadius (when specified).
	float distFade = 1.0f;
	if (light.flareRadius > 0.0f) {
		if (dist >= light.flareRadius)
			return;
		const float fadeBand = MAX(light.flareRadius * 0.25f, 1.0f);
		distFade = CLIP((light.flareRadius - dist) / fadeBand, 0.0f, 1.0f);
	} else if (dist > 250.0f) {
		return;
	}

	// View-angle attenuation so flares fade smoothly near frustum edges.
	const float cosAngle = -lightEye.z / dist;
	if (cosAngle < 0.30f)
		return;
	const float angleFade = CLIP((cosAngle - 0.30f) / 0.35f, 0.0f, 1.0f);

	glm::vec3 right(mv[0], mv[4], mv[8]);
	glm::vec3 up(mv[1], mv[5], mv[9]);
	const float rLen = glm::length(right);
	const float uLen = glm::length(up);
	if (rLen < 0.0001f || uLen < 0.0001f)
		return;
	const glm::vec3 rightUnit = right / rLen;
	const glm::vec3 upUnit = up / uLen;

	const float intensity = CLIP(light.multiplier, 0.25f, 2.0f) * distFade * angleFade;
	if (intensity < 0.01f)
		return;

	TextureMan.activeTexture(0);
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

	const float clampedDist = CLIP(dist, 2.0f, 65.0f);
	for (const FlareElement &elem : light.flares) {
		if (elem.texture.empty())
			continue;

		const float halfSize = CLIP(elem.size, 0.1f, 12.0f) * 0.012f * clampedDist;
		if (halfSize < 0.01f)
			continue;

		// Optical axis shift: position == 1.0 is directly on the light, 0.0 is screen center.
		const float axisShift = CLIP(elem.position, -2.0f, 2.0f) - 1.0f;
		const glm::vec3 center =
			(rightUnit / rLen) * (axisShift * lightEye.x) +
			(upUnit / uLen) * (axisShift * lightEye.y);

		const glm::vec3 rVec = (rightUnit / rLen) * halfSize;
		const glm::vec3 uVec = (upUnit / uLen) * halfSize;

		const float r = CLIP(light.color[0] + elem.colorShift[0], 0.0f, 1.0f);
		const float g = CLIP(light.color[1] + elem.colorShift[1], 0.0f, 1.0f);
		const float b = CLIP(light.color[2] + elem.colorShift[2], 0.0f, 1.0f);
		// Primary corona is brighter; secondary optical-axis ghosts are subtler.
		const float elemAlpha = (std::fabs(axisShift) < 0.05f ? 0.55f : 0.28f) * intensity;

		TextureMan.set(elem.texture, TextureManager::kModeDiffuse);
		glColor4f(r, g, b, CLIP(elemAlpha, 0.0f, 0.85f));

		const glm::vec3 p0 = center - rVec - uVec;
		const glm::vec3 p1 = center + rVec - uVec;
		const glm::vec3 p2 = center + rVec + uVec;
		const glm::vec3 p3 = center - rVec + uVec;

		glBegin(GL_QUADS);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(p0.x, p0.y, p0.z);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(p1.x, p1.y, p1.z);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(p2.x, p2.y, p2.z);
		glTexCoord2f(0.0f, 1.0f); glVertex3f(p3.x, p3.y, p3.z);
		glEnd();
	}

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	if (restoreFogColor)
		glFogfv(GL_FOG_COLOR, prevFogColor);
	if (wasAlphaTest)
		glEnable(GL_ALPHA_TEST);
	if (wasCull)
		glEnable(GL_CULL_FACE);
	glDepthMask(GL_TRUE);
	TextureMan.set();
}

bool ModelNode::renderableMesh(Mesh *mesh) {
	return mesh && mesh->data && mesh->data->rawMesh;
}

void ModelNode::render(RenderPass pass) {
	// Apply the node's transformation

	glTranslatef(_position[0], _position[1], _position[2]);
	glRotatef(_orientation[3], _orientation[0], _orientation[1], _orientation[2]);

	glRotatef(_rotation[0], 1.0f, 0.0f, 0.0f);
	glRotatef(_rotation[1], 0.0f, 1.0f, 0.0f);
	glRotatef(_rotation[2], 0.0f, 0.0f, 1.0f);

	glScalef(_scale[0], _scale[1], _scale[2]);

	Mesh *mesh = _mesh;
	bool doRender = _render;
	if (!_model->getState().empty() && !renderableMesh(mesh)) {
		ModelNode *rootStateNode = _model->getNode("", _name);
		if (rootStateNode && renderableMesh(rootStateNode->_mesh)) {
			mesh = rootStateNode->_mesh;
			doRender = rootStateNode->_render;
		}
	}

	// Render the node's geometry

	const bool hasWaterAlpha = mesh && mesh->data && (mesh->data->waterAlpha > 0.0f && mesh->data->waterAlpha < 0.999f);
	const bool isTransparent = mesh && (mesh->isTransparent || hasWaterAlpha || (mesh->alpha > 0.0f && mesh->alpha < 0.999f));
	bool shouldRender = doRender && renderableMesh(mesh);
	if (((pass == kRenderPassOpaque)      &&  isTransparent) ||
	    ((pass == kRenderPassTransparent) && !isTransparent))
		shouldRender = false;

	if (shouldRender)
		renderGeometry(*mesh);

	if (pass == kRenderPassTransparent && _emitter && !_emitter->texture.empty())
		renderEmitter(*_emitter);

	if (pass == kRenderPassTransparent && _light && _light->generateFlare && !_light->flares.empty())
		renderLensFlare(*_light);

	if (_attachedModel) {
		glPushMatrix();
		_attachedModel->render(pass);
		glPopMatrix();
	}

	for (Model *effect : _effectModels) {
		glPushMatrix();
		effect->render(pass);
		glPopMatrix();
	}

	// Render the node's children
	for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c) {
		glPushMatrix();
		(*c)->render(pass);
		glPopMatrix();
	}
}

void ModelNode::calcRenderTransform(const glm::mat4 &parentTransform) {
	// Apply the node's transformation
	_renderTransform = parentTransform;
	_renderTransform = glm::translate(_renderTransform, glm::vec3(_position[0], _position[1], _position[2]));
	if (_orientation[0] != 0.0f ||
	    _orientation[1] != 0.0f ||
	    _orientation[2] != 0.0f) {
		_renderTransform = glm::rotate(_renderTransform,
		                               Common::deg2rad(_orientation[3]),
		                               glm::vec3(_orientation[0], _orientation[1], _orientation[2]));
	}
	_renderTransform = glm::rotate(_renderTransform, Common::deg2rad(_rotation[0]), glm::vec3(1.0f, 0.0f, 0.0f));
	_renderTransform = glm::rotate(_renderTransform, Common::deg2rad(_rotation[1]), glm::vec3(0.0f, 1.0f, 0.0f));
	_renderTransform = glm::rotate(_renderTransform, Common::deg2rad(_rotation[2]), glm::vec3(0.0f, 0.0f, 1.0f));
	_renderTransform = glm::scale(_renderTransform, glm::vec3(_scale[0], _scale[1], _scale[2]));
}

void ModelNode::renderImmediate(const glm::mat4 &parentTransform) {
	calcRenderTransform(parentTransform);
	/**
	 * Ignoring _render for now because it's being falsely set to false.
	 */
	/* if (_render) {} */

	if (_dirtyRender) {
		/**
		 * Do this regardless of if the modelnode is actually visible or not, to prevent
		 * stutter when things are first brought into view. Most things are loaded at the
		 * start of a level, so stutter won't be noticed then.
		 */
		buildMaterial();
	} else {
		/**
		 * @todo Ideally there should be some kind of check in here to determine visibility.
		 * if the node isn't (camera) visible, then don't bother trying to render it.
		 */
		if (_renderableArray.size() == 0) {
			if (_rootStateNode) {
				for (size_t i = 0; i < _rootStateNode->_renderableArray.size(); ++i) {
					_rootStateNode->_renderableArray[i].renderImmediate(_renderTransform, this->getAlpha());
				}
			}
		} else {
			for (size_t i = 0; i < _renderableArray.size(); ++i) {
				_renderableArray[i].renderImmediate(_renderTransform, this->getAlpha());
			}
		}
	}

	if (_attachedModel) {
		_attachedModel->renderImmediate(_renderTransform);
	}
	for (Model *effect : _effectModels)
		effect->renderImmediate(_renderTransform);
	// Render the node's children
	for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c) {
		(*c)->renderImmediate(_renderTransform);
	}
}

void ModelNode::queueRender(const glm::mat4 &parentTransform) {
	calcRenderTransform(parentTransform);
	/**
	 * Ignoring _render for now because it's being falsely set to false.
	 */
	/* if (_render) {} */

	if (_dirtyRender) {
		/**
		 * Do this regardless of if the modelnode is actually visible or not, to prevent
		 * stutter when things are first brought into view. Most things are loaded at the
		 * start of a level, so stutter won't be noticed then.
		 */
		buildMaterial();
	} else {
		/**
		 * @todo Ideally there should be some kind of check in here to determine visibility.
		 * if the node isn't (camera) visible, then don't bother trying to render it.
		 */
		if (_renderableArray.size() == 0) {
			if (_rootStateNode) {
				for (size_t i = 0; i < _rootStateNode->_renderableArray.size(); ++i) {
					RenderMan.queueRenderable(&(_rootStateNode->_renderableArray[i]), &_renderTransform, this->getAlpha());
				}
			}
		} else {
			for (size_t i = 0; i < _renderableArray.size(); ++i) {
				RenderMan.queueRenderable(&_renderableArray[i], &_renderTransform, this->getAlpha());
			}
		}
	}

	if (_attachedModel) {
		_attachedModel->queueRender(_renderTransform);
	}
	for (Model *effect : _effectModels)
		effect->queueRender(_renderTransform);
	// Render the node's children
	for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c) {
		(*c)->queueRender(_renderTransform);
	}
}

void ModelNode::drawSkeleton(const glm::mat4 &parent, bool showInvisible) {
	glm::mat4 mine = parent;

	if (_orientation[0] != 0 || _orientation[1] != 0 || _orientation[2] != 0)
		mine = glm::rotate(mine,
				Common::deg2rad(_orientation[3]),
				glm::vec3(_orientation[0], _orientation[1], _orientation[2]));

	mine = glm::scale(mine, glm::vec3(_scale[0], _scale[1], _scale[2]));

	if (_render || showInvisible) {
		glPointSize(5.0f);

		if (_render)
			glColor4f(0.0f, 1.0f, 0.0f, 1.0f);
		else
			glColor4f(1.0f, 0.0f, 0.0f, 1.0f);

		glBegin(GL_POINTS);
			glVertex3f(mine[3][0], mine[3][1], mine[3][2]);
		glEnd();

		glLineWidth(2.0f);
		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

		glBegin(GL_LINES);
			glVertex3f(parent[3][0], parent[3][1], parent[3][2]);
			glVertex3f(mine[3][0], mine[3][1], mine[3][2]);
		glEnd();
	}

	for (std::list<ModelNode *>::iterator c = _children.begin(); c != _children.end(); ++c)
		(*c)->drawSkeleton(mine, showInvisible);
}

void ModelNode::lockFrame() {
	_model->lockFrame();
}

void ModelNode::unlockFrame() {
	_model->unlockFrame();
}

void ModelNode::lockFrameIfVisible() {
	_model->lockFrameIfVisible();
}

void ModelNode::unlockFrameIfVisible() {
	_model->unlockFrameIfVisible();
}

void ModelNode::setBufferedPosition(float x, float y, float z) {
	_positionBuffer[0] = x;
	_positionBuffer[1] = y;
	_positionBuffer[2] = z;
	_positionBuffered = true;
}

void ModelNode::setBufferedOrientation(float x, float y, float z, float angle) {
	_orientationBuffer[0] = x;
	_orientationBuffer[1] = y;
	_orientationBuffer[2] = z;
	_orientationBuffer[3] = angle;
	_orientationBuffered = true;
}

void ModelNode::flushBuffers() {
	if (_positionBuffered) {
		_position[0] = _positionBuffer[0] / _model->_scale[0];
		_position[1] = _positionBuffer[1] / _model->_scale[1];
		_position[2] = _positionBuffer[2] / _model->_scale[2];
		_positionBuffered = false;
	}

	if (_orientationBuffered) {
		_orientation[0] = _orientationBuffer[0];
		_orientation[1] = _orientationBuffer[1];
		_orientation[2] = _orientationBuffer[2];
		_orientation[3] = _orientationBuffer[3];
		_orientationBuffered = false;
	}

	if (_vertexCoordsBuffered) {
		_mesh->data->rawMesh->getVertexBuffer()->updateGL();
		_vertexCoordsBuffered = false;
	}
}

int ModelNode::getBoneCount() const {
	return _mesh->skin->boneMappingCount;
}

int ModelNode::getBoneIndexByNodeNumber(int nodeNumber) const {
	return static_cast<int>(_mesh->skin->boneMapping[nodeNumber]);
}

ModelNode *ModelNode::getBoneNode(int index) {
	return _mesh->skin->boneNodeMap[index];
}

const std::vector<float> &ModelNode::getInitialVertexCoords() const {
	return _mesh->data->initialVertexCoords;
}

const std::vector<float> &ModelNode::getBoneIndices() const {
	return _mesh->skin->boneMappingId;
}

const std::vector<float> &ModelNode::getBoneWeights() const {
	return _mesh->skin->boneWeights;
}

bool ModelNode::hasSkinNode() const {
	return _mesh && _mesh->skin;
}

void ModelNode::computeTransforms() {
	computeLocalBaseTransform();
	computeLocalTransform();

	if (_parent) {
		_absoluteBaseTransform = _parent->_absoluteBaseTransform * _localBaseTransform;
		_absoluteTransform = _parent->_absoluteTransform * _localTransform;
	} else {
		_absoluteBaseTransform = _localBaseTransform;
		_absoluteTransform = _localTransform;
	}

	_boneTransform = _absoluteTransform * _absoluteBaseTransformInv;
	_absoluteBaseTransformInv = glm::inverse(_absoluteBaseTransform);
	_absoluteTransformInv = glm::inverse(_absoluteTransform);

	for (const auto &n : _children) {
		n->computeTransforms();
	}
}

void ModelNode::computeLocalBaseTransform() {
	_localBaseTransform = glm::mat4();

	if (_positionFrames.size() > 0) {
		const PositionKeyFrame &pos = _positionFrames[0];
		_localBaseTransform = glm::translate(_localBaseTransform, glm::vec3(pos.x, pos.y, pos.z));
	}

	if (_orientationFrames.size() > 0) {
		const QuaternionKeyFrame &ori = _orientationFrames[0];
		if ((ori.x != 0.0f) || (ori.y != 0.0f) || (ori.z != 0.0f)) {
			_localBaseTransform = glm::rotate(
					_localBaseTransform,
					acosf(ori.q) * 2.0f,
					glm::vec3(ori.x, ori.y, ori.z));
		}
	}

	_localBaseTransformInv = glm::inverse(_localBaseTransform);
}

void ModelNode::computeLocalTransform() {
	_localTransform = glm::mat4();

	_localTransform = glm::translate(
			_localTransform,
			glm::vec3(_positionBuffer[0], _positionBuffer[1], _positionBuffer[2]));

	if     ((_orientationBuffer[0] != 0.0f) ||
			(_orientationBuffer[1] != 0.0f) ||
			(_orientationBuffer[2] != 0.0f)) {

		_localTransform = glm::rotate(
				_localTransform,
				Common::deg2rad(_orientationBuffer[3]),
				glm::vec3(_orientationBuffer[0], _orientationBuffer[1], _orientationBuffer[2]));
	}

	_localTransformInv = glm::inverse(_localTransform);
}

std::vector<const ModelNode *> ModelNode::getPath(const ModelNode *from, const ModelNode *to) const {
	if (!from || !to)
		return std::vector<const ModelNode *>();

	std::vector<const ModelNode *> path;
	for (const ModelNode *node = from->_parent; node && (node != to); node = node->_parent) {
		if (node->_level == 0)
			return std::vector<const ModelNode *>();

		path.push_back(node);
	}
	return path;
}

void ModelNode::notifyVertexCoordsBuffered() {
	_vertexCoordsBuffered = true;
}

ModelNode::Mesh *ModelNode::getMesh() const {
	if (_mesh) {
		return _mesh;
	}

	if (_model->getState().empty()) {
		return NULL; // Stateless and no internal _mesh.
	}

	ModelNode *rootStateNode = _model->getNode("", _name);
	if (rootStateNode && rootStateNode != this) {
		return rootStateNode->_mesh;
	}

	return NULL; // No mesh found in the root state.
}

const ModelNode::Light *ModelNode::getLight() const {
	return _light.get();
}

TextureHandle *ModelNode::getTextures(uint32_t &count) {
	TextureHandle *rval = NULL;
	count = 0;
	if (_mesh && _mesh->data) {
		count = _mesh->data->textures.size();
		if (count) {
			rval = &(_mesh->data->textures[0]);
		}
	}

	if (!rval) {
		// Nothing here, see if the parent has something for us.
		ModelNode *rootStateNode = _model->getNode("", _name);
		if (rootStateNode && rootStateNode != this) {
			rval = rootStateNode->getTextures(count);
		}
	}

	return rval;
}

TextureHandle *ModelNode::getEnvironmentMap(EnvironmentMapMode &mode) {
	TextureHandle *rval = NULL;
	if (_mesh && _mesh->data) {
		if (!_mesh->data->envMap.empty()) {
			rval = &(_mesh->data->envMap);
			mode = _mesh->data->envMapMode;
		}
	}

	if (!rval) {
		// Nothing here, see if the parent has something for us.
		ModelNode *rootStateNode = _model->getNode("", _name);
		if (rootStateNode && rootStateNode != this) {
			rval = rootStateNode->getEnvironmentMap(mode);
		}
	}

	return rval;
}

void ModelNode::buildMaterial() {
	_renderableArray.clear();

	/**
	 * If there's no override of mesh, textures, or environment mapping, then don't bother
	 * to create any new renderables. Just make sure _rootStateNode has some, and have the
	 * render queuing use the renderables from there instead. This isn't really a problem,
	 * as the per-modelnode data (modelview matrix in this case) is still supplied from
	 * _this_ object.
	 */

	if (!_model->getState().empty()) {
		_rootStateNode = _model->getNode("", _name);
		if (_rootStateNode == this) {
			_rootStateNode = 0;
		}
	} else {
		_rootStateNode = 0;
	}

	_dirtyRender = false;

	if (!_mesh || !_mesh->data ||
			((_mesh->data->textures.size() == 0) && _mesh->data->envMap.empty() && !_mesh->data->rawMesh))
		return;

	MaterialConfiguration config;
	config.pmesh = _mesh;
	config.phandles = getTextures(config.textureCount);
	config.penvmap = getEnvironmentMap(config.envmapmode);

	if ((config.textureCount == 0) || !_render || !config.pmesh->data->rawMesh || config.phandles[0].empty())
		return;

	config.materialName = "xoreos.";
	Shader::ShaderDescriptor cripter;
	_renderableArray.clear();
	declareShaderInputs(config, cripter);

	if (_name == "Plane237")
		config.pmesh->isTransparent = true;  // Hack hack hack hack. For NWN.

	if (config.penvmap) {
		setupEnvMapSampler(config, cripter);
		if (config.envmapmode == kModeEnvironmentBlendedUnder)
			addBlendedUnderEnvMapPass(config, cripter);
	}

	if (config.pmesh->isTransparent &&
			!(config.materialFlags & Shader::ShaderMaterial::MATERIAL_OPAQUE)) {
		config.materialFlags |= Shader::ShaderMaterial::MATERIAL_TRANSPARENT;
	}

	for (uint32_t i = 0; (i < 4) && (i < config.textureCount); ++i)
		setupShaderTexture(config, i, cripter);

	if (config.penvmap && (config.envmapmode == kModeEnvironmentBlendedOver))
		addBlendedOverEnvMapPass(config, cripter);

	if (config.materialFlags & Shader::ShaderMaterial::MATERIAL_OPAQUE) {
		cripter.addPass(Shader::ShaderDescriptor::FORCE_OPAQUE,
		                Shader::ShaderDescriptor::BLEND_IGNORED);
	}

	if ((config.materialFlags & Shader::ShaderMaterial::MATERIAL_TRANSPARENT) &&
			(config.pmesh->data->rawMesh->getVertexBuffer()->getCount() <= 6)) {
		config.materialFlags |= Shader::ShaderMaterial::MATERIAL_TRANSPARENT_B;
	}

	Shader::ShaderSurface *surface;

	config.material = MaterialMan.getMaterial(config.materialName);
	if (config.material) {
		surface = SurfaceMan.getSurface(config.materialName);
		_renderableArray.push_back(Shader::ShaderRenderable(surface, config.material, _mesh->data->rawMesh));
		return;
	}

	if (_mesh->alpha < 1.0f) {
		config.materialFlags &= ~Shader::ShaderMaterial::MATERIAL_OPAQUE;  // Make sure it's not actually opaque.
		config.materialFlags |= Shader::ShaderMaterial::MATERIAL_TRANSPARENT;
	}

	Common::UString vertexShaderName;
	Common::UString fragmentShaderName;
	cripter.genName(vertexShaderName);
	fragmentShaderName = vertexShaderName + ".frag";
	vertexShaderName += ".vert";

	// Ok, material doesn't exist. Check on the shaders.
	Shader::ShaderObject *vertexObject = ShaderMan.getShaderObject(vertexShaderName, Shader::SHADER_VERTEX);
	Shader::ShaderObject *fragmentObject = ShaderMan.getShaderObject(fragmentShaderName, Shader::SHADER_FRAGMENT);

	// Should be checking vert and frag shader separately, but they really should exist together anyway.
	if (!vertexObject) {
		// No object found. Generate a shader then.
		bool isGL3 = GfxMan.isGL3();

		Common::UString vertexStringFinal;
		Common::UString fragmentStringFinal;

		cripter.build(isGL3, vertexStringFinal, fragmentStringFinal);
		vertexObject = ShaderMan.getShaderObject(vertexShaderName, vertexStringFinal, Shader::SHADER_VERTEX);
		fragmentObject = ShaderMan.getShaderObject(fragmentShaderName, fragmentStringFinal, Shader::SHADER_FRAGMENT);
	}

	// Shader objects should now exist, so go ahead and make the material and surface.
	surface = new Shader::ShaderSurface(vertexObject, config.materialName);
	config.material = new Shader::ShaderMaterial(fragmentObject, config.materialName);
	config.material->setFlags(config.materialFlags);
	if (config.materialFlags & Shader::ShaderMaterial::MATERIAL_CUSTOM_BLEND) {
		config.material->setBlendSrcRGB(GL_ZERO);
		config.material->setBlendSrcAlpha(GL_ZERO);
		config.material->setBlendDstRGB(GL_ONE_MINUS_SRC_COLOR);
		config.material->setBlendDstAlpha(GL_ONE_MINUS_SRC_ALPHA);
	}
	MaterialMan.addMaterial(config.material);
	SurfaceMan.addSurface(surface);

	bindTexturesToSamplers(config, cripter);

	_renderableArray.push_back(Shader::ShaderRenderable(surface, config.material, _mesh->data->rawMesh));
}

void ModelNode::declareShaderInputs(MaterialConfiguration &UNUSED(config), Shader::ShaderDescriptor &cripter) {
	cripter.declareInput(Shader::ShaderDescriptor::INPUT_POSITION0);
	cripter.declareInput(Shader::ShaderDescriptor::INPUT_NORMAL0);
	cripter.declareInput(Shader::ShaderDescriptor::INPUT_UV0);
}

void ModelNode::setupEnvMapSampler(MaterialConfiguration &config, Shader::ShaderDescriptor &cripter) {
	if (config.penvmap->getTexture().getImage().isCubeMap()) {
		cripter.declareInput(Shader::ShaderDescriptor::INPUT_UV_CUBE);

		cripter.declareSampler(Shader::ShaderDescriptor::SAMPLER_TEXTURE_7,
		                      Shader::ShaderDescriptor::SAMPLER_CUBE);

		cripter.connect(Shader::ShaderDescriptor::SAMPLER_TEXTURE_7,
		                Shader::ShaderDescriptor::INPUT_UV_CUBE,
		                Shader::ShaderDescriptor::ENV_CUBE);

	} else {
		cripter.declareInput(Shader::ShaderDescriptor::INPUT_UV_SPHERE);

		cripter.declareSampler(Shader::ShaderDescriptor::SAMPLER_TEXTURE_7,
		                       Shader::ShaderDescriptor::SAMPLER_2D);

		cripter.connect(Shader::ShaderDescriptor::SAMPLER_TEXTURE_7,
		                Shader::ShaderDescriptor::INPUT_UV_SPHERE,
		                Shader::ShaderDescriptor::ENV_SPHERE);
	}
}

void ModelNode::addBlendedUnderEnvMapPass(MaterialConfiguration &config, Shader::ShaderDescriptor &cripter) {
	config.materialName += config.penvmap->getName();

	// Figure out if a cube or sphere map is used.
	if (config.penvmap->getTexture().getImage().isCubeMap()) {
		if (!config.pmesh->isTransparent)
			config.materialFlags |= Shader::ShaderMaterial::MATERIAL_OPAQUE;

		cripter.addPass(Shader::ShaderDescriptor::ENV_CUBE,
		                Shader::ShaderDescriptor::BLEND_ONE);

	} else {
		/**
		 * Seems that, regardless of _isTransparent, anything with shperical env mapping is opaque. This mostly comes from
		 * NWN, where it's seen that things marked as transparent actually shouldn't be. It's assumed this carries over to
		 * other game titles as well.
		 */
		config.materialFlags |= Shader::ShaderMaterial::MATERIAL_OPAQUE;

		cripter.addPass(Shader::ShaderDescriptor::ENV_SPHERE,
		                Shader::ShaderDescriptor::BLEND_ONE);
	}
}

void ModelNode::setupShaderTexture(MaterialConfiguration &config, int textureIndex, Shader::ShaderDescriptor &cripter) {
	switch (textureIndex) {
	case 0:
		if (config.phandles[0].empty())
			break;

		config.materialName += config.phandles[0].getName();

		cripter.declareSampler(Shader::ShaderDescriptor::SAMPLER_TEXTURE_0,
		                       Shader::ShaderDescriptor::SAMPLER_2D);

		cripter.connect(Shader::ShaderDescriptor::SAMPLER_TEXTURE_0,
		                Shader::ShaderDescriptor::INPUT_UV0,
		                Shader::ShaderDescriptor::TEXTURE_DIFFUSE);

		if (config.phandles[0].getTexture().getTXI().getFeatures().blending) {
			config.materialFlags |= Shader::ShaderMaterial::MATERIAL_CUSTOM_BLEND;
			// For KotOR2, this is required to get some windows showing up properly.
			if (config.pmesh->hasTransparencyHint &&
					!(config.materialFlags & Shader::ShaderMaterial::MATERIAL_OPAQUE)) {
				config.materialFlags |= Shader::ShaderMaterial::MATERIAL_TRANSPARENT;
			}
		}

		// Check to see if it's actually a decal texture.
		if (config.phandles[0].getTexture().getTXI().getFeatures().decal)
			config.materialFlags |= Shader::ShaderMaterial::MATERIAL_DECAL;

		if (config.penvmap && (config.envmapmode == kModeEnvironmentBlendedUnder)) {
			cripter.addPass(Shader::ShaderDescriptor::TEXTURE_DIFFUSE,
			                Shader::ShaderDescriptor::BLEND_SRC_ALPHA);
		} else {
			cripter.addPass(Shader::ShaderDescriptor::TEXTURE_DIFFUSE,
			                Shader::ShaderDescriptor::BLEND_ONE);
		}

		break;

	case 1:
		if (config.phandles[1].empty())
			break;

		config.materialName += "." + config.phandles[1].getName();

		cripter.declareSampler(Shader::ShaderDescriptor::SAMPLER_TEXTURE_1,
		                       Shader::ShaderDescriptor::SAMPLER_2D);

		cripter.connect(Shader::ShaderDescriptor::SAMPLER_TEXTURE_1,
		                Shader::ShaderDescriptor::INPUT_UV0,
		                Shader::ShaderDescriptor::TEXTURE_LIGHTMAP);

		cripter.addPass(Shader::ShaderDescriptor::TEXTURE_LIGHTMAP,
		                Shader::ShaderDescriptor::BLEND_MULTIPLY);

		break;

	case 2:
		if (!config.phandles[2].empty()) {
			config.materialName += ".";
			config.materialName += config.phandles[2].getName();

			cripter.declareSampler(Graphics::Shader::ShaderDescriptor::SAMPLER_TEXTURE_2,
			                       Graphics::Shader::ShaderDescriptor::SAMPLER_2D);

		} else {
			cripter.addPass(Shader::ShaderDescriptor::FORCE_OPAQUE,
			                Shader::ShaderDescriptor::BLEND_IGNORED);
		}
		break;

	case 3:
		cripter.addPass(Shader::ShaderDescriptor::FORCE_OPAQUE,
		                Shader::ShaderDescriptor::BLEND_IGNORED);

		break;
	}
}

void ModelNode::addBlendedOverEnvMapPass(MaterialConfiguration &config, Shader::ShaderDescriptor &cripter) {
	config.materialName += config.penvmap->getName();

	// Figure out if a cube or sphere map is used.
	if (config.penvmap->getTexture().getImage().isCubeMap()) {
		cripter.addPass(Shader::ShaderDescriptor::ENV_CUBE,
		                Shader::ShaderDescriptor::BLEND_DST_ALPHA);

	} else {
		cripter.addPass(Shader::ShaderDescriptor::ENV_SPHERE,
		                Shader::ShaderDescriptor::BLEND_DST_ALPHA);
	}
}

void ModelNode::bindTexturesToSamplers(MaterialConfiguration &config, Shader::ShaderDescriptor &UNUSED(cripter)) {
	Shader::ShaderSampler *sampler;

	if (config.penvmap) {
		sampler = (Shader::ShaderSampler *)(config.material->getVariableData("sampler_7_id"));
		sampler->handle = *config.penvmap;
	}

	if ((config.textureCount > 0) && !config.phandles[0].empty()) {
		sampler = (Shader::ShaderSampler *)(config.material->getVariableData("sampler_0_id"));
		sampler->handle = config.phandles[0];
	}

	if ((config.textureCount > 1) && !config.phandles[1].empty()) {
		sampler = (Shader::ShaderSampler *)(config.material->getVariableData("sampler_1_id"));
		sampler->handle = config.phandles[1];
	}

	if ((config.textureCount > 2) && !config.phandles[2].empty()) {
		sampler = (Shader::ShaderSampler *)(config.material->getVariableData("sampler_2_id"));
		sampler->handle = config.phandles[2];
	}
}

} // End of namespace Aurora

} // End of namespace Graphics
