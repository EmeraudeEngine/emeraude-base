/*
 * src/PixelFactory/BlackBody.hpp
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

#pragma once

/* STL inclusions. */
#include <optional>

/* Local inclusions. */
#include "Math/Vector.hpp"

namespace EmEn::Base::PixelFactory
{
	/** @brief The lowest temperature blackBodyLight() accepts, in kelvins: nothing visible glows below. */
	constexpr double MinimumBlackBodyTemperature{500.0};
	/** @brief The highest temperature blackBodyLight() accepts, in kelvins: past the hottest common stars. */
	constexpr double MaximumBlackBodyTemperature{40000.0};

	/** @brief The visible light of a black body: a colour and how bright it is, kept apart. */
	struct BlackBodyLight final
	{
		/** @brief The colour in LINEAR sRGB (Rec. 709 primaries, D65), scaled to a relative luminance of 1 like
		 * Color::unitLuminanceChromaticity(): multiplied by the luminance, it is the light in cd/m². No component is
		 * negative; one may be above 1 (a deep red), so it is a vector and never a clamping Color. */
		Math::Vector< 3, float > colour;
		/** @brief The luminance, in cd/m² (nits). */
		float luminance{0.0F};
	};

	/**
	 * @brief Returns the visible light of a black body: Planck's law integrated over the CIE 1931 2° colour matching functions
	 * (380 to 780 nm, every 10 nm), with the luminous efficacy of 683.002 lm/W (CODATA 2018 / SI 2019 constants).
	 * @note Checked against references it was not built from: the CIE standard illuminant A (2856 K: x = 0.4476, y = 0.4074) and
	 * the former definition of the candela (platinum at its freezing point, 2041.4 K: 600 000 cd/m²; 0.6 % below here).
	 * @note The luminance rises very fast with the temperature: 0.008 cd/m² at 800 K, 2.7 at 1000 K, 460 000 at 2000 K.
	 * @note Below ~2000 K the colour is out of the sRGB gamut (redder than its red): the negative components are set to 0 and
	 * the colour is scaled back to a luminance of 1. The luminance itself is never affected.
	 * @param kelvin The temperature, in kelvins.
	 * @return std::optional< BlackBodyLight > Nothing when the temperature is not finite or is outside [MinimumBlackBodyTemperature,
	 * MaximumBlackBodyTemperature].
	 */
	[[nodiscard]]
	std::optional< BlackBodyLight > blackBodyLight (double kelvin) noexcept;
}
