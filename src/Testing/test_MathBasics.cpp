/*
 * src/Testing/test_MathBasics.cpp
 * This file is part of Emeraude-Base
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Base is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Base is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Base; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-base
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/DeterminantAverage.hpp"
#include "Math/Vector.hpp"

/* STL inclusions. */
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <ios>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

using namespace EmEn::Base::Math;

/* 2026-09-26: 19 requires-clauses of the cascade were COMMA expressions (`requires (A, B)`) that checked only B — a too
 * wide constraint never breaks a build, so only a NEGATIVE test proves one. These must stay refused. */
namespace
{
	struct NotInterpolable
	{
	};
}

/* A requires-expression outside a template is checked eagerly (an invalid call is a hard error, not `false`): the probes
 * are concepts, so the calls are dependent. */
template< typename value_t, typename scale_t >
concept AcceptsLinearInterpolation = requires (value_t operandA, value_t operandB, scale_t factor) {
	linearInterpolation(operandA, operandB, factor);
};

template< typename value_t, typename scale_t >
concept AcceptsCosineInterpolation = requires (value_t operandA, value_t operandB, scale_t factor) {
	cosineInterpolation(operandA, operandB, factor);
};

template< typename value_t, typename scale_t >
concept AcceptsCubicInterpolation = requires (value_t operand, scale_t factor) {
	cubicInterpolation(operand, operand, operand, operand, factor);
};

template< typename value_t >
concept AcceptsCatmullRomInterpolation = requires (value_t operand, float factor) {
	cubicCatmullRomInterpolation(operand, operand, operand, operand, factor);
};

template< typename value_t >
concept AcceptsHermiteInterpolation = requires (value_t operand, float factor) {
	hermiteInterpolate(operand, operand, operand, operand, factor, factor, factor);
};

template< typename input_t >
concept AcceptsNormalize = requires (input_t value) {
	normalize< input_t, float >(value, value);
};

/* The first half is enforced again — each of these was ACCEPTED by the comma form: a type with no `a + (b - a) * t` is
 * refused by the linear and cosine interpolations, vectors by the scalar-only cubic, Catmull-Rom and Hermite ones, and a
 * non-arithmetic input by normalize(). */
static_assert(!AcceptsLinearInterpolation< NotInterpolable, float >);
static_assert(!AcceptsCosineInterpolation< NotInterpolable, float >);
static_assert(!AcceptsCubicInterpolation< Vector< 3, float >, float >);
static_assert(!AcceptsCatmullRomInterpolation< Vector< 3, float > >);
static_assert(!AcceptsHermiteInterpolation< Vector< 3, float > >);
static_assert(!AcceptsNormalize< NotInterpolable >);
/* The second half, which the comma always kept, still holds: an integral scale is refused. */
static_assert(!AcceptsLinearInterpolation< float, int >);
/* ... and what is accepted on purpose (LinearlyInterpolable). */
static_assert(AcceptsLinearInterpolation< float, float >);
static_assert(AcceptsLinearInterpolation< Vector< 3, float >, float >);
static_assert(AcceptsCosineInterpolation< Vector< 3, float >, float >);
static_assert(AcceptsCubicInterpolation< float, float >);
static_assert(AcceptsCatmullRomInterpolation< float >);
static_assert(!LinearlyInterpolable< NotInterpolable, float >);

// FIXME: Test disabled due to deprecation.
/*TEST(Math, clamp)
{
	EXPECT_EQ(clamp(-0.3, -1.0, 3.0), -0.3);

	EXPECT_EQ(clamp(67, 10, 50), 50);
}*/

TEST(Math, clampToUnit)
{
	EXPECT_EQ(clampToUnit(-0.3), 0.0);

	EXPECT_EQ(clampToUnit(67.0F), 1.0F);

	EXPECT_EQ(clampToUnit(0.333F), 0.333F);
}

TEST(Math, alignCount)
{
	EXPECT_EQ(alignCount(127, 256), 1);

	EXPECT_EQ(alignCount(256, 256), 1);

	EXPECT_EQ(alignCount(298, 256), 2);

	EXPECT_EQ(alignCount(512, 256), 2);

	EXPECT_EQ(alignCount(640, 256), 3);
}

TEST(Math, nextPowerOfTwo)
{
	/* Already a power of two: returned unchanged. */
	EXPECT_EQ(nextPowerOfTwo(1U), 1U);

	EXPECT_EQ(nextPowerOfTwo(2U), 2U);

	EXPECT_EQ(nextPowerOfTwo(256U), 256U);

	EXPECT_EQ(nextPowerOfTwo(2048U), 2048U);

	/* Not a power of two: snapped UP to the next one. */
	EXPECT_EQ(nextPowerOfTwo(3U), 4U);

	EXPECT_EQ(nextPowerOfTwo(127U), 128U);

	EXPECT_EQ(nextPowerOfTwo(2000U), 2048U);

	/* Degenerate input. */
	EXPECT_EQ(nextPowerOfTwo(0U), 1U);
}

TEST(Math, timesDivisible)
{
	EXPECT_EQ(timesDivisible(33, 2), 0);

	EXPECT_EQ(timesDivisible(32, 2), 5);

	EXPECT_EQ(timesDivisible(64, 3), 0);

	EXPECT_EQ(timesDivisible(90, 3), 2);

	EXPECT_EQ(timesDivisible(80, 4), 2);
}

// ============================================================================
// ANGLE CONVERSIONS
// ============================================================================

TEST(Math, RadianToDegree)
{
	// Test 0°
	EXPECT_NEAR(Radian(0.0), 0.0, 1e-6);

	// Test 90° = π/2
	EXPECT_NEAR(Radian(90.0), std::numbers::pi / 2.0, 1e-6);

	// Test 180° = π
	EXPECT_NEAR(Radian(180.0), std::numbers::pi, 1e-6);

	// Test 360° = 2π
	EXPECT_NEAR(Radian(360.0), 2.0 * std::numbers::pi, 1e-6);

	// Test negative angle
	EXPECT_NEAR(Radian(-90.0), -std::numbers::pi / 2.0, 1e-6);
}

TEST(Math, DegreeToRadian)
{
	// Test 0 radians
	EXPECT_NEAR(Degree(0.0), 0.0, 1e-6);

	// Test π/2 = 90°
	EXPECT_NEAR(Degree(std::numbers::pi / 2.0), 90.0, 1e-6);

	// Test π = 180°
	EXPECT_NEAR(Degree(std::numbers::pi), 180.0, 1e-6);

	// Test 2π = 360°
	EXPECT_NEAR(Degree(2.0 * std::numbers::pi), 360.0, 1e-6);

	// Test negative radian
	EXPECT_NEAR(Degree(-std::numbers::pi / 2.0), -90.0, 1e-6);
}

TEST(Math, RadianDegreeRoundTrip)
{
	// Round trip: Degree -> Radian -> Degree
	constexpr double testAngle = 45.0;
	EXPECT_NEAR(Degree(Radian(testAngle)), testAngle, 1e-6);

	// Round trip: Radian -> Degree -> Radian
	constexpr double testRadian = std::numbers::pi / 4.0;
	EXPECT_NEAR(Radian(Degree(testRadian)), testRadian, 1e-6);
}

// ============================================================================
// ANGLE CLAMPING
// ============================================================================

TEST(Math, clampRadianInRange)
{
	// Test angle already in range
	double angle = std::numbers::pi;
	EXPECT_TRUE(clampRadian(angle));
	EXPECT_NEAR(angle, std::numbers::pi, 1e-6);
}

TEST(Math, clampRadianTooHigh)
{
	// Test angle > 2π
	double angle = 3.0 * std::numbers::pi;
	EXPECT_FALSE(clampRadian(angle));
	EXPECT_NEAR(angle, std::numbers::pi, 1e-6);
}

TEST(Math, clampRadianTooLow)
{
	// Test angle < -2π
	double angle = -3.0 * std::numbers::pi;
	EXPECT_FALSE(clampRadian(angle));
	EXPECT_NEAR(angle, -std::numbers::pi, 1e-6);
}

TEST(Math, getClampedRadianPositive)
{
	constexpr double angle = 3.0 * std::numbers::pi;
	const double clamped = getClampedRadian(angle);
	EXPECT_NEAR(clamped, std::numbers::pi, 1e-6);
}

TEST(Math, getClampedRadianNegative)
{
	constexpr double angle = -3.0 * std::numbers::pi;
	const double clamped = getClampedRadian(angle);
	EXPECT_NEAR(clamped, -std::numbers::pi, 1e-6);
}

TEST(Math, getClampedRadianInRange)
{
	constexpr double angle = std::numbers::pi / 2.0;
	const double clamped = getClampedRadian(angle);
	EXPECT_NEAR(clamped, angle, 1e-6);
}

// ============================================================================
// TRIGONOMETRIC FUNCTIONS
// ============================================================================

TEST(Math, cotan45Degrees)
{
	// cotan(45°) = 1
	EXPECT_NEAR(cotan(45.0), 1.0, 1e-6);
}

TEST(Math, cotan30Degrees)
{
	// cotan(30°) = √3 ≈ 1.732
	EXPECT_NEAR(cotan(30.0), std::sqrt(3.0), 1e-5);
}

TEST(Math, cotan60Degrees)
{
	// cotan(60°) = 1/√3 ≈ 0.577
	EXPECT_NEAR(cotan(60.0), 1.0 / std::sqrt(3.0), 1e-5);
}

TEST(Math, fastCotan45Degrees)
{
	// fastCotan(45°) ≈ 1
	EXPECT_NEAR(fastCotan(45.0), 1.0, 1e-6);
}

TEST(Math, fastCotanVsCotan)
{
	// Verify fastCotan gives similar results to cotan
	/* NOTE: An integer counter (a floating-point one accumulates its rounding): 10, 20, ... 70 degrees. */
	for ( int step = 1; step <= 7; ++step )
	{
		const double angle = 10.0 * static_cast< double >(step);

		EXPECT_NEAR(fastCotan(angle), cotan(angle), 1e-5);
	}
}

// ============================================================================
// INTERPOLATION
// ============================================================================

TEST(Math, linearInterpolationStart)
{
	EXPECT_NEAR(linearInterpolation(0.0, 10.0, 0.0), 0.0, 1e-6);
}

TEST(Math, linearInterpolationEnd)
{
	EXPECT_NEAR(linearInterpolation(0.0, 10.0, 1.0), 10.0, 1e-6);
}

TEST(Math, linearInterpolationMidpoint)
{
	EXPECT_NEAR(linearInterpolation(0.0, 10.0, 0.5), 5.0, 1e-6);
}

TEST(Math, linearInterpolationQuarter)
{
	EXPECT_NEAR(linearInterpolation(0.0, 100.0, 0.25), 25.0, 1e-6);
}

TEST(Math, linearInterpolationNegative)
{
	EXPECT_NEAR(linearInterpolation(-10.0, 10.0, 0.5), 0.0, 1e-6);
}

TEST(Math, cosineInterpolationEndpoints)
{
	// At t=0 and t=1, cosine should match linear
	EXPECT_NEAR(cosineInterpolation(0.0, 10.0, 0.0), 0.0, 1e-6);
	EXPECT_NEAR(cosineInterpolation(0.0, 10.0, 1.0), 10.0, 1e-6);
}

TEST(Math, cosineInterpolationMidpoint)
{
	// At t=0.5, cosine should also give midpoint but with smoother curve
	EXPECT_NEAR(cosineInterpolation(0.0, 10.0, 0.5), 5.0, 1e-5);
}

TEST(Math, cubicInterpolationEndpoints)
{
	// Cubic interpolation at endpoints should match second value
	EXPECT_NEAR(cubicInterpolation(0.0, 5.0, 10.0, 15.0, 0.0), 5.0, 1e-5);
	EXPECT_NEAR(cubicInterpolation(0.0, 5.0, 10.0, 15.0, 1.0), 10.0, 1e-5);
}

TEST(Math, cubicCatmullRomInterpolationEndpoints)
{
	EXPECT_NEAR(cubicCatmullRomInterpolation(0.0, 5.0, 10.0, 15.0, 0.0), 5.0, 1e-5);
	EXPECT_NEAR(cubicCatmullRomInterpolation(0.0, 5.0, 10.0, 15.0, 1.0), 10.0, 1e-5);
}

TEST(Math, hermiteInterpolateEndpoints)
{
	// Test with zero tension and bias
	EXPECT_NEAR(hermiteInterpolate(0.0, 5.0, 10.0, 15.0, 0.0, 0.0, 0.0), 5.0, 1e-5);
	EXPECT_NEAR(hermiteInterpolate(0.0, 5.0, 10.0, 15.0, 1.0, 0.0, 0.0), 10.0, 1e-5);
}

// ============================================================================
// NORMALIZATION
// ============================================================================

TEST(Math, normalizePositiveValue)
{
	EXPECT_NEAR(normalize(50.0, 100.0), 0.5, 1e-6);
}

TEST(Math, normalizeFullScale)
{
	EXPECT_NEAR(normalize(255.0, 255.0), 1.0, 1e-6);
}

TEST(Math, normalizeZeroScale)
{
	EXPECT_EQ(normalize(50.0, 0.0), 0.0);
}

TEST(Math, normalizeIntegerToFloat)
{
	// Integer division happens before cast: 128/256 = 0 (int) -> 0.0f
	constexpr float result = normalize< int, float >(128, 256);
	EXPECT_EQ(result, 0.0f);

	// For proper fractional result, need to use floating point input
	constexpr float result2 = normalize< float, float >(128.0f, 256.0f);
	EXPECT_NEAR(result2, 0.5f, 1e-6f);
}

// ============================================================================
// GEOMETRY
// ============================================================================

TEST(Math, circleCircumferenceUnitRadius)
{
	// C = 2πr, for r=1: C = 2π
	EXPECT_NEAR(circleCircumference(1.0), 2.0 * std::numbers::pi, 1e-6);
}

TEST(Math, circleCircumferenceRadius5)
{
	// C = 2πr, for r=5: C = 10π
	EXPECT_NEAR(circleCircumference(5.0), 10.0 * std::numbers::pi, 1e-5);
}

TEST(Math, circleCircumferenceZero)
{
	EXPECT_EQ(circleCircumference(0.0), 0.0);
}

TEST(Math, circleCircumferenceNegative)
{
	EXPECT_EQ(circleCircumference(-5.0), 0.0);
}

TEST(Math, circleAreaUnitRadius)
{
	// A = πr², for r=1: A = π
	EXPECT_NEAR(circleArea(1.0), std::numbers::pi, 1e-6);
}

TEST(Math, circleAreaRadius3)
{
	// A = πr², for r=3: A = 9π
	EXPECT_NEAR(circleArea(3.0), 9.0 * std::numbers::pi, 1e-5);
}

TEST(Math, circleAreaZero)
{
	EXPECT_EQ(circleArea(0.0), 0.0);
}

TEST(Math, sphereVolumeUnitRadius)
{
	// V = 4/3 πr³, for r=1: V = 4/3 π
	EXPECT_NEAR(sphereVolume(1.0), 4.0 / 3.0 * std::numbers::pi, 1e-6);
}

TEST(Math, sphereVolumeRadius2)
{
	// V = 4/3 πr³, for r=2: V = 32/3 π
	EXPECT_NEAR(sphereVolume(2.0), 32.0 / 3.0 * std::numbers::pi, 1e-5);
}

TEST(Math, sphereVolumeZero)
{
	EXPECT_EQ(sphereVolume(0.0), 0.0);
}

// ============================================================================
// UTILITY FUNCTIONS
// ============================================================================

TEST(Math, deltaPositive)
{
	EXPECT_EQ(delta(10, 5), 5);
}

TEST(Math, deltaNegative)
{
	EXPECT_EQ(delta(5, 10), 5);
}

TEST(Math, deltaZero)
{
	EXPECT_EQ(delta(7, 7), 0);
}

TEST(Math, deltaFloating)
{
	EXPECT_NEAR(delta(3.5, 1.2), 2.3, 1e-6);
}

TEST(Math, differenceEqualValues)
{
	// When values are equal, difference should be 0
	EXPECT_NEAR(difference(5.0, 5.0), 0.0, 1e-6);
}

TEST(Math, differenceDoubleValue)
{
	// 10 vs 5: difference = (10-5)/5 = 1.0 (100% increase)
	EXPECT_NEAR(difference(10.0, 5.0), 1.0, 1e-6);
}

TEST(Math, differenceHalfValue)
{
	// 5 vs 10: difference = (10-5)/5 = 1.0 (100% of smaller value)
	// The function divides by the smaller value, not the larger
	EXPECT_NEAR(difference(5.0, 10.0), 1.0, 1e-6);
}

TEST(Math, reciprocalTwo)
{
	EXPECT_NEAR(reciprocal(2.0), 0.5, 1e-6);
}

TEST(Math, reciprocalFour)
{
	EXPECT_NEAR(reciprocal(4.0), 0.25, 1e-6);
}

TEST(Math, reciprocalTen)
{
	EXPECT_NEAR(reciprocal(10.0), 0.1, 1e-6);
}

TEST(Math, reciprocalSquareRoot4)
{
	// 1/√4 = 1/2 = 0.5
	EXPECT_NEAR(reciprocalSquareRoot(4.0), 0.5, 1e-6);
}

TEST(Math, reciprocalSquareRoot9)
{
	// 1/√9 = 1/3 ≈ 0.333
	EXPECT_NEAR(reciprocalSquareRoot(9.0), 1.0 / 3.0, 1e-6);
}

TEST(Math, reciprocalSquareRoot16)
{
	// 1/√16 = 1/4 = 0.25
	EXPECT_NEAR(reciprocalSquareRoot(16.0), 0.25, 1e-6);
}

TEST(Math, averageEmptyVector)
{
	std::vector< int > empty;
	EXPECT_EQ(average(empty), 0);
}

TEST(Math, averageSingleValue)
{
	std::vector< double > values{5.0};
	EXPECT_NEAR(average(values), 5.0, 1e-6);
}

TEST(Math, averageMultipleValues)
{
	std::vector< double > values{1.0, 2.0, 3.0, 4.0, 5.0};
	EXPECT_NEAR(average(values), 3.0, 1e-6);
}

TEST(Math, averageNegativeValues)
{
	std::vector< int > values{-10, -5, 0, 5, 10};
	EXPECT_EQ(average(values), 0);
}

/* 2026-10-19: setTolerance() called std::max(0, tolerance) — an int and a float, no such overload. No translation unit
 * included the header: it had never compiled. A negative tolerance is clamped to zero. */
TEST(MathDeterminantAverage, setToleranceClampsANegativeValue)
{
	EmEn::Base::Math::DeterminantAverage< float > average{{1.0F, 2.0F, 3.0F}, 0.5F};

	average.setTolerance(-1.0F);
	EXPECT_FLOAT_EQ(average.getTolerance(), 0.0F);

	average.setTolerance(0.25F);
	EXPECT_FLOAT_EQ(average.getTolerance(), 0.25F);
}

/* 2026-11-14: halfToFloat(). The engine carried four hand-written copies of this decoding, two of them approximate (no
 * sign, no subnormal, no infinity). Bit patterns are compared, never values: a signed zero and a NaN payload count. */
TEST(Math, halfToFloatKnownValues)
{
	struct KnownValue
	{
		uint16_t half;
		uint32_t expectedBits;
	};

	constexpr std::array< KnownValue, 12 > knownValues{{
		{.half = 0x0000U, .expectedBits = 0x00000000U}, /* +0 */
		{.half = 0x8000U, .expectedBits = 0x80000000U}, /* -0 keeps its sign. */
		{.half = 0x3C00U, .expectedBits = 0x3F800000U}, /* 1 */
		{.half = 0xC000U, .expectedBits = 0xC0000000U}, /* -2 */
		{.half = 0x3555U, .expectedBits = 0x3EAAA000U}, /* 0.333251953125, the half nearest to 1/3. */
		{.half = 0x7BFFU, .expectedBits = 0x477FE000U}, /* 65504, the largest finite half. */
		{.half = 0x0400U, .expectedBits = 0x38800000U}, /* 2^-14, the smallest normal half. */
		{.half = 0x03FFU, .expectedBits = 0x387FC000U}, /* 1023 x 2^-24, the largest subnormal half. */
		{.half = 0x0001U, .expectedBits = 0x33800000U}, /* 2^-24, the smallest subnormal half. */
		{.half = 0x7C00U, .expectedBits = 0x7F800000U}, /* +infinity */
		{.half = 0xFC00U, .expectedBits = 0xFF800000U}, /* -infinity */
		{.half = 0x7E00U, .expectedBits = 0x7FC00000U}  /* A quiet NaN stays one. */
	}};

	for ( const auto & knownValue : knownValues )
	{
		EXPECT_EQ(std::bit_cast< uint32_t >(halfToFloat(knownValue.half)), knownValue.expectedBits) << "for the half 0x" << std::hex << knownValue.half;
	}

	EXPECT_TRUE(std::isnan(halfToFloat(0xFC01U)));
}

TEST(Math, halfToFloatIsConstantEvaluated)
{
	static_assert(std::bit_cast< uint32_t >(halfToFloat(0x3C00U)) == 0x3F800000U);
	static_assert(std::bit_cast< uint32_t >(halfToFloat(0x0001U)) == 0x33800000U);
	static_assert(std::bit_cast< uint32_t >(halfToFloat(0xFC00U)) == 0xFF800000U);

	SUCCEED();
}

TEST(Math, halfToFloatEveryPattern)
{
	uint32_t mismatches = 0;
	uint32_t firstMismatch = 0;

	for ( uint32_t pattern = 0; pattern <= 0xFFFFU; ++pattern )
	{
		const bool negative = (pattern & 0x8000U) != 0U;
		const auto exponent = static_cast< int >((pattern >> 10U) & 0x1FU);
		const uint32_t mantissa = pattern & 0x03FFU;
		const auto decoded = std::bit_cast< uint32_t >(halfToFloat(static_cast< uint16_t >(pattern)));

		uint32_t expected = 0;

		if ( exponent == 31 )
		{
			/* An infinity (no mantissa) or a NaN, which keeps its sign and its payload in the upper mantissa bits. */
			expected = (negative ? 0x80000000U : 0U) | 0x7F800000U | (mantissa << 13U);
		}
		else
		{
			/* The value built arithmetically, exact in binary32: 11 significant bits, an exponent within [-24, 15]. */
			const auto magnitude = exponent == 0 ?
				std::ldexp(static_cast< float >(mantissa), -24) :
				std::ldexp(static_cast< float >(1024U + mantissa), exponent - 25);

			expected = std::bit_cast< uint32_t >(negative ? -magnitude : magnitude);
		}

		if ( decoded != expected )
		{
			if ( mismatches == 0 )
			{
				firstMismatch = pattern;
			}

			++mismatches;
		}
	}

	EXPECT_EQ(mismatches, 0U) << "first mismatch at the pattern 0x" << std::hex << firstMismatch;
}

/* 2026-12-25: floatToHalf(), the other way. Every half must come back, and a value between two halves must go to the nearest. */
TEST(Math, floatToHalfGivesEveryPatternBack)
{
	uint32_t mismatches = 0;

	for ( uint32_t pattern = 0; pattern <= 0xFFFFU; ++pattern )
	{
		const auto half = static_cast< uint16_t >(pattern);
		const auto value = halfToFloat(half);

		/* A signaling NaN comes back quiet. */
		if ( std::isnan(value) ? !std::isnan(halfToFloat(floatToHalf(value))) : floatToHalf(value) != half )
		{
			++mismatches;
		}
	}

	EXPECT_EQ(mismatches, 0U);
}

TEST(Math, floatToHalfRoundsToTheNearestTiesToEven)
{
	uint32_t mismatches = 0;

	/* Every finite pair of neighbours, subnormals included: the middle goes to the even one, a hair off it to the nearest. */
	for ( uint32_t pattern = 0; pattern < 0x7BFFU; ++pattern )
	{
		const auto low = halfToFloat(static_cast< uint16_t >(pattern));
		const auto high = halfToFloat(static_cast< uint16_t >(pattern + 1U));
		const auto middle = low + ((high - low) * 0.5F);
		const auto even = (pattern & 1U) == 0U ? pattern : pattern + 1U;

		if ( floatToHalf(middle) != even || floatToHalf(std::nextafter(middle, low)) != pattern || floatToHalf(std::nextafter(middle, high)) != pattern + 1U )
		{
			++mismatches;
		}
	}

	EXPECT_EQ(mismatches, 0U);
}

TEST(Math, floatToHalfOutOfRange)
{
	static_assert(floatToHalf(1.0F) == 0x3C00U);
	static_assert(floatToHalf(-2.0F) == 0xC000U);

	EXPECT_EQ(floatToHalf(65504.0F), 0x7BFFU);
	EXPECT_EQ(floatToHalf(std::nextafter(65520.0F, 0.0F)), 0x7BFFU);
	EXPECT_EQ(floatToHalf(65520.0F), 0x7C00U);
	EXPECT_EQ(floatToHalf(-std::numeric_limits< float >::max()), 0xFC00U);
	EXPECT_EQ(floatToHalf(std::numeric_limits< float >::infinity()), 0x7C00U);
	EXPECT_EQ(floatToHalf(std::numeric_limits< float >::denorm_min()), 0x0000U);
	EXPECT_EQ(floatToHalf(-0.0F), 0x8000U);
}
