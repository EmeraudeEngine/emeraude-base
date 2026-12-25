/*
 * src/Testing/test_PixelFactoryBlackBody.cpp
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
#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <string>

/* Local inclusions. */
#include "Math/Vector.hpp"
#include "PixelFactory/BlackBody.hpp"

using namespace EmEn::Base::PixelFactory;

namespace
{
	/** @brief A CIE 1931 chromaticity. */
	struct Chromaticity final
	{
		double x{0.0};
		double y{0.0};
	};

	/** @brief Temperatures over the whole range, increasing. */
	constexpr std::array Temperatures{500.0, 800.0, 1000.0, 1500.0, 2000.0, 3000.0, 6500.0, 15000.0, 40000.0};

	/**
	 * @brief Returns the light of a valid temperature; the test fails when there is none.
	 * @param kelvin The temperature, in kelvins.
	 * @return BlackBodyLight
	 */
	[[nodiscard]]
	BlackBodyLight
	lightAt (double kelvin) noexcept
	{
		const auto light = blackBodyLight(kelvin);

		EXPECT_TRUE(light.has_value()) << kelvin;

		return light.value_or(BlackBodyLight{});
	}

	/**
	 * @brief Returns the CIE 1931 chromaticity of a linear sRGB colour (IEC 61966-2-1 matrix).
	 * @param colour The colour.
	 * @return Chromaticity
	 */
	[[nodiscard]]
	Chromaticity
	chromaticityOf (const EmEn::Base::Math::Vector< 3, float > & colour) noexcept
	{
		const auto red = static_cast< double >(colour[0]);
		const auto green = static_cast< double >(colour[1]);
		const auto blue = static_cast< double >(colour[2]);
		const auto x = (0.4124564 * red) + (0.3575761 * green) + (0.1804375 * blue);
		const auto y = (0.2126729 * red) + (0.7151522 * green) + (0.0721750 * blue);
		const auto z = (0.0193339 * red) + (0.1191920 * green) + (0.9503041 * blue);

		return {.x = x / (x + y + z), .y = y / (x + y + z)};
	}
}

/* The former definition of the candela: platinum at its freezing point gives 60 cd/cm². */
TEST(PixelFactoryBlackBody, givesTheLuminanceOfFreezingPlatinum)
{
	EXPECT_NEAR(lightAt(2041.4).luminance, 600000.0F, 6000.0F);
}

/* The CIE standard illuminant A is a black body at 2856 K. */
TEST(PixelFactoryBlackBody, givesTheColourOfIlluminantA)
{
	const auto chromaticity = chromaticityOf(lightAt(2856.0).colour);

	EXPECT_NEAR(chromaticity.x, 0.4476, 0.0005);
	EXPECT_NEAR(chromaticity.y, 0.4074, 0.0005);
}

/* Hotter is always brighter and never redder. */
TEST(PixelFactoryBlackBody, risesWithTheTemperature)
{
	auto previousLuminance = 0.0F;
	auto previousRed = std::numeric_limits< float >::max();

	for ( const auto kelvin : Temperatures )
	{
		const auto light = lightAt(kelvin);

		EXPECT_GT(light.luminance, previousLuminance) << kelvin;
		EXPECT_LE(light.colour[0], previousRed) << kelvin;

		previousLuminance = light.luminance;
		previousRed = light.colour[0];
	}
}

/* The colour carries no brightness: its luminance is 1, without a negative component. */
TEST(PixelFactoryBlackBody, givesAColourOfUnitLuminance)
{
	for ( const auto kelvin : Temperatures )
	{
		const auto colour = lightAt(kelvin).colour;

		EXPECT_GE(std::min({colour[0], colour[1], colour[2]}), 0.0F) << kelvin;
		EXPECT_NEAR((0.2126729F * colour[0]) + (0.7151522F * colour[1]) + (0.0721750F * colour[2]), 1.0F, 1.0e-5F) << kelvin;
	}
}

/* A dull red, far below the 1667 K where the usual fits of the Planckian locus stop: red alone, almost dark. */
TEST(PixelFactoryBlackBody, glowsDullRedAt800Kelvins)
{
	const auto light = lightAt(800.0);

	EXPECT_NEAR(light.luminance, 0.0081F, 0.0002F);
	EXPECT_NEAR(light.colour[0], 1.0F / 0.2126729F, 1.0e-3F);
	EXPECT_EQ(light.colour[1], 0.0F);
	EXPECT_EQ(light.colour[2], 0.0F);
}

TEST(PixelFactoryBlackBody, refusesATemperatureOutOfRange)
{
	constexpr auto Infinity = std::numeric_limits< double >::infinity();
	constexpr std::array Refused{-1.0, 0.0, 499.9, 40000.1, Infinity, -Infinity, std::numeric_limits< double >::quiet_NaN()};

	for ( const auto kelvin : Refused )
	{
		EXPECT_FALSE(blackBodyLight(kelvin).has_value()) << kelvin;
	}
}
