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
 *  Handling BioWare's DLGs (dialog / conversation files).
 */

/* See BioWare's own specs released for Neverwinter Nights modding
 * (<https://github.com/xoreos/xoreos-docs/tree/master/specs/bioware>)
 */

#include <cassert>

#include "src/common/strutil.h"
#include "src/common/error.h"
#include "src/common/readstream.h"
#include "src/common/debug.h"

#include "src/aurora/gff3file.h"
#include "src/aurora/dlgfile.h"

#include "src/aurora/nwscript/types.h"
#include "src/aurora/nwscript/variable.h"
#include "src/aurora/nwscript/ncsfile.h"

static const uint32_t kDLGID = MKTAG('D', 'L', 'G', ' ');

namespace Aurora {

/** Read a numeric field whatever its stored type (KotOR stores some as ints). */
static double getOptionalNumber(const GFF3Struct &gff, const Common::UString &field, double def = 0.0) {
	try {
		switch (gff.getFieldType(field)) {
			case GFF3Struct::kFieldTypeNone:
				return def;

			case GFF3Struct::kFieldTypeFloat:
			case GFF3Struct::kFieldTypeDouble:
				return gff.getDouble(field, def);

			case GFF3Struct::kFieldTypeChar:
			case GFF3Struct::kFieldTypeSint16:
			case GFF3Struct::kFieldTypeSint32:
			case GFF3Struct::kFieldTypeSint64:
				return static_cast<double>(gff.getSint(field));

			case GFF3Struct::kFieldTypeByte:
			case GFF3Struct::kFieldTypeUint16:
			case GFF3Struct::kFieldTypeUint32:
			case GFF3Struct::kFieldTypeUint64:
				return static_cast<double>(gff.getUint(field));

			default: {
				double value = def;
				Common::parseString(gff.getString(field), value);
				return value;
			}
		}
	} catch (...) {
		debugC(Common::kDebugEngineLogic, 2, "DLGFile: Ignoring non-numeric field \"%s\"", field.c_str());
	}

	return def;
}

/** Like getOptionalNumber(), for unsigned fields; negative values (-1) map to def. */
static uint32_t getOptionalUint(const GFF3Struct &gff, const Common::UString &field, uint32_t def = 0) {
	const double value = getOptionalNumber(gff, field, def);
	return (value < 0.0 || value > 4294967295.0) ? def : static_cast<uint32_t>(value);
}

static Common::UString getOptionalString(const GFF3Struct &gff, const Common::UString &field) {
	try {
		return gff.getString(field);
	} catch (...) {
		debugC(Common::kDebugEngineLogic, 2, "DLGFile: Ignoring non-string optional field \"%s\"", field.c_str());
	}

	return "";
}

DLGFile::DLGFile(Common::SeekableReadStream *dlg, NWScript::Object *owner, bool repairNWNPremium) :
	_owner(owner), _ended(true) {

	assert(dlg);

	GFF3File gff(dlg, kDLGID, repairNWNPremium);

	load(gff.getTopLevel());

	_currentEntry = _entriesNPC.end();
}

DLGFile::DLGFile(const Common::UString &dlg, NWScript::Object *owner, bool repairNWNPremium) :
	_owner(owner), _ended(true) {

	GFF3File gff(dlg, kFileTypeDLG, kDLGID, repairNWNPremium);

	load(gff.getTopLevel());
}

DLGFile::~DLGFile() {
	abortConversation();
}

bool DLGFile::getNoZoomIn() const {
	return _noZoomIn;
}

uint32_t DLGFile::getDelayEntry() const {
	return _delayEntry;
}

uint32_t DLGFile::getDelayReply() const {
	return _delayReply;
}

bool DLGFile::isSkippable() const {
	return _skippable;
}

const Common::UString &DLGFile::getCameraModel() const {
	return _cameraModel;
}

uint32_t DLGFile::getConversationType() const {
	return _conversationType;
}

bool DLGFile::isAnimatedCut() const {
	return _animatedCut;
}

const std::vector<DLGFile::Stunt> &DLGFile::getStunts() const {
	return _stunts;
}

bool DLGFile::hasEnded() const {
	return _ended;
}

void DLGFile::startConversation() {
	abortConversation();

	_currentEntry = _entriesNPC.end();
	_currentReplies.clear();

	if (evaluateEntries(_entriesStart, _currentEntry)) {
		evaluateReplies(_currentEntry->replies, _currentReplies);

		runScript(_currentEntry->script1);
		runScript(_currentEntry->script2);
	}

	_ended = false;
}

void DLGFile::abortConversation() {
	if (_ended)
		return;

	runScript(_convAbort);

	_currentEntry = _entriesNPC.end();
	_currentReplies.clear();

	_ended = true;
}

void DLGFile::pickReply(uint32_t id) {
	if (_ended || (id == kInvalidLine))
		return;

	if ((id == kEndLine) || ((_currentEntry == _entriesNPC.end()))) {
		runScript(_convEnd);

		_ended = true;
		return;
	}

	assert(id < _entriesPC.size());

	_currentEntry = _entriesPC.begin() + id;
	_currentReplies.clear();

	runScript(_currentEntry->script1);
	runScript(_currentEntry->script2);

	if (evaluateEntries(_currentEntry->replies, _currentEntry)) {
		evaluateReplies(_currentEntry->replies, _currentReplies);

		runScript(_currentEntry->script1);
		runScript(_currentEntry->script2);
	} else {
		runScript(_convEnd);
		_ended = true;
	}
}

const DLGFile::Line *DLGFile::getCurrentEntry() const {
	if (_currentEntry == _entriesNPC.end())
		return 0;

	return &_currentEntry->line;
}

const std::vector<const DLGFile::Line *> &DLGFile::getCurrentReplies() const {
	return _currentReplies;
}

const DLGFile::Line *DLGFile::getOneLiner() const {
	for (std::vector<Link>::const_iterator e = _entriesStart.begin();
	     e != _entriesStart.end(); ++e) {

		std::vector<Entry>::const_iterator line = _entriesNPC.begin() + e->index;
		if (!line->replies.empty() || !runScript(line->script1) || !runScript(line->script2))
			continue;

		return &line->line;
	}

	return 0;
}

void DLGFile::load(const GFF3Struct &dlg) {
	// General properties

	_delayEntry = dlg.getUint("DelayEntry", 0);
	_delayReply = dlg.getUint("DelayReply", 0);

	_convAbort.name = getOptionalString(dlg, "EndConverAbort");
	_convAbort.negate = false;
	_convEnd.name   = getOptionalString(dlg, "EndConversation");
	_convEnd.negate = false;

	_noZoomIn = !dlg.getBool("PreventZoomIn", true);

	_skippable = dlg.getBool("Skippable", true);
	if (dlg.hasField("StuntList")) {
		try {
			for (const GFF3Struct *stunt : dlg.getList("StuntList")) {
				if (!stunt)
					continue;

				Stunt entry;
				entry.participant = getOptionalString(*stunt, "Participant");
				entry.stuntModel  = getOptionalString(*stunt, "StuntModel");
				if (entry.participant.empty())
					entry.participant = "OWNER";
				if (!entry.stuntModel.empty())
					_stunts.push_back(entry);
			}
		} catch (...) {
			// Not a list: no stunts.
		}
	}

	_cameraModel      = getOptionalString(dlg, "CameraModel");
	_conversationType = getOptionalUint(dlg, "ConversationType");
	_animatedCut      = getOptionalNumber(dlg, "AnimatedCut", 0.0) != 0.0;

	// NPC lines ("entries")

	const GFF3List &entries = dlg.getList("EntryList");
	_entriesNPC.reserve(entries.size());

	readEntries(entries, _entriesNPC, false);

	// PC lines ("replies")

	const GFF3List &replies = dlg.getList("ReplyList");
	_entriesPC.reserve(replies.size());

	readEntries(replies, _entriesPC, true);

	// Starting lines (greetings)

	const GFF3List &starters = dlg.getList("StartingList");
	_entriesStart.reserve(starters.size());

	readLinks(starters, _entriesStart);
}

void DLGFile::readEntries(const GFF3List &list, std::vector<Entry> &entries, bool isPC) {
	for (GFF3List::const_iterator e = list.begin(); e != list.end(); ++e) {
		entries.push_back(Entry());

		Entry &entry = entries.back();

		entry.isPC = isPC;

		entry.line.id = entries.size() - 1;

		readEntry(**e, entry);
	}
}

void DLGFile::readLinks(const GFF3List &list, std::vector<Link> &links) {
	for (GFF3List::const_iterator l = list.begin(); l != list.end(); ++l) {
		links.push_back(Link());

		readLink(**l, links.back());
	}
}

void DLGFile::readEntry(const GFF3Struct &gff, Entry &entry) {
	entry.script1.name = getOptionalString(gff, "Script");
	entry.script2.name = getOptionalString(gff, "Script2");

	entry.script1.parameters.resize(5);
	entry.script2.parameters.resize(5);
	for (int i = 0; i < 5; ++i) {
		entry.script1.parameters[i] = gff.getSint("ActionParam" + Common::composeString(i + 1));
		entry.script2.parameters[i] = gff.getSint("ActionParam" + Common::composeString(i + 1) + "b");
	}

	entry.script1.parameterString = getOptionalString(gff, "ActionParamStrA");
	entry.script2.parameterString = getOptionalString(gff, "ActionParamStrB");

	entry.line.speaker = getOptionalString(gff, "Speaker");

	gff.getLocString("Text", entry.line.text);

	entry.line.sound = getOptionalString(gff, "Sound");

	entry.line.voice = getOptionalString(gff, "VO_ResRef");

	entry.line.animation = gff.getUint("Animation", 0);

	entry.line.quest      = getOptionalString(gff, "Quest");
	entry.line.questEntry = gff.getUint("QuestEntry", 0xFFFFFFFF);

	entry.line.plotIndex        = static_cast<int32_t>(gff.getSint("PlotIndex", -1));
	entry.line.plotXPPercentage = static_cast<float>(gff.getDouble("PlotXPPercentage", 1.0));

	entry.line.listener    = getOptionalString(gff, "Listener");

	entry.line.cameraModel = getOptionalString(gff, "CameraModel");
	entry.line.cameraID    = getOptionalUint(gff, "CameraID");
	entry.line.cameraAngle = static_cast<float>(getOptionalNumber(gff, "CameraAngle"));
	entry.line.cameraAnimation = getOptionalUint(gff, "CameraAnimation");
	entry.line.camFieldOfView  = static_cast<float>(getOptionalNumber(gff, "CamFieldOfView"));
	entry.line.delay = getOptionalUint(gff, "Delay", kInvalidLine);

	if (gff.hasField("AnimList")) {
		for (const GFF3Struct *anim : gff.getList("AnimList")) {
			if (!anim)
				continue;

			Animation animation;
			animation.participant = getOptionalString(*anim, "Participant");
			animation.animation   = getOptionalUint(*anim, "Animation");
			entry.line.animations.push_back(animation);
		}
	}
	entry.line.camVidEffect= gff.getUint("CamVidEffect", 0);
	entry.line.fadeType    = gff.getUint("FadeType", 0);
	entry.line.fadeLength  = static_cast<float>(getOptionalNumber(gff, "FadeLength", 0.0));
	entry.line.fadeDelay   = static_cast<float>(getOptionalNumber(gff, "FadeDelay", 0.0));
	entry.line.fadeColor[0] = entry.line.fadeColor[1] = entry.line.fadeColor[2] = 0.0f;
	if (gff.hasField("FadeColor")) {
		try {
			float r, g, b;
			gff.getVector("FadeColor", r, g, b);
			entry.line.fadeColor[0] = r;
			entry.line.fadeColor[1] = g;
			entry.line.fadeColor[2] = b;
		} catch (...) {
			// Not a vector: keep black.
		}
	}

	entry.line.emotion     = gff.getUint("Emotion", 0);
	entry.line.facialAnim  = gff.getUint("FacialAnim", 0);

	entry.line.waitFlags   = gff.getUint("WaitFlags", 0);
	entry.line.cameraHostile = gff.getUint("CameraHostile", 0);

	const GFF3List *replies = 0;

	if      (gff.hasField("RepliesList"))
		replies = &gff.getList("RepliesList");
	else if (gff.hasField("EntriesList"))
		replies = &gff.getList("EntriesList");

	if (replies) {
		entry.replies.reserve(replies->size());

		readLinks(*replies, entry.replies);
	}

	entry.line.isEnd = entry.replies.empty();
}

void DLGFile::readLink(const GFF3Struct &gff, Link &link) {
	link.index  = gff.getUint("Index", 0xFFFFFFFF);
	link.active1.name = getOptionalString(gff, "Active");
	link.active2.name = getOptionalString(gff, "Active2");

	link.active1.parameters.resize(5);
	link.active2.parameters.resize(5);
	for (int i = 0; i < 5; ++i) {
		link.active1.parameters[i] = gff.getSint("Param" + Common::composeString(i + 1));
		link.active2.parameters[i] = gff.getSint("Param" + Common::composeString(i + 1) + "b");
	}

	link.active1.parameterString = getOptionalString(gff, "ParamStrA");
	link.active2.parameterString = getOptionalString(gff, "ParamStrB");

	link.active1.negate = gff.getBool("Not", false);
	link.active2.negate = gff.getBool("Not2", false);
}

bool DLGFile::evaluateEntries(const std::vector<Link> &entries,
                              std::vector<Entry>::iterator &active) {

	active = _entriesNPC.end();

	for (std::vector<Link>::const_iterator e = entries.begin(); e != entries.end(); ++e) {
		if (!runScript(e->active1) || !runScript(e->active2))
			continue;

		if (e->index >= _entriesNPC.size()) {
			warning("DLGFile::evaluateEntries(): Entry index %u out of range (%zu)",
			        e->index, _entriesNPC.size());
			continue;
		}

		active = _entriesNPC.begin() + e->index;
		break;
	}

	return active != _entriesNPC.end();
}

bool DLGFile::evaluateReplies(const std::vector<Link> &entries,
                              std::vector<const Line *> &active) {

	active.clear();

	active.reserve(entries.size());
	for (std::vector<Link>::const_iterator e = entries.begin(); e != entries.end(); ++e) {
		if (!runScript(e->active1) || !runScript(e->active2))
			continue;

		if (e->index >= _entriesPC.size()) {
			warning("DLGFile::evaluateReplies(): Reply index %u out of range (%zu)",
			        e->index, _entriesPC.size());
			continue;
		}

		active.push_back(&_entriesPC[e->index].line);
	}

	return !active.empty();
}

bool DLGFile::runScript(const Script &script) const {
	if (script.name.empty())
		return true;

	try {
		NWScript::NCSFile ncs(script.name);

		ncs.setParameters(script.parameters);
		ncs.setParameterString(script.parameterString);

		const NWScript::Variable &retVal = ncs.run(_owner);
		if (retVal.getType() == NWScript::kTypeInt)
			return script.negate ? (retVal.getInt() == 0) : (retVal.getInt() != 0);
		if (retVal.getType() == NWScript::kTypeFloat)
			return script.negate ? (retVal.getFloat() == 0.0f) : (retVal.getFloat() != 0.0f);

		return true;

	} catch (...) {
		Common::exceptionDispatcherWarning("Failed running dialog script \"%s\"", script.name.c_str());
		return false;
	}

	return true;
}

} // End of namespace Aurora
