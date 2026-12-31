/*
 * src/WaveFactory/DrumSynthesizer.hpp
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
#include <cstdint>
#include <vector>

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief Generates the percussion of General MIDI in the manner of the analog rhythm machines of the 80s (TR-808, TR-909).
	 * @note Owner decision, 2026-12-31: that style, not a realistic kit. A drum is one hit, whatever the length of its note.
	 */
	class DrumSynthesizer final
	{
		public:

			/** @brief The first percussion note known (High Q, General MIDI 2). */
			static constexpr uint8_t FirstNote{27};

			/** @brief The last percussion note known (Open Surdo, General MIDI 2). */
			static constexpr uint8_t LastNote{87};

			/** @brief The longest hit, in seconds. */
			static constexpr float MaxSeconds{4.0F};

			/**
			 * @brief Generates a hit. The same samples at each call, on every platform with the portable floating point.
			 * @param note The note of the percussion channel.
			 * @param sampleRate The sample rate in Hz.
			 * @return std::vector< float > Mono samples, their peak the level of this drum in the kit (1 at most). Empty for a
			 * note without a drum, or whose sound is entirely above what the sample rate can hold.
			 */
			[[nodiscard]]
			static std::vector< float > render (uint8_t note, uint32_t sampleRate) noexcept;

			/**
			 * @brief Returns the voice a note plays on: a hit cuts the one still sounding on its voice.
			 * @note A drum has one voice; the closed, pedal and open hi-hats share theirs, as the pairs of General MIDI
			 * (whistle, guiro, cuica, triangle) do.
			 * @param note The note of the percussion channel.
			 * @return uint8_t The first note of those sharing the voice.
			 */
			[[nodiscard]]
			static uint8_t voiceOf (uint8_t note) noexcept;
	};
}
