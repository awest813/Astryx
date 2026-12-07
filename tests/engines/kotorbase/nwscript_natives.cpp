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
 *  Unit tests for KotOR NWScript natives that only manipulate their
 *  FunctionContext: return types must match the signature (the VM throws on a
 *  mismatch) and parameters must not be read past the declared count.
 */

#include "gtest/gtest.h"

#include <cstdlib>

#include "src/common/ustring.h"

#include "src/aurora/nwscript/types.h"
#include "src/aurora/nwscript/variable.h"
#include "src/aurora/nwscript/functioncontext.h"

#include "src/engines/kotorbase/game.h"
#include "src/engines/kotorbase/effect.h"
#include "src/engines/kotorbase/script/functions.h"

using namespace Engines::KotORBase;

using Aurora::NWScript::FunctionContext;
using Aurora::NWScript::Signature;
using Aurora::NWScript::kTypeInt;
using Aurora::NWScript::kTypeFloat;
using Aurora::NWScript::kTypeString;
using Aurora::NWScript::kTypeEngineType;
using Aurora::NWScript::kTypeVector;

namespace {

/** The natives under test never touch the game; it only has to exist. */
class TestGame : public Game {
public:
	TestGame() : Game(dummyConsole()) {}

	bool hasModule(const Common::UString &) const override { return false; }
	Functions &getFunctions() override { std::abort(); }
	void run() override {}
	void showLevelUpGUI(Creature *) override {}
	void openStoreGUI(const Common::UString &) override {}

protected:
	const Common::UString &getDefaultMenuMusic() const override {
		static const Common::UString kMusic;
		return kMusic;
	}

private:
	static Engines::Console &dummyConsole() {
		// Game only stores the console's address.
		alignas(16) static unsigned char storage[16];
		return reinterpret_cast<Engines::Console &>(storage);
	}
};

class TestFunctions : public Functions {
public:
	explicit TestFunctions(Game &game) : Functions(game) {}

	void registerFunctions() override {}

	using Functions::getStringLeft;
	using Functions::getStringRight;
	using Functions::roundsToSeconds;
	using Functions::hoursToSeconds;
	using Functions::turnsToSeconds;
	using Functions::effectPoison;
	using Functions::effectSeeInvisible;
	using Functions::effectLinkEffects;
	using Functions::effectDisguise;
	using Functions::getEffectType;
	using Functions::setEffectIcon;
	using Functions::stringToInt;
	using Functions::stringToFloat;
	using Functions::random;
	using Functions::vectorNormalize;
	using Functions::vectorToAngle;
	using Functions::getTimeHour;
	using Functions::getTimeMinute;
	using Functions::getTimeSecond;
	using Functions::getTimeMillisecond;
};

struct NativeFixture {
	TestGame game;
	TestFunctions functions { game };
};

Common::UString callString(void (TestFunctions::*fn)(FunctionContext &),
                           const Common::UString &str, int n) {
	NativeFixture f;
	FunctionContext ctx("test");
	ctx.setSignature(Signature { kTypeString, kTypeString, kTypeInt });
	ctx.getParams()[0] = str;
	ctx.getParams()[1] = static_cast<int32_t>(n);

	(f.functions.*fn)(ctx);
	return ctx.getReturn().getString();
}

float callIntToFloat(void (TestFunctions::*fn)(FunctionContext &), int n) {
	NativeFixture f;
	FunctionContext ctx("test");
	ctx.setSignature(Signature { kTypeFloat, kTypeInt });
	ctx.getParams()[0] = static_cast<int32_t>(n);

	(f.functions.*fn)(ctx);
	return ctx.getReturn().getFloat();
}

int32_t callStringToInt(const Common::UString &str) {
	NativeFixture f;
	FunctionContext ctx("StringToInt");
	ctx.setSignature(Signature { kTypeInt, kTypeString });
	ctx.getParams()[0] = str;

	f.functions.stringToInt(ctx);
	return ctx.getReturn().getInt();
}

float callStringToFloat(const Common::UString &str) {
	NativeFixture f;
	FunctionContext ctx("StringToFloat");
	ctx.setSignature(Signature { kTypeFloat, kTypeString });
	ctx.getParams()[0] = str;

	f.functions.stringToFloat(ctx);
	return ctx.getReturn().getFloat();
}

float callVectorToAngle(float x, float y) {
	NativeFixture f;
	FunctionContext ctx("VectorToAngle");
	ctx.setSignature(Signature { kTypeFloat, kTypeVector });
	ctx.getParams()[0].setVector(x, y, 0.0f);

	f.functions.vectorToAngle(ctx);
	return ctx.getReturn().getFloat();
}

} // End of anonymous namespace

GTEST_TEST(KotORNWScriptNatives, getStringLeft) {
	EXPECT_STREQ(callString(&TestFunctions::getStringLeft, "abc", 2).c_str(), "ab");
	EXPECT_STREQ(callString(&TestFunctions::getStringLeft, "abc", 3).c_str(), "abc");
	EXPECT_STREQ(callString(&TestFunctions::getStringLeft, "abc", 7).c_str(), "abc");
	EXPECT_STREQ(callString(&TestFunctions::getStringLeft, "abc", 0).c_str(), "");
	EXPECT_STREQ(callString(&TestFunctions::getStringLeft, "abc", -1).c_str(), "");
}

GTEST_TEST(KotORNWScriptNatives, getStringRight) {
	EXPECT_STREQ(callString(&TestFunctions::getStringRight, "abc", 1).c_str(), "c");
	EXPECT_STREQ(callString(&TestFunctions::getStringRight, "abc", 3).c_str(), "abc");
	EXPECT_STREQ(callString(&TestFunctions::getStringRight, "abc", 4).c_str(), "abc");
	EXPECT_STREQ(callString(&TestFunctions::getStringRight, "abc", 0).c_str(), "");
}

GTEST_TEST(KotORNWScriptNatives, timeConversionsReturnFloat) {
	EXPECT_FLOAT_EQ(callIntToFloat(&TestFunctions::roundsToSeconds, 2), 12.0f);
	EXPECT_FLOAT_EQ(callIntToFloat(&TestFunctions::turnsToSeconds, 2), 120.0f);
	EXPECT_FLOAT_EQ(callIntToFloat(&TestFunctions::hoursToSeconds, 1), 3600.0f);
}

GTEST_TEST(KotORNWScriptNatives, effectPoisonReadsOnlyPoisonType) {
	NativeFixture f;
	FunctionContext ctx("EffectPoison");
	ctx.setSignature(Signature { kTypeEngineType, kTypeInt });
	ctx.getParams()[0] = static_cast<int32_t>(5);

	f.functions.effectPoison(ctx);

	const Effect *effect = dynamic_cast<const Effect *>(ctx.getReturn().getEngineType());
	ASSERT_NE(effect, nullptr);
	EXPECT_EQ(effect->getType(), kKotOREffectPoison);
	EXPECT_GT(effect->getAmount(), 0);
}

GTEST_TEST(KotORNWScriptNatives, effectSeeInvisibleTakesNoParameters) {
	NativeFixture f;
	FunctionContext ctx("EffectSeeInvisible");
	ctx.setSignature(Signature { kTypeEngineType });

	f.functions.effectSeeInvisible(ctx);

	const Effect *effect = dynamic_cast<const Effect *>(ctx.getReturn().getEngineType());
	ASSERT_NE(effect, nullptr);
	EXPECT_EQ(effect->getType(), kKotOREffectSeeInvisible);
}

GTEST_TEST(KotORNWScriptNatives, effectLinkEffectsKeepsBothParts) {
	NativeFixture f;
	FunctionContext ctx("EffectLinkEffects");
	ctx.setSignature(Signature { kTypeEngineType, kTypeEngineType, kTypeEngineType });

	const Effect visual(kKotOREffectVisual, 42);
	const Effect damage(kKotOREffectDamage, 7);

	// EffectLinkEffects(eChild, eParent): the parent, with the child linked to it.
	ctx.getParams()[0] = &visual;
	ctx.getParams()[1] = &damage;
	f.functions.effectLinkEffects(ctx);

	const Effect *linked = dynamic_cast<const Effect *>(ctx.getReturn().getEngineType());
	ASSERT_NE(linked, nullptr);
	EXPECT_EQ(linked->getType(), kKotOREffectDamage);
	EXPECT_EQ(linked->getAmount(), 7);
	ASSERT_EQ(linked->getLinkedEffects().size(), 1u);
	EXPECT_EQ(linked->getLinkedEffects()[0].getType(), kKotOREffectVisual);
	EXPECT_EQ(linked->getLinkedEffects()[0].getAmount(), 42);

	ctx.getParams()[0] = &damage;
	ctx.getParams()[1] = &visual;
	f.functions.effectLinkEffects(ctx);

	linked = dynamic_cast<const Effect *>(ctx.getReturn().getEngineType());
	ASSERT_NE(linked, nullptr);
	EXPECT_EQ(linked->getType(), kKotOREffectVisual);
	EXPECT_TRUE(linked->hasPart(kKotOREffectDamage));
}

GTEST_TEST(KotORNWScriptNatives, setEffectIconReturnsEffect) {
	NativeFixture f;
	FunctionContext ctx("SetEffectIcon");
	ctx.setSignature(Signature { kTypeEngineType, kTypeEngineType, kTypeInt });

	const Effect haste(kKotOREffectHaste, 3);
	ctx.getParams()[0] = &haste;
	ctx.getParams()[1] = static_cast<int32_t>(12);

	f.functions.setEffectIcon(ctx);

	const Effect *effect = dynamic_cast<const Effect *>(ctx.getReturn().getEngineType());
	ASSERT_NE(effect, nullptr);
	EXPECT_EQ(effect->getType(), kKotOREffectHaste);
	EXPECT_EQ(effect->getAmount(), 3);
}

GTEST_TEST(KotORNWScriptNatives, stringToIntIsDecimalLikeAtoi) {
	EXPECT_EQ(callStringToInt("42"), 42);
	EXPECT_EQ(callStringToInt("-7"), -7);
	EXPECT_EQ(callStringToInt("08"), 8);   // Not invalid octal
	EXPECT_EQ(callStringToInt("010"), 10); // Not octal 8
	EXPECT_EQ(callStringToInt(" 12"), 12);
	EXPECT_EQ(callStringToInt("12abc"), 12);
	EXPECT_EQ(callStringToInt("abc"), 0);
	EXPECT_EQ(callStringToInt(""), 0);
}

GTEST_TEST(KotORNWScriptNatives, stringToFloatLikeAtof) {
	EXPECT_FLOAT_EQ(callStringToFloat("1.5"), 1.5f);
	EXPECT_FLOAT_EQ(callStringToFloat("2.5m"), 2.5f);
	EXPECT_FLOAT_EQ(callStringToFloat("x"), 0.0f);
	EXPECT_FLOAT_EQ(callStringToFloat(""), 0.0f);
}

GTEST_TEST(KotORNWScriptNatives, randomWithoutRangeIsZero) {
	NativeFixture f;
	FunctionContext ctx("Random");
	ctx.setSignature(Signature { kTypeInt, kTypeInt });

	for (int32_t n : { 0, -5 }) {
		ctx.getParams()[0] = n;
		f.functions.random(ctx);
		EXPECT_EQ(ctx.getReturn().getInt(), 0);
	}

	ctx.getParams()[0] = static_cast<int32_t>(1);
	f.functions.random(ctx);
	EXPECT_EQ(ctx.getReturn().getInt(), 0);

	ctx.getParams()[0] = static_cast<int32_t>(3);
	for (int i = 0; i < 50; ++i) {
		f.functions.random(ctx);
		EXPECT_GE(ctx.getReturn().getInt(), 0);
		EXPECT_LT(ctx.getReturn().getInt(), 3);
	}
}

GTEST_TEST(KotORNWScriptNatives, vectorNormalizeOfZeroIsZero) {
	NativeFixture f;
	FunctionContext ctx("VectorNormalize");
	ctx.setSignature(Signature { kTypeVector, kTypeVector });
	ctx.getParams()[0].setVector(0.0f, 0.0f, 0.0f);

	f.functions.vectorNormalize(ctx);

	float x, y, z;
	ctx.getReturn().getVector(x, y, z);
	EXPECT_FLOAT_EQ(x, 0.0f);
	EXPECT_FLOAT_EQ(y, 0.0f);
	EXPECT_FLOAT_EQ(z, 0.0f);

	ctx.getParams()[0].setVector(3.0f, 0.0f, 4.0f);
	f.functions.vectorNormalize(ctx);
	ctx.getReturn().getVector(x, y, z);
	EXPECT_FLOAT_EQ(x, 0.6f);
	EXPECT_FLOAT_EQ(z, 0.8f);
}

GTEST_TEST(KotORNWScriptNatives, vectorToAngleMatchesGetFacingRange) {
	EXPECT_NEAR(callVectorToAngle( 1.0f,  0.0f),   0.0f, 0.001f);
	EXPECT_NEAR(callVectorToAngle( 0.0f,  1.0f),  90.0f, 0.001f);
	EXPECT_NEAR(callVectorToAngle(-1.0f,  0.0f), 180.0f, 0.001f);
	EXPECT_NEAR(callVectorToAngle( 0.0f, -1.0f), 270.0f, 0.001f);
}

GTEST_TEST(KotORNWScriptNatives, timeComponentsWrapToClockRanges) {
	NativeFixture f;
	auto callInt = [&](const char *name, void (TestFunctions::*fn)(FunctionContext &)) {
		FunctionContext ctx(name);
		ctx.setSignature(Signature { kTypeInt });
		(f.functions.*fn)(ctx);
		return ctx.getReturn().getInt();
	};

	const int h  = callInt("GetTimeHour",        &TestFunctions::getTimeHour);
	const int m  = callInt("GetTimeMinute",      &TestFunctions::getTimeMinute);
	const int s  = callInt("GetTimeSecond",      &TestFunctions::getTimeSecond);
	const int ms = callInt("GetTimeMillisecond", &TestFunctions::getTimeMillisecond);

	EXPECT_GE(h, 0);
	EXPECT_LT(h, 24);
	EXPECT_GE(m, 0);
	EXPECT_LT(m, 60);
	EXPECT_GE(s, 0);
	EXPECT_LT(s, 60);
	EXPECT_GE(ms, 0);
	EXPECT_LT(ms, 1000);
}

GTEST_TEST(KotORNWScriptNatives, effectDisguiseHasRetailEffectType) {
	NativeFixture f;
	FunctionContext ctx("EffectDisguise");
	ctx.setSignature(Signature { kTypeEngineType, kTypeInt });
	ctx.getParams()[0] = static_cast<int32_t>(487); // Environmental suit appearance.2da row

	f.functions.effectDisguise(ctx);

	const Effect *eff = dynamic_cast<const Effect *>(ctx.getReturn().getEngineType());
	ASSERT_NE(eff, nullptr);
	EXPECT_EQ(eff->getType(), kKotOREffectDisguise);
	EXPECT_EQ(static_cast<int>(eff->getType()), 62); // EFFECT_TYPE_DISGUISE
	EXPECT_EQ(eff->getAmount(), 487);

	FunctionContext typeCtx("GetEffectType");
	typeCtx.setSignature(Signature { kTypeInt, kTypeEngineType });
	typeCtx.getParams()[0] = *eff;
	f.functions.getEffectType(typeCtx);
	EXPECT_EQ(typeCtx.getReturn().getInt(), 62);
}
