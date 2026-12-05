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
 *  Star Wars: Knights of the Old Republic engine functions doing mathematical operations.
 */

#include "src/common/util.h"
#include "src/common/maths.h"

#include "src/aurora/nwscript/functioncontext.h"

#include "src/engines/kotorbase/script/functions.h"

namespace Engines {

namespace KotORBase {

void Functions::abs(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = ABS(ctx.getParams()[0].getInt());
}

void Functions::fabs(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = ABS(ctx.getParams()[0].getFloat());
}

void Functions::cos(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = cosf(Common::deg2rad(ctx.getParams()[0].getFloat()));
}

void Functions::sin(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = sinf(Common::deg2rad(ctx.getParams()[0].getFloat()));
}

void Functions::tan(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = tanf(Common::deg2rad(ctx.getParams()[0].getFloat()));
}

void Functions::acos(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = Common::rad2deg(acosf(ctx.getParams()[0].getFloat()));
}

void Functions::asin(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = Common::rad2deg(asinf(ctx.getParams()[0].getFloat()));
}

void Functions::atan(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = Common::rad2deg(atanf(ctx.getParams()[0].getFloat()));
}

void Functions::log(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = logf(ctx.getParams()[0].getFloat());
}

void Functions::pow(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = powf(ctx.getParams()[0].getFloat(), ctx.getParams()[1].getFloat());
}

void Functions::sqrt(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = sqrtf(ctx.getParams()[0].getFloat());
}

void Functions::random(Aurora::NWScript::FunctionContext &ctx) {
	// Random(n) gives 0 to n-1; anything below 1 has no valid range.
	const int32_t n = ctx.getParams()[0].getInt();

	ctx.getReturn() = (n > 0) ? getRandom(0, n - 1) : 0;
}

void Functions::d2(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 2, ctx.getParams()[0].getInt());
}

void Functions::d3(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 3, ctx.getParams()[0].getInt());
}

void Functions::d4(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 4, ctx.getParams()[0].getInt());
}

void Functions::d6(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 6, ctx.getParams()[0].getInt());
}

void Functions::d8(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 8, ctx.getParams()[0].getInt());
}

void Functions::d10(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 10, ctx.getParams()[0].getInt());
}

void Functions::d12(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 12, ctx.getParams()[0].getInt());
}

void Functions::d20(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 20, ctx.getParams()[0].getInt());
}

void Functions::d100(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = getRandom(1, 100, ctx.getParams()[0].getInt());
}

void Functions::intToFloat(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = (float) ctx.getParams()[0].getInt();
}

void Functions::floatToInt(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = (int32_t) ctx.getParams()[0].getFloat();
}

void Functions::vector(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn().setVector(ctx.getParams()[0].getFloat(),
	                          ctx.getParams()[1].getFloat(),
	                          ctx.getParams()[2].getFloat());
}

void Functions::vectorMagnitude(Aurora::NWScript::FunctionContext &ctx) {
	float x, y, z;
	ctx.getParams()[0].getVector(x, y, z);

	ctx.getReturn() = sqrtf(x*x + y*y + z*z);
}

void Functions::vectorNormalize(Aurora::NWScript::FunctionContext &ctx) {
	float x, y, z;
	ctx.getParams()[0].getVector(x, y, z);

	const float length = sqrtf(x*x + y*y + z*z);
	if (length <= 0.0f) {
		// A zero vector has no direction; return it unchanged instead of NaNs.
		ctx.getReturn().setVector(0.0f, 0.0f, 0.0f);
		return;
	}

	ctx.getReturn().setVector(x / length, y / length, z / length);
}

void Functions::roundsToSeconds(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<float>(ctx.getParams()[0].getInt()) * 6.0f;
}

void Functions::hoursToSeconds(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<float>(ctx.getParams()[0].getInt()) * 3600.0f;
}

void Functions::turnsToSeconds(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = static_cast<float>(ctx.getParams()[0].getInt()) * 60.0f;
}

void Functions::feetToMeters(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = ctx.getParams()[0].getFloat() * 0.3048f;
}

void Functions::yardsToMeters(Aurora::NWScript::FunctionContext &ctx) {
	ctx.getReturn() = ctx.getParams()[0].getFloat() * 0.9144f;
}

void Functions::angleToVector(Aurora::NWScript::FunctionContext &ctx) {
	float rad = Common::deg2rad(ctx.getParams()[0].getFloat());
	ctx.getReturn().setVector(cosf(rad), sinf(rad), 0.0f);
}

void Functions::vectorToAngle(Aurora::NWScript::FunctionContext &ctx) {
	float x, y, z;
	ctx.getParams()[0].getVector(x, y, z);
	// 0 to 360 degrees, the same range as GetFacing().
	float angle = Common::rad2deg(atan2f(y, x));
	if (angle < 0.0f)
		angle += 360.0f;

	ctx.getReturn() = angle;
}

} // End of namespace KotORBase

} // End of namespace Engines
