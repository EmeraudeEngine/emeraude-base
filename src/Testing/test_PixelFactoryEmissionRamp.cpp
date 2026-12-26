/*
 * src/Testing/test_PixelFactoryEmissionRamp.cpp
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

#include <gtest/gtest.h>

/* STL inclusions. */
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Math/Vector.hpp"
#include "PixelFactory/BlackBody.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/EmissionRamp.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::PixelFactory;

namespace
{
	using Stop = EmissionRamp::Stop;

	constexpr auto NaN = std::numeric_limits< float >::quiet_NaN();

	const Color< float > PureRed{1.0F, 0.0F, 0.0F};
	const Color< float > PureBlue{0.0F, 0.0F, 1.0F};
	const Color< float > PureBlack{0.0F, 0.0F, 0.0F};

	/** @brief A long black, then a red that rises to 1000 cd/m². */
	const std::array BlackToRed{Stop{0.0F, PureBlack, 0.0F}, Stop{0.4F, PureBlack, 0.0F}, Stop{1.0F, PureRed, 1000.0F}};

	/**
	 * @brief Returns the ramp of valid stops; the test fails when there is none.
	 * @param stops The stops.
	 * @return EmissionRamp
	 */
	[[nodiscard]]
	EmissionRamp
	rampOf (std::span< const Stop > stops) noexcept
	{
		const auto ramp = EmissionRamp::fromStops(stops);

		EXPECT_TRUE(ramp.has_value());

		return ramp.value_or(EmissionRamp{});
	}

	/**
	 * @brief Returns the luminance of a linear sRGB light.
	 * @param light The light.
	 * @return float
	 */
	[[nodiscard]]
	float
	luminanceOf (const Math::Vector< 3, float > & light) noexcept
	{
		return (0.2126F * light[0]) + (0.7152F * light[1]) + (0.0722F * light[2]);
	}
}

/* The texels are 22 K apart: read between two of them, the ramp still gives the black body, from the dull red to the white. */
TEST(PixelFactoryEmissionRamp, isTheBlackBodyByDefault)
{
	const EmissionRamp ramp;

	for ( const auto kelvin : std::array{800.0F, 811.0F, 1000.0F, 1234.0F, 1900.0F, 2500.0F, 4321.0F, 6500.0F} )
	{
		const auto expected = blackBodyLight(static_cast< double >(kelvin)).value_or(BlackBodyLight{});
		const auto light = ramp.at(EmissionRamp::heatFromTemperature(kelvin)).radiance();

		EXPECT_NEAR(luminanceOf(light) / expected.luminance, 1.0F, 0.01F) << kelvin;
		EXPECT_NEAR(light[0] / (expected.luminance * expected.colour[0]), 1.0F, 0.01F) << kelvin;
	}
}

/* The contrast is the exponent of the luminance: at one half, the ratio of two heats becomes its square root. */
TEST(PixelFactoryEmissionRamp, softensWithTheContrast)
{
	const EmissionRamp ramp;
	const auto cold = ramp.at(EmissionRamp::heatFromTemperature(1000.0F));
	const auto hot = ramp.at(EmissionRamp::heatFromTemperature(2000.0F));
	const auto full = luminanceOf(hot.radiance()) / luminanceOf(cold.radiance());
	const auto soft = luminanceOf(hot.radiance(0.5F)) / luminanceOf(cold.radiance(0.5F));

	EXPECT_GT(full, 100000.0F);
	EXPECT_NEAR(soft / std::sqrt(full), 1.0F, 0.01F);
}

TEST(PixelFactoryEmissionRamp, clampsTheHeat)
{
	const EmissionRamp ramp;

	EXPECT_EQ(EmissionRamp::heatFromTemperature(300.0F), 0.0F);
	EXPECT_EQ(EmissionRamp::heatFromTemperature(20000.0F), 1.0F);
	EXPECT_EQ(EmissionRamp::heatFromTemperature(NaN), 0.0F);
	EXPECT_EQ(ramp.at(-3.0F).radiance(), ramp.at(0.0F).radiance());
	EXPECT_EQ(ramp.at(3.0F).radiance(), ramp.at(1.0F).radiance());
	EXPECT_EQ(ramp.at(NaN).radiance(), ramp.at(0.0F).radiance());
}

/* The luminance is the author's whatever the hue, and runs evenly in stops of light: 100 between 1 and 10 000. */
TEST(PixelFactoryEmissionRamp, followsTheStopsOfAnArtist)
{
	const auto ramp = rampOf(std::array{Stop{0.2F, PureRed, 1.0F}, Stop{0.8F, PureBlue, 10000.0F}});

	EXPECT_NEAR(luminanceOf(ramp.at(0.5F).radiance()), 100.0F, 1.0F);
	EXPECT_NEAR(luminanceOf(ramp.at(0.8F).radiance()), 10000.0F, 100.0F);
}

/* Before the first stop and past the last one, the ramp holds their value. */
TEST(PixelFactoryEmissionRamp, holdsItsEnds)
{
	const auto ramp = rampOf(std::array{Stop{0.2F, PureRed, 1.0F}, Stop{0.8F, PureBlue, 10000.0F}});
	const auto cold = ramp.at(0.1F).radiance();
	const auto hot = ramp.at(0.9F).radiance();

	EXPECT_NEAR(luminanceOf(cold), 1.0F, 0.001F);
	EXPECT_EQ(cold[2], 0.0F);
	EXPECT_NEAR(luminanceOf(hot), 10000.0F, 10.0F);
	EXPECT_EQ(hot[0], 0.0F);
}

/* A black stop is exactly nothing, and no contrast brings it back; on its way out the light runs straight. */
TEST(PixelFactoryEmissionRamp, fadesToBlack)
{
	const auto ramp = rampOf(BlackToRed);

	for ( const auto contrast : std::array{1.0F, 0.25F} )
	{
		EXPECT_EQ(luminanceOf(ramp.at(0.0F).radiance(contrast)), 0.0F) << contrast;
		EXPECT_EQ(luminanceOf(ramp.at(0.39F).radiance(contrast)), 0.0F) << contrast;
	}

	EXPECT_NEAR(luminanceOf(ramp.at(0.7F).radiance()), 500.0F, 5.0F);
}

/* No bright line at the edge of the black: the light never drops as the heat climbs. */
TEST(PixelFactoryEmissionRamp, hasNoLineAtTheEdgeOfTheBlack)
{
	const auto ramp = rampOf(BlackToRed);

	for ( const auto contrast : std::array{1.0F, 0.25F} )
	{
		auto previous = 0.0F;

		for ( size_t step = 0; step <= 2000; ++step )
		{
			const auto luminance = luminanceOf(ramp.at(static_cast< float >(step) / 2000.0F).radiance(contrast));

			EXPECT_GE(luminance, previous * 0.99999F) << step;

			previous = luminance;
		}
	}
}

/* A black stop between a bright side and a dim one: the dim side never borrows the light of the bright one. */
TEST(PixelFactoryEmissionRamp, keepsTheTwoSidesOfABlackStopApart)
{
	constexpr auto Middle = 128.0F / 255.0F;

	const auto ramp = rampOf(std::array{Stop{0.0F, PureRed, 10000.0F}, Stop{Middle, PureBlack, 0.0F}, Stop{1.0F, PureRed, 1.0F}});
	const auto nextTexel = luminanceOf(ramp.at(129.0F / 255.0F).radiance());

	EXPECT_NEAR(luminanceOf(ramp.at(Middle).radiance()), 0.0F, 1.0e-4F);
	EXPECT_LE(luminanceOf(ramp.at(128.5F / 255.0F).radiance()), nextTexel);
}

TEST(PixelFactoryEmissionRamp, refusesStopsThatAreNoRamp)
{
	const Stop dark{0.0F, PureRed, 1.0F};
	const Stop bright{1.0F, PureRed, 10.0F};

	const std::vector< std::vector< Stop > > refused{
		{},
		{dark},
		std::vector< Stop >(EmissionRamp::MaximumStopCount + 1, dark),
		{bright, dark},
		{dark, dark},
		{{.heat = -0.1F, .color = PureRed, .luminance = 1.0F}, bright},
		{dark, {.heat = 1.1F, .color = PureRed, .luminance = 1.0F}},
		{dark, {.heat = NaN, .color = PureRed, .luminance = 1.0F}},
		{dark, {.heat = 1.0F, .color = PureRed, .luminance = -1.0F}},
		{dark, {.heat = 1.0F, .color = PureRed, .luminance = NaN}},
		{dark, {.heat = 1.0F, .color = PureRed, .luminance = std::numeric_limits< float >::infinity()}},
		{dark, {.heat = 1.0F, .color = PureBlack, .luminance = 10.0F}},
		{{.heat = 0.0F, .color = PureRed, .luminance = 0.0F}, {.heat = 1.0F, .color = PureRed, .luminance = 0.0F}},
		{{.heat = 0.5F, .color = PureBlack, .luminance = 0.0F}, {.heat = 0.5005F, .color = PureRed, .luminance = 1.0F}, {.heat = 0.501F, .color = PureBlack, .luminance = 0.0F}}
	};

	size_t index = 0;

	for ( const auto & stops : refused )
	{
		EXPECT_FALSE(EmissionRamp::fromStops(stops).has_value()) << index;

		++index;
	}

	EXPECT_TRUE(EmissionRamp::fromStops(std::array{dark, bright}).has_value());
}
