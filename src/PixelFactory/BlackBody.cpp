/*
 * src/PixelFactory/BlackBody.cpp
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

#include "BlackBody.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

/* Local inclusions. */
#include "Math/Base.hpp"

namespace EmEn::Base::PixelFactory
{
	namespace
	{
		/** @brief The first wavelength of the table and its step, in metres. */
		constexpr double FirstWavelength{380.0e-9};
		constexpr double WavelengthStep{10.0e-9};

		/** @brief CIE 1931 2° standard observer, 380 to 780 nm every 10 nm (CIE 015, Colorimetry): x, y and z in ten-thousandths,
		 * the precision they are published with. Each column sums to 10.68. */
		constexpr std::array< std::array< uint16_t, 3 >, 41 > ColourMatchingFunctions{{
			{14, 0, 65}, {42, 1, 201}, {143, 4, 679}, {435, 12, 2074}, {1344, 40, 6456}, {2839, 116, 13856},
			{3483, 230, 17471}, {3362, 380, 17721}, {2908, 600, 16692}, {1954, 910, 12876}, {956, 1390, 8130}, {320, 2080, 4652},
			{49, 3230, 2720}, {93, 5030, 1582}, {633, 7100, 782}, {1655, 8620, 422}, {2904, 9540, 203}, {4334, 9950, 87},
			{5945, 9950, 39}, {7621, 9520, 21}, {9163, 8700, 17}, {10263, 7570, 11}, {10622, 6310, 8}, {10026, 5030, 3},
			{8544, 3810, 2}, {6424, 2650, 0}, {4479, 1750, 0}, {2835, 1070, 0}, {1649, 610, 0}, {874, 320, 0},
			{468, 170, 0}, {227, 82, 0}, {114, 41, 0}, {58, 21, 0}, {29, 10, 0}, {14, 5, 0},
			{7, 2, 0}, {3, 1, 0}, {2, 1, 0}, {1, 0, 0}, {0, 0, 0}
		}};
		constexpr double ColourMatchingScale{1.0e-4};

		/** @brief The constants of the SI (exact since 2019). */
		constexpr double PlanckConstant{6.62607015e-34};
		constexpr double SpeedOfLight{299792458.0};
		constexpr double BoltzmannConstant{1.380649e-23};
		/** @brief The maximum luminous efficacy of the photopic observer, in lm/W. */
		constexpr double LuminousEfficacy{683.002};

		/**
		 * @brief Returns the spectral radiance of a black body (Planck's law), in W / (sr m³).
		 * @pre Both are above zero and the exponent stays below 709 (500 K at 380 nm: 76).
		 * @param wavelength The wavelength, in metres.
		 * @param kelvin The temperature, in kelvins.
		 * @return double
		 */
		[[nodiscard]]
		double
		spectralRadiance (double wavelength, double kelvin) noexcept
		{
			const auto squared = wavelength * wavelength;
			const auto exponent = PlanckConstant * SpeedOfLight / (wavelength * BoltzmannConstant * kelvin);

			return 2.0 * PlanckConstant * SpeedOfLight * SpeedOfLight / (squared * squared * wavelength * (Math::exponential(exponent) - 1.0));
		}
	}

	std::optional< BlackBodyLight >
	blackBodyLight (double kelvin) noexcept
	{
		/* NOTE: A NaN fails both comparisons: it is out of range too. */
		const auto isInRange = kelvin >= MinimumBlackBodyTemperature && kelvin <= MaximumBlackBodyTemperature;

		if ( !isInRange )
		{
			return std::nullopt;
		}

		auto totalX = 0.0;
		auto totalY = 0.0;
		auto totalZ = 0.0;
		auto wavelengthIndex = 0.0;

		for ( const auto & [matchingX, matchingY, matchingZ] : ColourMatchingFunctions )
		{
			const auto radiance = ColourMatchingScale * spectralRadiance(FirstWavelength + (wavelengthIndex * WavelengthStep), kelvin);

			totalX += radiance * matchingX;
			totalY += radiance * matchingY;
			totalZ += radiance * matchingZ;

			wavelengthIndex += 1.0;
		}

		/* XYZ (Y = 1) to linear sRGB (IEC 61966-2-1); what is out of the gamut is brought back to it at the same luminance. */
		const auto x = totalX / totalY;
		const auto z = totalZ / totalY;

		const auto red = std::max((3.2404542 * x) - 1.5371385 - (0.4985314 * z), 0.0);
		const auto green = std::max((-0.9692660 * x) + 1.8760108 + (0.0415560 * z), 0.0);
		const auto blue = std::max((0.0556434 * x) - 0.2040259 + (1.0572252 * z), 0.0);
		const auto relativeLuminance = (0.2126729 * red) + (0.7151522 * green) + (0.0721750 * blue);

		return BlackBodyLight{
			.colour = Math::Vector< 3, float >{static_cast< float >(red / relativeLuminance), static_cast< float >(green / relativeLuminance), static_cast< float >(blue / relativeLuminance)},
			.luminance = static_cast< float >(LuminousEfficacy * totalY * WavelengthStep)
		};
	}
}
