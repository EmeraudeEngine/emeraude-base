/*
 * src/WaveFactory/InstrumentSynthesizer.hpp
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

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief Plays a note of one of the 128 instruments of General MIDI in the manner of the synthesizers of the 80s.
	 * @note Owner decision, 2026-12-31: frequency modulation (DX7) for the struck and plucked instruments, two oscillators
	 * in a resonant low-pass filter (Juno, Minimoog) for the held ones. The timbre evolves during the note.
	 */
	class InstrumentSynthesizer final
	{
		public:

			/** @brief The samples between two updates of the envelopes, the filter and the pitch. */
			static constexpr size_t BlockSize{16};

			/** @brief What is known of a note when it starts. */
			struct Note
			{
				uint8_t program{0};		  /* The instrument, from 0 to 127 (the bits above are ignored). */
				float frequency{440.0F};  /* In Hz, above 0. */
				float velocity{1.0F};	  /* From 0 to 1. It acts on the timbre alone: the level is the caller's. */
				uint32_t heldSamples{0};  /* How long the key is down. The sound dies away after that. */
				uint32_t sampleRate{48000}; /* In Hz, not 0. */
			};

			/**
			 * @brief Starts a note.
			 * @param note The note.
			 */
			explicit InstrumentSynthesizer (const Note & note) noexcept;

			/**
			 * @brief Returns how long a note sounds, until it is inaudible (-60 dB).
			 * @param note The note.
			 * @return uint32_t In samples, saturated: heldSamples and what it takes to die away, or less for an instrument
			 * that dies away by itself.
			 */
			[[nodiscard]]
			static uint32_t sampleCount (const Note & note) noexcept;

			/**
			 * @brief Generates the next samples of the note.
			 * @param frequency The frequency over these samples, the glide, the bend and the vibrato of the channel included.
			 * @param block Where they are written, mono, BlockSize samples at most.
			 */
			void render (float frequency, std::span< float > block) noexcept;

			/**
			 * @brief Changes how long the key is down: the tempo of the song changed. Without effect once it is up.
			 * @param heldSamples The samples from the start of the note. Never before the samples already generated.
			 */
			void hold (uint32_t heldSamples) noexcept;

		private:

			/** @brief The state of a pair of operators. */
			struct PairState
			{
				float index{0.0F};	  /* At the end of the last block, in cycles. */
				float level{0.0F};	  /* At the end of the last block. */
				float modulator{0.0F}; /* The last sample of the modulator, for its feedback. */
			};

			/** @brief Adds the two pairs of operators to a block. */
			void addPairs (float frequency, std::span< float > block, float time) noexcept;

			/** @brief Adds the oscillators and the noise, filtered, to a block. */
			void addOscillators (float frequency, std::span< float > block, float time) noexcept;

			Note m_note;
			double m_cycles{0.0};	  /* The cycles elapsed since the start of the note. */
			uint32_t m_position{0};	  /* The samples generated. */
			float m_decayScale{1.0F}; /* A high note dies away faster. */
			float m_level{0.0F};	  /* At the end of the last block. */
			float m_noiseLevel{0.0F}; /* At the end of the last block. */
			uint32_t m_noiseSeed{0};
			float m_filterBand{0.0F};
			float m_filterLow{0.0F};
			std::array< PairState, 2 > m_pairs{};
	};
}
