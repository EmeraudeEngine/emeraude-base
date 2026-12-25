/*
 * src/PixelFactory/EmissionRamp.cpp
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

#include "EmissionRamp.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

/* Local inclusions. */
#include "BlackBody.hpp"
#include "Color.hpp"
#include "Math/Base.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Base::PixelFactory
{
	namespace
	{
		using Colour = Math::Vector< 3, float >;

		/** @brief The light of one texel before its luminance becomes a logarithm. */
		struct Light final
		{
			Colour colour;
			float luminance{0.0F};
		};

		constexpr auto LastTexel = static_cast< float >(EmissionRamp::TexelCount - 1);

		/**
		 * @brief Mixes two colours.
		 * @param start A reference to the colour at 0.
		 * @param end A reference to the colour at 1.
		 * @param factor The position between them, in [0, 1].
		 * @return Colour
		 */
		[[nodiscard]]
		Colour
		mix (const Colour & start, const Colour & end, float factor) noexcept
		{
			return (start * (1.0F - factor)) + (end * factor);
		}

		/**
		 * @brief Returns the light between two stops.
		 * @param start A reference to the stop at 0.
		 * @param end A reference to the stop at 1.
		 * @param factor The position between them, in [0, 1].
		 * @return Light
		 */
		[[nodiscard]]
		Light
		between (const EmissionRamp::Stop & start, const EmissionRamp::Stop & end, float factor) noexcept
		{
			const auto isStartBlack = start.luminance < EmissionRamp::MinimumLuminance;
			const auto isEndBlack = end.luminance < EmissionRamp::MinimumLuminance;

			/* A black stop has no hue of its own: the lit one keeps its own while it fades. */
			if ( isStartBlack || isEndBlack )
			{
				return {
					.colour = (isStartBlack ? end : start).color.unitLuminanceChromaticity(),
					.luminance = (start.luminance * (1.0F - factor)) + (end.luminance * factor)
				};
			}

			return {
				.colour = mix(start.color.unitLuminanceChromaticity(), end.color.unitLuminanceChromaticity(), factor),
				.luminance = Math::exponential2((Math::logarithm2(start.luminance) * (1.0F - factor)) + (Math::logarithm2(end.luminance) * factor))
			};
		}

		/**
		 * @brief Returns the dimmest lit luminance of a black texel's two neighbours.
		 * @param before The luminance of the texel before.
		 * @param after The luminance of the texel after.
		 * @return float EmissionRamp::MinimumLuminance when both are black.
		 */
		[[nodiscard]]
		float
		dimmestLit (float before, float after) noexcept
		{
			const auto dimmest = std::min(before, after);

			/* One of them is black: the other one, black or not. */
			return std::max(dimmest >= EmissionRamp::MinimumLuminance ? dimmest : std::max(before, after), EmissionRamp::MinimumLuminance);
		}

		/**
		 * @brief Returns whether the stops describe a ramp (the refusals of EmissionRamp::fromStops()).
		 * @param stops The stops.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isValid (std::span< const EmissionRamp::Stop > stops) noexcept
		{
			if ( stops.size() < 2 || stops.size() > EmissionRamp::MaximumStopCount )
			{
				return false;
			}

			/* Below every valid heat: the first stop may sit at 0. */
			auto previousHeat = -1.0F;
			auto isLit = false;

			for ( const auto & stop : stops )
			{
				/* NOTE: A NaN fails every comparison: it is refused too. */
				const auto isPlaced = stop.heat >= 0.0F && stop.heat <= 1.0F && stop.heat > previousHeat;
				const auto isBounded = stop.luminance >= 0.0F && stop.luminance <= EmissionRamp::MaximumLuminance;

				if ( !isPlaced || !isBounded )
				{
					return false;
				}

				if ( stop.luminance >= EmissionRamp::MinimumLuminance )
				{
					const auto hue = stop.color.unitLuminanceChromaticity();

					const auto isColoured = hue[0] + hue[1] + hue[2] > 0.0F;

					if ( !isColoured )
					{
						return false;
					}

					isLit = true;
				}

				previousHeat = stop.heat;
			}

			return isLit;
		}
	}

	EmissionRamp::EmissionRamp () noexcept
	{
		auto position = 0.0F;

		for ( auto & texel : m_texels )
		{
			const auto kelvin = MinimumTemperature + ((MaximumTemperature - MinimumTemperature) * (position / LastTexel));

			/* NOTE: Always there: the ramp's range is inside the black body's (the static_assert below). */
			const auto light = blackBodyLight(static_cast< double >(kelvin)).value_or(BlackBodyLight{});

			texel.colour = light.colour;
			texel.logLuminance = Math::logarithm2(std::max(light.luminance, MinimumLuminance));

			position += 1.0F;
		}

		static_assert(static_cast< double >(MinimumTemperature) >= MinimumBlackBodyTemperature && static_cast< double >(MaximumTemperature) <= MaximumBlackBodyTemperature, "The ramp must stay in the range of the black body !");
	}

	std::optional< EmissionRamp >
	EmissionRamp::fromStops (std::span< const Stop > stops) noexcept
	{
		if ( !isValid(stops) )
		{
			return std::nullopt;
		}

		std::array< Light, TexelCount > lights{};
		size_t next = 0;
		auto position = 0.0F;

		for ( auto & light : lights )
		{
			const auto heat = position / LastTexel;

			while ( next < stops.size() && stops[next].heat <= heat )
			{
				++next;
			}

			if ( next == 0 )
			{
				light = between(stops.front(), stops.front(), 0.0F);
			}
			else if ( next == stops.size() )
			{
				light = between(stops.back(), stops.back(), 0.0F);
			}
			else
			{
				const auto & start = stops[next - 1];
				const auto & end = stops[next];

				light = between(start, end, (heat - start.heat) / (end.heat - start.heat));
			}

			position += 1.0F;
		}

		std::array< Texel, TexelCount > texels{};
		const std::span< const Light, TexelCount > row{lights};
		auto isLit = false;
		size_t index = 0;

		for ( auto & texel : texels )
		{
			const auto & light = row[index];

			if ( light.luminance >= MinimumLuminance )
			{
				texel.colour = light.colour;
				texel.logLuminance = Math::logarithm2(light.luminance);
				isLit = true;
			}
			else
			{
				/* Black is a colour of zero (the texel's default), and the logarithm is the dimmest lit neighbour's: a filter which
				 * mixes the two texels fades the light out, whatever the contrast, and never reads the logarithm of a brighter
				 * texel from the other side. */
				const auto before = index > 0 ? row[index - 1].luminance : 0.0F;
				const auto after = index + 1 < TexelCount ? row[index + 1].luminance : 0.0F;

				texel.logLuminance = Math::logarithm2(dimmestLit(before, after));
			}

			++index;
		}

		/* A lit stop narrower than a texel, between two black ones, may have fallen between two texels. */
		if ( !isLit )
		{
			return std::nullopt;
		}

		return EmissionRamp{texels};
	}

	Math::Vector< 3, float >
	EmissionRamp::Texel::radiance (float contrast) const noexcept
	{
		return colour * Math::exponential2(contrast * logLuminance);
	}

	EmissionRamp::Texel
	EmissionRamp::at (float heat) const noexcept
	{
		/* NOTE: The comparison sends a NaN to 0. */
		const auto position = (heat > 0.0F ? std::min(heat, 1.0F) : 0.0F) * LastTexel;
		const auto index = std::min(static_cast< size_t >(position), TexelCount - 2);
		const auto factor = position - static_cast< float >(index);
		const auto row = this->texels();
		const auto & start = row[index];
		const auto & end = row[index + 1];

		return {
			.colour = mix(start.colour, end.colour, factor),
			.logLuminance = (start.logLuminance * (1.0F - factor)) + (end.logLuminance * factor)
		};
	}

	float
	EmissionRamp::heatFromTemperature (float kelvin) noexcept
	{
		const auto heat = (kelvin - MinimumTemperature) / (MaximumTemperature - MinimumTemperature);

		/* NOTE: The comparison sends a NaN to 0. */
		return heat > 0.0F ? std::min(heat, 1.0F) : 0.0F;
	}
}
