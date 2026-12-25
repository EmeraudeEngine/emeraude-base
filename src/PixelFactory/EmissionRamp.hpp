/*
 * src/PixelFactory/EmissionRamp.hpp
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
#include <array>
#include <cstddef>
#include <optional>
#include <span>

/* Local inclusions. */
#include "Color.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Base::PixelFactory
{
	/**
	 * @brief What a hot gas emits against its heat: a colour and a luminance for every heat in [0, 1], as a row of texels a
	 * shader fetches once per step.
	 * @note The colour and the LOGARITHM of the luminance are kept apart: a luminance runs over twelve decades between a dull red
	 * and a white heat, which neither a 16-bit float nor a linear interpolation carries; and a contrast is then one
	 * multiplication (`colour × 2^(contrast × logLuminance)`).
	 * @note Immutable once built: read by any thread.
	 */
	class EmissionRamp final
	{
		public:

			/** @brief The number of texels of a ramp. */
			static constexpr size_t TexelCount{256};

			/** @brief The most stops an artist's ramp holds. */
			static constexpr size_t MaximumStopCount{64};

			/** @brief The temperature of the black body's heat 0, in kelvins: a red the eye barely sees in the dark. */
			static constexpr float MinimumTemperature{800.0F};
			/** @brief The temperature of the black body's heat 1, in kelvins: the white of the daylight. */
			static constexpr float MaximumTemperature{6500.0F};

			/** @brief The dimmest luminance a ramp tells from black, in cd/m². */
			static constexpr float MinimumLuminance{1.0e-6F};
			/** @brief The brightest luminance a stop may ask for, in cd/m²: the disc of the sun is 1.6e9. */
			static constexpr float MaximumLuminance{1.0e10F};

			/** @brief A stop of an artist's ramp. */
			struct Stop final
			{
				/** @brief Where the stop sits, in [0, 1]. */
				float heat{0.0F};
				/** @brief The hue, taken RAW as every light's colour (Color::unitLuminanceChromaticity()): its brightness is ignored. */
				Color< float > color;
				/** @brief How bright it is, in cd/m² (nits); 0 is black. */
				float luminance{0.0F};
			};

			/** @brief A texel: four floats, the layout of an RGBA texture. */
			struct Texel final
			{
				/** @brief The colour in linear sRGB, of luminance 1; zero where the ramp is black. */
				Math::Vector< 3, float > colour;
				/** @brief The base-2 logarithm of the luminance in cd/m². */
				float logLuminance{0.0F};

				/**
				 * @brief Returns the light of the texel.
				 * @param contrast The exponent of the luminance: 1 is the ramp as built, below 1 brings its dark and its bright closer.
				 * @return Math::Vector< 3, float > In linear sRGB, in cd/m² raised to the contrast.
				 */
				[[nodiscard]]
				Math::Vector< 3, float > radiance (float contrast = 1.0F) const noexcept;
			};

			/**
			 * @brief Constructs the physical ramp: the black body, evenly from MinimumTemperature to MaximumTemperature.
			 */
			EmissionRamp () noexcept;

			/**
			 * @brief Builds an artist's ramp.
			 * @note Between two stops the colour is mixed as light and the luminance follows a straight line in stops of light
			 * (its logarithm); beside a black stop, a straight line in cd/m². Before the first stop and past the last one, the
			 * ramp holds their value.
			 * @param stops The stops, two at least and MaximumStopCount at most, their heat strictly increasing.
			 * @return std::optional< EmissionRamp > Nothing for a wrong number of stops, a heat out of [0, 1] or out of order, a
			 * luminance that is not finite or out of [0, MaximumLuminance], a lit stop whose colour is black, or a ramp that is
			 * black everywhere.
			 */
			[[nodiscard]]
			static std::optional< EmissionRamp > fromStops (std::span< const Stop > stops) noexcept;

			/**
			 * @brief Returns the texels, from the heat 0 to the heat 1.
			 * @return std::span< const Texel, TexelCount >
			 */
			[[nodiscard]]
			std::span< const Texel, TexelCount >
			texels () const noexcept
			{
				return m_texels;
			}

			/**
			 * @brief Returns what a shader reads at a heat, with a linear filter between two texels.
			 * @param heat The heat, clamped to [0, 1]; a NaN reads the heat 0.
			 * @return Texel
			 */
			[[nodiscard]]
			Texel at (float heat) const noexcept;

			/**
			 * @brief Returns the heat of a temperature on the black body's ramp.
			 * @param kelvin The temperature, in kelvins.
			 * @return float In [0, 1], clamped.
			 */
			[[nodiscard]]
			static float heatFromTemperature (float kelvin) noexcept;

		private:

			/**
			 * @brief Constructs a ramp from its texels.
			 * @param texels A reference to the texels.
			 */
			explicit EmissionRamp (const std::array< Texel, TexelCount > & texels) noexcept
				: m_texels{texels}
			{

			}

			std::array< Texel, TexelCount > m_texels{};
	};

	static_assert(sizeof(EmissionRamp::Texel) == 4 * sizeof(float), "A texel must be four floats, to be copied to an RGBA texture !");
}
