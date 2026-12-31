/*
 * src/WaveFactory/SendEffects.hpp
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
#include <cstdint>
#include <span>
#include <vector>

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief The reverb and the chorus the channels of a song share: each channel sends them a part of its sound.
	 * @note In the manner of the 80s, as the instruments (owner decision, 2026-12-31): the plate of J. Dattorro, "Effect
	 * Design, Part 1: Reverberator and Other Filters", JAES 45(9), 1997, and the two delays in opposition of a Juno chorus.
	 */
	class SendEffects final
	{
		public:

			/**
			 * @brief Prepares the effects, silent.
			 * @param sampleRate The sample rate in Hz, not 0.
			 */
			explicit SendEffects (uint32_t sampleRate) noexcept;

			/**
			 * @brief Adds the effects of the next samples to a mix.
			 * @param reverbSend What the channels send to the reverb, mono. A non-finite sample is silence.
			 * @param chorusSend What they send to the chorus, mono, as long.
			 * @param output The mix, stereo interleaved, twice as long.
			 */
			void process (std::span< const float > reverbSend, std::span< const float > chorusSend, std::span< float > output) noexcept;

		private:

			/** @brief A line of past samples. */
			class Delay final
			{
				public:

					Delay () noexcept = default;

					/** @param longest The longest delay read, in samples. */
					explicit Delay (size_t longest) noexcept;

					/** @brief Adds a sample: it is the one a delay of 1 reads. */
					void push (float sample) noexcept;

					/** @brief Returns the sample pushed a count of samples ago, from 1 to the longest. */
					[[nodiscard]]
					float at (size_t delay) const noexcept;

					/** @brief Returns the signal between two samples, in a straight line. */
					[[nodiscard]]
					float between (float delay) const noexcept;

					/** @brief Forgets everything. */
					void clear () noexcept;

				private:

					std::vector< float > m_samples{0.0F}; /* A power of two. */
					size_t m_next{0};
			};

			/** @brief A diffuser: every frequency goes through, spread over time. */
			struct AllPass
			{
				Delay line;
				size_t length{1};
				float gain{0.0F};
				float offset{0.0F}; /* What moves the length, in samples, for processMoved(). */

				/** @brief Filters a sample, the length moved by the offset. */
				[[nodiscard]]
				float processMoved (float input) noexcept;

				/** @brief Filters a sample. */
				[[nodiscard]]
				float process (float input) noexcept;
			};

			/** @brief An all-pass filter of the reference design. */
			struct Diffusion
			{
				float length{0.0F};
				float gain{0.0F};
			};

			/** @brief A half of the tank, where the sound turns. */
			struct Half
			{
				AllPass modulated;
				Delay first;
				AllPass second;
				Delay last;
				size_t firstLength{1};
				size_t lastLength{1};
				float damped{0.0F};
			};

			/** @brief Returns a length of the reference design at this sample rate. */
			[[nodiscard]]
			size_t scaled (float length) const noexcept;

			/** @brief Prepares an all-pass filter of the reference design. */
			[[nodiscard]]
			AllPass makeAllPass (const Diffusion & diffusion) const noexcept;

			/** @brief Adds a sample of the reverb to the mix. */
			void addReverb (float input, std::span< float, 2 > output) noexcept;

			/** @brief Adds a sample of the chorus to the mix. */
			void addChorus (float input, std::span< float, 2 > output) noexcept;

			/** @brief Forgets the sound that still turns. */
			void clear () noexcept;

			float m_sampleRate;
			uint64_t m_position{0}; /* The samples processed, for the slow waves. */
			float m_lowCut{0.0F};	/* What the reverb does not take: below 120 Hz. */
			float m_lowCutStep;
			float m_bandLimited{0.0F};
			size_t m_preDelay;
			std::array< AllPass, 4 > m_diffusers;
			std::array< Half, 2 > m_halves;
			Delay m_input;
			Delay m_chorus;
			std::array< size_t, 14 > m_taps{};
			uint64_t m_heard{0}; /* The last position something was heard at. */
			bool m_isSilent{true};
	};
}
