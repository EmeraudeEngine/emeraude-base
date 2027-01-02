/*
 * src/WaveFactory/DrumSynthesizer.cpp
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

#include "DrumSynthesizer.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <random>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "PortableRandom.hpp"

namespace EmEn::Base::WaveFactory
{
	namespace
	{
		/* NOTE: Every decay is the time constant of an exponential, in seconds: -8.7 dB each. */

		/** @brief An oscillator whose frequency falls (or rises) to its final value. */
		struct Tone
		{
			float frequency{0.0F};	/* The final one, in Hz. 0: no tone. */
			float sweepRatio{1.0F}; /* The first frequency, against the final one. */
			float sweepTime{0.01F}; /* The time constant of the sweep, in seconds. */
			float decay{0.0F};
			float level{0.0F};
			bool isSquare{false}; /* Else a sine. */
		};

		/** @brief A filtered white noise. */
		struct Noise
		{
			float frequency{0.0F};	/* Of the filter, in Hz. 0: no noise. */
			float resonance{0.7F};	/* The Q of the filter. */
			float attack{0.0F};		/* In seconds. */
			float decay{0.0F};
			float level{0.0F};
			bool isHighPass{false}; /* Else a band-pass. */
		};

		/** @brief The six square oscillators of the machines' cymbals, high-passed. */
		struct Metal
		{
			float frequency{0.0F}; /* Of the filter, in Hz. 0: no metal. */
			float decay{0.0F};
			float level{0.0F};
		};

		/** @brief The noise and the metal struck several times (a clap, a guiro): the last strike has their own decay. */
		struct Bursts
		{
			uint8_t count{1};
			float spacing{0.0F}; /* In seconds. */
			float decay{0.0F};	 /* Of the strikes before the last. */
		};

		/** @brief The room around a drum, a filtered noise: it lasts, then falls. A short fall after a long hold is a gate. */
		struct Ambience
		{
			float frequency{0.0F}; /* Of the filter, in Hz. 0: no room. */
			float hold{0.0F};	   /* In seconds. */
			float decay{0.0F};	   /* After the hold. */
			float level{0.0F};
		};

		/** @brief What a drum is made of. */
		struct Recipe
		{
			float level{0.0F}; /* The peak of the hit. */
			float drive{0.0F}; /* The saturation. 0: none. */
			std::array< Tone, 4 > tones{};
			Noise noise{};
			Metal metal{};
			Bursts bursts{};
			Ambience ambience{};
		};

		/** @brief The last note of the standard kit. */
		constexpr uint8_t LastStandardNote{87};

		constexpr size_t RecipeCount{static_cast< size_t >(LastStandardNote) - DrumSynthesizer::FirstNote + 1};

		constexpr std::array< Recipe, RecipeCount > Recipes{{
			/* 27: High Q. */
			{.level = 0.25F, .tones = {{{.frequency = 400.0F, .sweepRatio = 8.0F, .sweepTime = 0.012F, .decay = 0.03F, .level = 1.0F}}}},
			/* 28: Slap. */
			{.level = 0.39F, .noise = {.frequency = 1500.0F, .resonance = 1.5F, .decay = 0.03F, .level = 1.0F}},
			/* 29: Scratch push. */
			{.level = 0.34F, .noise = {.frequency = 1800.0F, .resonance = 3.0F, .attack = 0.03F, .decay = 0.03F, .level = 1.0F}},
			/* 30: Scratch pull. */
			{.level = 0.42F, .noise = {.frequency = 1100.0F, .resonance = 3.0F, .attack = 0.03F, .decay = 0.03F, .level = 1.0F}},
			/* 31: Sticks. */
			{.level = 0.22F, .tones = {{{.frequency = 1900.0F, .decay = 0.012F, .level = 1.0F}}}, .noise = {.frequency = 3500.0F, .decay = 0.008F, .level = 0.4F}},
			/* 32: Square click. */
			{.level = 0.13F, .tones = {{{.frequency = 1000.0F, .decay = 0.006F, .level = 1.0F, .isSquare = true}}}},
			/* 33: Metronome click. */
			{.level = 0.12F, .tones = {{{.frequency = 1500.0F, .decay = 0.01F, .level = 1.0F}}}},
			/* 34: Metronome bell. */
			{.level = 0.12F, .tones = {{{.frequency = 2200.0F, .decay = 0.08F, .level = 1.0F}, {.frequency = 4400.0F, .decay = 0.04F, .level = 0.4F}}}},
			/* 35: Acoustic bass drum: the long 808. */
			{.level = 0.7F, .drive = 1.5F, .tones = {{{.frequency = 46.0F, .sweepRatio = 4.0F, .sweepTime = 0.012F, .decay = 0.32F, .level = 1.0F}}}, .noise = {.frequency = 1500.0F, .decay = 0.003F, .level = 0.15F}},
			/* 36: Bass drum: the short 909. */
			{.level = 0.6F, .drive = 2.0F, .tones = {{{.frequency = 52.0F, .sweepRatio = 5.0F, .sweepTime = 0.018F, .decay = 0.17F, .level = 1.0F}}}, .noise = {.frequency = 2500.0F, .decay = 0.004F, .level = 0.35F}},
			/* 37: Side stick. */
			{.level = 0.34F, .tones = {{{.frequency = 1667.0F, .decay = 0.01F, .level = 1.0F}, {.frequency = 455.0F, .decay = 0.015F, .level = 0.7F}}}, .noise = {.frequency = 2500.0F, .decay = 0.004F, .level = 0.4F}},
			/* 38: Acoustic snare. */
			{.level = 0.6F, .tones = {{{.frequency = 180.0F, .sweepRatio = 1.6F, .sweepTime = 0.01F, .decay = 0.055F, .level = 1.0F}, {.frequency = 330.0F, .decay = 0.035F, .level = 0.6F}}}, .noise = {.frequency = 1800.0F, .decay = 0.075F, .level = 1.1F, .isHighPass = true}},
			/* 39: Hand clap. */
			{.level = 0.35F, .noise = {.frequency = 1100.0F, .resonance = 1.6F, .decay = 0.075F, .level = 1.0F}, .bursts = {.count = 4, .spacing = 0.011F, .decay = 0.006F}},
			/* 40: Electric snare. */
			{.level = 0.65F, .tones = {{{.frequency = 220.0F, .sweepRatio = 1.8F, .sweepTime = 0.01F, .decay = 0.045F, .level = 1.0F}, {.frequency = 410.0F, .decay = 0.03F, .level = 0.6F}}}, .noise = {.frequency = 2600.0F, .decay = 0.055F, .level = 1.2F, .isHighPass = true}},
			/* 41: Low floor tom. */
			{.level = 0.5F, .tones = {{{.frequency = 78.0F, .sweepRatio = 1.7F, .sweepTime = 0.03F, .decay = 0.169F, .level = 1.0F}}}, .noise = {.frequency = 900.0F, .decay = 0.02F, .level = 0.12F}},
			/* 42: Closed hi-hat. */
			{.level = 0.5F, .noise = {.frequency = 8000.0F, .decay = 0.015F, .level = 0.4F, .isHighPass = true}, .metal = {.frequency = 7500.0F, .decay = 0.018F, .level = 1.0F}},
			/* 43: High floor tom. */
			{.level = 0.45F, .tones = {{{.frequency = 95.0F, .sweepRatio = 1.7F, .sweepTime = 0.03F, .decay = 0.162F, .level = 1.0F}}}, .noise = {.frequency = 900.0F, .decay = 0.02F, .level = 0.12F}},
			/* 44: Pedal hi-hat. */
			{.level = 0.35F, .noise = {.frequency = 7000.0F, .decay = 0.02F, .level = 0.4F, .isHighPass = true}, .metal = {.frequency = 6500.0F, .decay = 0.028F, .level = 1.0F}},
			/* 45: Low tom. */
			{.level = 0.4F, .tones = {{{.frequency = 115.0F, .sweepRatio = 1.7F, .sweepTime = 0.03F, .decay = 0.154F, .level = 1.0F}}}, .noise = {.frequency = 900.0F, .decay = 0.02F, .level = 0.12F}},
			/* 46: Open hi-hat. */
			{.level = 0.5F, .noise = {.frequency = 8000.0F, .decay = 0.11F, .level = 0.4F, .isHighPass = true}, .metal = {.frequency = 7000.0F, .decay = 0.13F, .level = 1.0F}},
			/* 47: Low mid tom. */
			{.level = 0.36F, .tones = {{{.frequency = 138.0F, .sweepRatio = 1.7F, .sweepTime = 0.03F, .decay = 0.145F, .level = 1.0F}}}, .noise = {.frequency = 900.0F, .decay = 0.02F, .level = 0.12F}},
			/* 48: High mid tom. */
			{.level = 0.33F, .tones = {{{.frequency = 165.0F, .sweepRatio = 1.7F, .sweepTime = 0.03F, .decay = 0.134F, .level = 1.0F}}}, .noise = {.frequency = 900.0F, .decay = 0.02F, .level = 0.12F}},
			/* 49: Crash cymbal 1. */
			{.level = 0.61F, .noise = {.frequency = 5000.0F, .decay = 0.3F, .level = 0.8F, .isHighPass = true}, .metal = {.frequency = 4500.0F, .decay = 0.4F, .level = 0.8F}},
			/* 50: High tom. */
			{.level = 0.3F, .tones = {{{.frequency = 200.0F, .sweepRatio = 1.7F, .sweepTime = 0.03F, .decay = 0.12F, .level = 1.0F}}}, .noise = {.frequency = 900.0F, .decay = 0.02F, .level = 0.12F}},
			/* 51: Ride cymbal 1. */
			{.level = 0.22F, .tones = {{{.frequency = 3150.0F, .decay = 0.05F, .level = 0.25F}}}, .metal = {.frequency = 6500.0F, .decay = 0.35F, .level = 1.0F}},
			/* 52: Chinese cymbal. */
			{.level = 0.6F, .noise = {.frequency = 4000.0F, .decay = 0.18F, .level = 0.7F, .isHighPass = true}, .metal = {.frequency = 3200.0F, .decay = 0.24F, .level = 1.0F}},
			/* 53: Ride bell. */
			{.level = 0.12F, .tones = {{{.frequency = 1580.0F, .decay = 0.22F, .level = 0.8F}, {.frequency = 2370.0F, .decay = 0.16F, .level = 0.5F}}}, .metal = {.frequency = 7000.0F, .decay = 0.25F, .level = 0.4F}},
			/* 54: Tambourine. */
			{.level = 0.63F, .noise = {.frequency = 7500.0F, .decay = 0.045F, .level = 0.8F, .isHighPass = true}, .metal = {.frequency = 8000.0F, .decay = 0.05F, .level = 1.0F}, .bursts = {.count = 2, .spacing = 0.02F, .decay = 0.012F}},
			/* 55: Splash cymbal. */
			{.level = 0.63F, .noise = {.frequency = 6500.0F, .decay = 0.13F, .level = 0.9F, .isHighPass = true}, .metal = {.frequency = 6000.0F, .decay = 0.15F, .level = 0.7F}},
			/* 56: Cowbell. */
			{.level = 0.12F, .tones = {{{.frequency = 540.0F, .decay = 0.085F, .level = 1.0F, .isSquare = true}, {.frequency = 800.0F, .decay = 0.085F, .level = 0.8F, .isSquare = true}}}},
			/* 57: Crash cymbal 2. */
			{.level = 0.6F, .noise = {.frequency = 5800.0F, .decay = 0.26F, .level = 0.8F, .isHighPass = true}, .metal = {.frequency = 5200.0F, .decay = 0.34F, .level = 0.8F}},
			/* 58: Vibraslap. */
			{.level = 0.15F, .noise = {.frequency = 3000.0F, .resonance = 5.0F, .decay = 0.05F, .level = 1.0F}, .bursts = {.count = 16, .spacing = 0.025F, .decay = 0.008F}},
			/* 59: Ride cymbal 2. */
			{.level = 0.21F, .tones = {{{.frequency = 2800.0F, .decay = 0.05F, .level = 0.25F}}}, .metal = {.frequency = 6000.0F, .decay = 0.38F, .level = 1.0F}},
			/* 60: High bongo. */
			{.level = 0.17F, .tones = {{{.frequency = 420.0F, .sweepRatio = 1.3F, .sweepTime = 0.008F, .decay = 0.05F, .level = 1.0F}}}, .noise = {.frequency = 2200.0F, .decay = 0.005F, .level = 0.3F}},
			/* 61: Low bongo. */
			{.level = 0.17F, .tones = {{{.frequency = 310.0F, .sweepRatio = 1.3F, .sweepTime = 0.008F, .decay = 0.07F, .level = 1.0F}}}, .noise = {.frequency = 1800.0F, .decay = 0.005F, .level = 0.3F}},
			/* 62: Mute high conga. */
			{.level = 0.2F, .tones = {{{.frequency = 370.0F, .sweepRatio = 1.25F, .sweepTime = 0.006F, .decay = 0.03F, .level = 1.0F}}}, .noise = {.frequency = 1800.0F, .decay = 0.008F, .level = 0.4F}},
			/* 63: Open high conga. */
			{.level = 0.15F, .tones = {{{.frequency = 360.0F, .sweepRatio = 1.15F, .sweepTime = 0.01F, .decay = 0.1F, .level = 1.0F}}}, .noise = {.frequency = 1600.0F, .decay = 0.004F, .level = 0.2F}},
			/* 64: Low conga. */
			{.level = 0.14F, .tones = {{{.frequency = 235.0F, .sweepRatio = 1.15F, .sweepTime = 0.01F, .decay = 0.12F, .level = 1.0F}}}, .noise = {.frequency = 1300.0F, .decay = 0.004F, .level = 0.2F}},
			/* 65: High timbale. */
			{.level = 0.24F, .tones = {{{.frequency = 520.0F, .sweepRatio = 1.2F, .sweepTime = 0.01F, .decay = 0.1F, .level = 1.0F}, {.frequency = 1130.0F, .decay = 0.05F, .level = 0.4F}}}, .noise = {.frequency = 3500.0F, .decay = 0.02F, .level = 0.3F}},
			/* 66: Low timbale. */
			{.level = 0.28F, .tones = {{{.frequency = 390.0F, .sweepRatio = 1.2F, .sweepTime = 0.01F, .decay = 0.12F, .level = 1.0F}, {.frequency = 850.0F, .decay = 0.06F, .level = 0.4F}}}, .noise = {.frequency = 3000.0F, .decay = 0.02F, .level = 0.3F}},
			/* 67: High agogo. */
			{.level = 0.1F, .tones = {{{.frequency = 1130.0F, .decay = 0.1F, .level = 1.0F}, {.frequency = 1690.0F, .decay = 0.07F, .level = 0.6F}}}},
			/* 68: Low agogo. */
			{.level = 0.13F, .tones = {{{.frequency = 860.0F, .decay = 0.11F, .level = 1.0F}, {.frequency = 1290.0F, .decay = 0.08F, .level = 0.6F}}}},
			/* 69: Cabasa. */
			{.level = 0.25F, .noise = {.frequency = 6500.0F, .attack = 0.012F, .decay = 0.02F, .level = 1.0F, .isHighPass = true}},
			/* 70: Maracas. */
			{.level = 0.27F, .noise = {.frequency = 6000.0F, .attack = 0.004F, .decay = 0.013F, .level = 1.0F, .isHighPass = true}},
			/* 71: Short whistle. */
			{.level = 0.39F, .tones = {{{.frequency = 2350.0F, .decay = 0.05F, .level = 1.0F}, {.frequency = 2420.0F, .decay = 0.05F, .level = 0.9F}}}, .noise = {.frequency = 2400.0F, .resonance = 8.0F, .decay = 0.05F, .level = 0.15F}},
			/* 72: Long whistle. */
			{.level = 0.29F, .tones = {{{.frequency = 2350.0F, .decay = 0.2F, .level = 1.0F}, {.frequency = 2420.0F, .decay = 0.2F, .level = 0.9F}}}, .noise = {.frequency = 2400.0F, .resonance = 8.0F, .decay = 0.2F, .level = 0.15F}},
			/* 73: Short guiro. */
			{.level = 0.21F, .noise = {.frequency = 3500.0F, .resonance = 2.5F, .decay = 0.012F, .level = 1.0F}, .bursts = {.count = 6, .spacing = 0.011F, .decay = 0.004F}},
			/* 74: Long guiro. */
			{.level = 0.14F, .noise = {.frequency = 3200.0F, .resonance = 2.5F, .decay = 0.015F, .level = 1.0F}, .bursts = {.count = 14, .spacing = 0.018F, .decay = 0.006F}},
			/* 75: Claves. */
			{.level = 0.18F, .tones = {{{.frequency = 2500.0F, .decay = 0.018F, .level = 1.0F}}}},
			/* 76: High wood block. */
			{.level = 0.23F, .tones = {{{.frequency = 1050.0F, .decay = 0.02F, .level = 1.0F}, {.frequency = 1600.0F, .decay = 0.01F, .level = 0.4F}}}},
			/* 77: Low wood block. */
			{.level = 0.24F, .tones = {{{.frequency = 760.0F, .decay = 0.025F, .level = 1.0F}, {.frequency = 1180.0F, .decay = 0.012F, .level = 0.4F}}}},
			/* 78: Mute cuica. */
			{.level = 0.48F, .tones = {{{.frequency = 620.0F, .sweepRatio = 0.6F, .sweepTime = 0.03F, .decay = 0.04F, .level = 1.0F}}}, .noise = {.frequency = 1200.0F, .resonance = 3.0F, .decay = 0.03F, .level = 0.1F}},
			/* 79: Open cuica. */
			{.level = 0.15F, .tones = {{{.frequency = 480.0F, .sweepRatio = 1.5F, .sweepTime = 0.09F, .decay = 0.11F, .level = 1.0F}}}, .noise = {.frequency = 1000.0F, .resonance = 3.0F, .decay = 0.08F, .level = 0.1F}},
			/* 80: Mute triangle. */
			{.level = 0.06F, .tones = {{{.frequency = 5250.0F, .decay = 0.025F, .level = 1.0F}, {.frequency = 8150.0F, .decay = 0.015F, .level = 0.5F}}}},
			/* 81: Open triangle. */
			{.level = 0.11F, .tones = {{{.frequency = 5250.0F, .decay = 0.35F, .level = 1.0F}, {.frequency = 8150.0F, .decay = 0.22F, .level = 0.5F}}}},
			/* 82: Shaker. */
			{.level = 0.21F, .noise = {.frequency = 7000.0F, .attack = 0.02F, .decay = 0.022F, .level = 1.0F, .isHighPass = true}},
			/* 83: Jingle bell. */
			{.level = 0.39F, .tones = {{{.frequency = 5900.0F, .decay = 0.08F, .level = 0.5F}, {.frequency = 7300.0F, .decay = 0.07F, .level = 0.5F}}}, .metal = {.frequency = 8000.0F, .decay = 0.07F, .level = 0.7F}, .bursts = {.count = 3, .spacing = 0.035F, .decay = 0.015F}},
			/* 84: Bell tree. */
			{.level = 0.04F, .tones = {{{.frequency = 3600.0F, .sweepRatio = 1.9F, .sweepTime = 0.35F, .decay = 0.3F, .level = 1.0F}, {.frequency = 5100.0F, .sweepRatio = 1.7F, .sweepTime = 0.35F, .decay = 0.25F, .level = 0.6F}}}},
			/* 85: Castanets. */
			{.level = 0.1F, .tones = {{{.frequency = 1450.0F, .decay = 0.008F, .level = 0.7F}}}, .noise = {.frequency = 2400.0F, .resonance = 2.0F, .decay = 0.01F, .level = 1.0F}, .bursts = {.count = 2, .spacing = 0.03F, .decay = 0.007F}},
			/* 86: Mute surdo. */
			{.level = 0.81F, .tones = {{{.frequency = 72.0F, .sweepRatio = 1.5F, .sweepTime = 0.015F, .decay = 0.05F, .level = 1.0F}}}, .noise = {.frequency = 500.0F, .decay = 0.01F, .level = 0.2F}},
			/* 87: Open surdo. */
			{.level = 0.64F, .tones = {{{.frequency = 68.0F, .sweepRatio = 1.4F, .sweepTime = 0.02F, .decay = 0.22F, .level = 1.0F}}}, .noise = {.frequency = 500.0F, .decay = 0.01F, .level = 0.1F}}
		}};

		/** @brief The note of the lowest timpani (F2) and of the highest one (F3). */
		constexpr uint8_t FirstTimpani{41};
		constexpr uint8_t LastTimpani{53};

		/** @brief The pitch of each timpani, in Hz: the one of its note. */
		constexpr std::array< float, LastTimpani - FirstTimpani + 1 > TimpaniFrequencies{
			87.307F, 92.499F, 97.999F, 103.826F, 110.0F, 116.541F, 123.471F, 130.813F, 138.591F, 146.832F, 155.563F, 164.814F, 174.614F
		};

		/**
		 * @brief Returns a timpani: the modes of its skin near the ratios 1, 3/2, 2 and 5/2 that give it a pitch, which a
		 * membrane alone has not: T. D. Rossing, "The Physics of Kettledrums", Scientific American 247(5), 1982. The fall at
		 * the strike and the saturation are those of the electronic drums of the 80s.
		 */
		[[nodiscard]]
		Recipe
		timpani (uint8_t note) noexcept
		{
			const auto step = static_cast< size_t >(note) - FirstTimpani;
			const float frequency = std::span{TimpaniFrequencies}[step];
			/* The high ones are damped sooner. */
			const float decay = 0.43F - (0.013F * static_cast< float >(step));

			return {
				.level = 0.42F - (0.0145F * static_cast< float >(step)),
				.drive = 1.3F,
				.tones = {{
					{.frequency = frequency, .sweepRatio = 1.25F, .sweepTime = 0.018F, .decay = decay, .level = 1.0F},
					{.frequency = frequency * 1.5F, .sweepRatio = 1.25F, .sweepTime = 0.018F, .decay = decay * 0.9F, .level = 0.7F},
					{.frequency = frequency * 1.98F, .sweepRatio = 1.2F, .sweepTime = 0.018F, .decay = decay * 0.65F, .level = 0.45F},
					{.frequency = frequency * 2.44F, .decay = decay * 0.4F, .level = 0.3F}
				}},
				.noise = {.frequency = 480.0F, .resonance = 0.8F, .decay = 0.025F, .level = 1.5F}
			};
		}

		/** @brief Returns what a drum of the standard kit is made of, nothing for a note without one. */
		[[nodiscard]]
		Recipe
		standardRecipe (uint8_t note) noexcept
		{
			if ( note < DrumSynthesizer::FirstNote || note > LastStandardNote )
			{
				return {};
			}

			return std::span{Recipes}[static_cast< size_t >(note) - DrumSynthesizer::FirstNote];
		}

		/** @brief The skins of a kit, which its room is heard around. */
		enum class Skin : uint8_t
		{
			None,
			BassDrum,
			Snare,
			Tom
		};

		/** @brief Returns the skin a note of General MIDI strikes. */
		[[nodiscard]]
		Skin
		skinOf (uint8_t note) noexcept
		{
			switch ( note )
			{
				case 35 :
				case 36 :
					return Skin::BassDrum;

				case 38 :
				case 40 :
					return Skin::Snare;

				case 41 :
				case 43 :
				case 45 :
				case 47 :
				case 48 :
				case 50 :
					return Skin::Tom;

				default :
					return Skin::None;
			}
		}

		/** @brief Returns what a drum of the room kit is made of. */
		[[nodiscard]]
		Recipe
		roomRecipe (uint8_t note) noexcept
		{
			auto recipe = standardRecipe(note);

			switch ( skinOf(note) )
			{
				case Skin::BassDrum :
					recipe.ambience = {.frequency = 260.0F, .hold = 0.02F, .decay = 0.07F, .level = 0.5F};
					break;

				case Skin::Snare :
					recipe.ambience = {.frequency = 1500.0F, .hold = 0.02F, .decay = 0.08F, .level = 1.0F};
					break;

				case Skin::Tom :
					recipe.ambience = {.frequency = 600.0F, .hold = 0.02F, .decay = 0.09F, .level = 0.55F};
					recipe.level *= 1.1F;
					break;

				case Skin::None :
					break;
			}

			return recipe;
		}

		/** @brief Returns what a drum of the power kit is made of. */
		[[nodiscard]]
		Recipe
		powerRecipe (uint8_t note) noexcept
		{
			auto recipe = standardRecipe(note);

			switch ( skinOf(note) )
			{
				case Skin::BassDrum :
					recipe.ambience = {.frequency = 320.0F, .hold = 0.13F, .decay = 0.015F, .level = 0.55F};
					recipe.drive = 2.6F;
					recipe.level = 0.57F;
					break;

				case Skin::Snare :
					recipe.ambience = {.frequency = 1300.0F, .hold = 0.2F, .decay = 0.015F, .level = 1.1F};
					recipe.drive = 1.4F;
					recipe.level = 0.26F;
					break;

				case Skin::Tom :
					recipe.ambience = {.frequency = 500.0F, .hold = 0.24F, .decay = 0.02F, .level = 0.8F};
					recipe.drive = 1.6F;
					recipe.level *= 0.7F;
					break;

				case Skin::None :
					break;
			}

			return recipe;
		}

		/** @brief Returns what a drum of the TR-808 is made of: its long bass drum, its dry toms; the standard kit has the rest. */
		[[nodiscard]]
		Recipe
		analogRecipe (uint8_t note) noexcept
		{
			/* A tom of the TR-808: its pitch falls little, and it has no attack. */
			const auto tom = [] (float frequency, float level) {
				return Recipe{.level = level, .tones = {{{.frequency = frequency, .sweepRatio = 1.25F, .sweepTime = 0.02F, .decay = 0.11F, .level = 1.0F}}}, .noise = {.frequency = 700.0F, .decay = 0.03F, .level = 0.06F}};
			};

			switch ( note )
			{
				case 36 :
					return standardRecipe(35);

				/* The two tones of its snare, and its wires: thinner, and brighter. */
				case 38 :
				case 40 :
					return {.level = 0.58F, .tones = {{{.frequency = 178.0F, .decay = 0.05F, .level = 0.8F}, {.frequency = 335.0F, .decay = 0.03F, .level = 0.6F}}}, .noise = {.frequency = 2200.0F, .decay = 0.055F, .level = 1.0F, .isHighPass = true}};

				case 41 :
					return tom(82.0F, 0.5F);

				case 43 :
					return tom(98.0F, 0.46F);

				case 45 :
					return tom(122.0F, 0.42F);

				case 47 :
					return tom(145.0F, 0.38F);

				case 48 :
					return tom(168.0F, 0.34F);

				case 50 :
					return tom(200.0F, 0.31F);

				/* Its one cymbal. */
				case 49 :
				case 57 :
					return {.level = 0.5F, .metal = {.frequency = 4200.0F, .decay = 0.32F, .level = 1.0F}};

				default :
					return standardRecipe(note);
			}
		}

		/** @brief Returns what a drum of the orchestra is made of: the notes of the kit "Orchestra" of Roland GS. */
		[[nodiscard]]
		Recipe
		orchestraRecipe (uint8_t note) noexcept
		{
			if ( note >= FirstTimpani && note <= LastTimpani )
			{
				return timpani(note);
			}

			switch ( note )
			{
				/* The hi-hats and the ride, which the timpani put out of their place. */
				case 27 :
					return standardRecipe(42);

				case 28 :
					return standardRecipe(44);

				case 29 :
					return standardRecipe(46);

				case 30 :
					return standardRecipe(51);

				/* Concert bass drum 2, then 1: wide, without a click. */
				case 35 :
					return {.level = 0.68F, .drive = 2.0F, .tones = {{{.frequency = 41.0F, .sweepRatio = 1.6F, .sweepTime = 0.03F, .decay = 0.4F, .level = 1.0F}, {.frequency = 66.0F, .sweepRatio = 1.4F, .sweepTime = 0.03F, .decay = 0.3F, .level = 0.75F}}}, .noise = {.frequency = 190.0F, .attack = 0.004F, .decay = 0.06F, .level = 2.0F}};

				case 36 :
					return {.level = 0.62F, .drive = 2.2F, .tones = {{{.frequency = 46.0F, .sweepRatio = 1.7F, .sweepTime = 0.028F, .decay = 0.33F, .level = 1.0F}, {.frequency = 74.0F, .sweepRatio = 1.5F, .sweepTime = 0.028F, .decay = 0.25F, .level = 0.75F}}}, .noise = {.frequency = 240.0F, .attack = 0.002F, .decay = 0.05F, .level = 2.0F}};

				/* Concert snare drums: near each other, the two hands of a roll. */
				case 38 :
					return {.level = 0.5F, .tones = {{{.frequency = 200.0F, .sweepRatio = 1.25F, .sweepTime = 0.01F, .decay = 0.04F, .level = 0.8F}, {.frequency = 335.0F, .decay = 0.03F, .level = 0.5F}}}, .noise = {.frequency = 2600.0F, .resonance = 0.6F, .decay = 0.075F, .level = 1.6F}};

				case 40 :
					return {.level = 0.5F, .tones = {{{.frequency = 206.0F, .sweepRatio = 1.25F, .sweepTime = 0.01F, .decay = 0.04F, .level = 0.8F}, {.frequency = 345.0F, .decay = 0.03F, .level = 0.5F}}}, .noise = {.frequency = 2850.0F, .resonance = 0.6F, .decay = 0.07F, .level = 1.6F}};

				case 39 :
					return standardRecipe(85);

				/* Concert cymbals 2, then 1: the pair struck, it opens then rings. */
				case 57 :
					return {.level = 0.38F, .noise = {.frequency = 2800.0F, .attack = 0.012F, .decay = 0.5F, .level = 1.0F, .isHighPass = true}, .metal = {.frequency = 2600.0F, .decay = 0.52F, .level = 0.5F}};

				case 59 :
					return {.level = 0.4F, .noise = {.frequency = 3600.0F, .attack = 0.008F, .decay = 0.38F, .level = 1.0F, .isHighPass = true}, .metal = {.frequency = 3400.0F, .decay = 0.42F, .level = 0.5F}};

				/* Applause. */
				case 88 :
					return {.level = 0.3F, .noise = {.frequency = 1500.0F, .resonance = 0.8F, .attack = 0.06F, .decay = 0.5F, .level = 1.0F}};

				default :
					return standardRecipe(note);
			}
		}

		/** @brief Returns what a drum is made of, nothing for a note without one. */
		[[nodiscard]]
		Recipe
		recipeOf (uint8_t note, DrumSynthesizer::Kit kit) noexcept
		{
			switch ( kit )
			{
				case DrumSynthesizer::Kit::Standard :
					return standardRecipe(note);

				case DrumSynthesizer::Kit::Room :
					return roomRecipe(note);

				case DrumSynthesizer::Kit::Power :
					return powerRecipe(note);

				case DrumSynthesizer::Kit::Analog :
					return analogRecipe(note);

				case DrumSynthesizer::Kit::Orchestra :
					return orchestraRecipe(note);
			}

			return {};
		}

		/** @brief The frequencies of the metal, in Hz. Inharmonic, near the ones of the TR-808's cymbal: K. J. Werner,
		 * J. S. Abel, J. O. Smith, "The TR-808 Cymbal: a Physically-Informed, Circuit-Bendable, Digital Model", ICMC 2014. */
		constexpr std::array< float, 6 > MetalFrequencies{205.3F, 304.4F, 369.6F, 522.7F, 540.0F, 800.0F};

		/** @brief The time constants after which a sound is inaudible: -60 dB. */
		constexpr float DecaysToSilence{6.9F};

		/**
		 * @brief A state-variable filter, trapezoidal integration: A. Simper (Cytomic), "Linear Trapezoidal Integrated
		 * State Variable Filter With Low Noise Optimisation", 2013.
		 */
		class Filter final
		{
			public:

				/** @brief What a filter is set to. */
				struct Settings
				{
					float frequency{1000.0F}; /* In Hz. */
					float resonance{0.7F};	  /* The Q. */
				};

				Filter (const Settings & settings, float sampleRate) noexcept
					: m_g{Math::tangent(std::numbers::pi_v< float > * std::min(settings.frequency / sampleRate, 0.45F))},
					m_k{1.0F / settings.resonance}
				{

				}

				/** @brief Filters a sample. Returns the high-pass output, or the band-pass one at a gain of 1 in its middle. */
				[[nodiscard]]
				float
				process (float input, bool isHighPass) noexcept
				{
					const float a1 = 1.0F / (1.0F + (m_g * (m_g + m_k)));
					const float v3 = input - m_low;
					const float band = (a1 * m_band) + (m_g * a1 * v3);
					const float low = m_low + (m_g * band);

					m_band = (2.0F * band) - m_band;
					m_low = (2.0F * low) - m_low;

					return isHighPass ? input - (m_k * band) - low : m_k * band;
				}

			private:

				float m_g;
				float m_k;
				float m_band{0.0F};
				float m_low{0.0F};
		};

		/** @brief Returns the level of a decay at a time, 0 without one. */
		[[nodiscard]]
		float
		decayAt (float time, float decay) noexcept
		{
			return decay > 0.0F ? Math::exponential(-time / decay) : 0.0F;
		}

		/** @brief Returns the fraction of a count of cycles, 0 or more. */
		[[nodiscard]]
		float
		phaseOf (double cycles) noexcept
		{
			return static_cast< float >(cycles - static_cast< double >(static_cast< int64_t >(cycles)));
		}

		/**
		 * @brief A square wave, its two edges rounded over a sample each way (polynomial band-limited step) so that little
		 * folds below the Nyquist frequency.
		 */
		struct Square
		{
			float step{0.0F}; /* The phase covered by a sample, in ]0, 0.5[. */

			/** @brief Returns the wave at a phase, in [0, 1). */
			[[nodiscard]]
			float
			at (float phase) const noexcept
			{
				const float half = phase < 0.5F ? phase + 0.5F : phase - 0.5F;

				return (phase < 0.5F ? 1.0F : -1.0F) + this->edge(phase) - this->edge(half);
			}

			/** @brief Returns the correction of a rising edge at the phase 0. */
			[[nodiscard]]
			float
			edge (float phase) const noexcept
			{
				if ( phase < step )
				{
					const float x = phase / step;

					return (2.0F * x) - (x * x) - 1.0F;
				}

				if ( phase > 1.0F - step )
				{
					const float x = (phase - 1.0F) / step;

					return (x * x) + (2.0F * x) + 1.0F;
				}

				return 0.0F;
			}
		};

		/** @brief Adds a tone to a hit. */
		void
		addTone (const Tone & tone, float sampleRate, std::vector< float > & hit) noexcept
		{
			/* NOTE: A tone the sample rate cannot hold is left out, whole. */
			if ( tone.frequency <= 0.0F || tone.frequency * std::max(tone.sweepRatio, 1.0F) >= sampleRate * 0.5F )
			{
				return;
			}

			for ( size_t index = 0; index < hit.size(); ++index )
			{
				const float time = static_cast< float >(index) / sampleRate;

				/* The integral of the frequency: final x (1 + (ratio - 1) x exp(-t / sweep)). */
				const float seconds = time + ((tone.sweepRatio - 1.0F) * tone.sweepTime * (1.0F - Math::exponential(-time / tone.sweepTime)));
				const float phase = phaseOf(static_cast< double >(tone.frequency) * static_cast< double >(seconds));
				const float wave = tone.isSquare ? Square{tone.frequency / sampleRate}.at(phase) : Math::sine(2.0F * std::numbers::pi_v< float > * phase);

				hit[index] += tone.level * decayAt(time, tone.decay) * wave;
			}
		}

		/** @brief The envelope of a noise or a metal, its bursts included. */
		struct Envelope
		{
			float attack{0.0F};
			float decay{0.0F};
			Bursts bursts{};

			/** @brief Returns the level at a time, in seconds. */
			[[nodiscard]]
			float
			at (float time) const noexcept
			{
				const auto last = static_cast< float >(bursts.count - 1);
				const float strike = bursts.spacing > 0.0F ? std::min(std::floor(time / bursts.spacing), last) : 0.0F;
				/* NOTE: Never negative: the rounding of a strike's time gave an infinite level. */
				const float local = std::max(time - (strike * bursts.spacing), 0.0F);

				/* NOTE: The first test says nothing new, but MSVC's optimizer sees a division by 0 without it (C4723). */
				if ( attack > 0.0F && local < attack )
				{
					return local / attack;
				}

				return decayAt(local - attack, strike < last ? bursts.decay : decay);
			}
		};

		/** @brief Adds the noise of a drum to a hit. */
		void
		addNoise (uint8_t note, const Recipe & recipe, float sampleRate, std::vector< float > & hit) noexcept
		{
			const auto & noise = recipe.noise;

			if ( noise.frequency <= 0.0F )
			{
				return;
			}

			const Envelope envelope{.attack = noise.attack, .decay = noise.decay, .bursts = recipe.bursts};
			std::mt19937 generator{note};
			Filter filter{{.frequency = noise.frequency, .resonance = noise.resonance}, sampleRate};

			for ( size_t index = 0; index < hit.size(); ++index )
			{
				const float white = PortableRandom::uniformReal(generator, -1.0F, 1.0F);

				hit[index] += noise.level * envelope.at(static_cast< float >(index) / sampleRate) * filter.process(white, noise.isHighPass);
			}
		}

		/** @brief Adds the room around a drum to a hit. */
		void
		addAmbience (uint8_t note, const Ambience & ambience, float sampleRate, std::vector< float > & hit) noexcept
		{
			if ( ambience.frequency <= 0.0F )
			{
				return;
			}

			/* Another noise than the one of the drum. */
			std::mt19937 generator{note + 128U};
			Filter filter{{.frequency = ambience.frequency, .resonance = 0.6F}, sampleRate};

			for ( size_t index = 0; index < hit.size(); ++index )
			{
				const float time = static_cast< float >(index) / sampleRate;
				const float envelope = time < ambience.hold ? 1.0F : decayAt(time - ambience.hold, ambience.decay);

				hit[index] += ambience.level * envelope * filter.process(PortableRandom::uniformReal(generator, -1.0F, 1.0F), false);
			}
		}

		/** @brief Adds the metal of a drum to a hit. */
		void
		addMetal (const Recipe & recipe, float sampleRate, std::vector< float > & hit) noexcept
		{
			const auto & metal = recipe.metal;

			if ( metal.frequency <= 0.0F )
			{
				return;
			}

			const Envelope envelope{.attack = 0.0F, .decay = metal.decay, .bursts = recipe.bursts};
			Filter filter{{.frequency = metal.frequency, .resonance = 0.7F}, sampleRate};

			for ( size_t index = 0; index < hit.size(); ++index )
			{
				float squares = 0.0F;

				for ( const float frequency : MetalFrequencies )
				{
					squares += Square{std::min(frequency / sampleRate, 0.49F)}.at(phaseOf(static_cast< double >(index) * static_cast< double >(frequency / sampleRate)));
				}

				hit[index] += metal.level * envelope.at(static_cast< float >(index) / sampleRate) * filter.process(squares, true);
			}
		}

		/** @brief Returns the time a hit takes to become inaudible, in seconds. */
		[[nodiscard]]
		float
		secondsOf (const Recipe & recipe) noexcept
		{
			const float bursts = static_cast< float >(recipe.bursts.count - 1) * recipe.bursts.spacing;
			const float struck = bursts + recipe.noise.attack + (DecaysToSilence * std::max(recipe.noise.decay, recipe.metal.decay));

			float seconds = std::max(struck, recipe.ambience.hold + (DecaysToSilence * recipe.ambience.decay));

			for ( const auto & tone : recipe.tones )
			{
				seconds = std::max(seconds, DecaysToSilence * tone.decay);
			}

			return std::min(seconds, DrumSynthesizer::MaxSeconds);
		}
	}

	DrumSynthesizer::Kit
	DrumSynthesizer::kitOf (uint8_t program) noexcept
	{
		switch ( program / 8U )
		{
			case 1U :
				return Kit::Room;

			case 2U :
				return Kit::Power;

			case 3U :
				return Kit::Analog;

			case 6U :
				return Kit::Orchestra;

			default :
				return Kit::Standard;
		}
	}

	std::vector< float >
	DrumSynthesizer::render (uint8_t note, uint32_t sampleRate, Kit kit) noexcept
	{
		if ( note < FirstNote || note > LastNote || sampleRate == 0 )
		{
			return {};
		}

		const auto recipe = recipeOf(note, kit);
		const auto rate = static_cast< float >(sampleRate);
		std::vector< float > hit(static_cast< size_t >(secondsOf(recipe) * rate), 0.0F);

		for ( const auto & tone : recipe.tones )
		{
			addTone(tone, rate, hit);
		}

		addNoise(note, recipe, rate, hit);
		addMetal(recipe, rate, hit);
		addAmbience(note, recipe.ambience, rate, hit);

		if ( recipe.drive > 0.0F )
		{
			for ( auto & sample : hit )
			{
				sample = Math::hyperbolicTangent(sample * recipe.drive);
			}
		}

		float peak = 0.0F;

		for ( const float sample : hit )
		{
			peak = std::max(peak, std::abs(sample));
		}

		if ( peak <= 0.0F )
		{
			return {};
		}

		for ( auto & sample : hit )
		{
			sample = sample / peak * recipe.level;
		}

		return hit;
	}

	uint8_t
	DrumSynthesizer::voiceOf (uint8_t note, Kit kit) noexcept
	{
		if ( kit == Kit::Orchestra )
		{
			/* The hi-hats: closed, pedal, open. */
			if ( note == 28 || note == 29 )
			{
				return 27;
			}

			if ( note >= FirstTimpani && note <= LastTimpani )
			{
				return note;
			}
		}

		switch ( note )
		{
			/* The hi-hats. */
			case 44 :
			case 46 :
				return 42;

			/* The whistles, the guiros, the cuicas, the triangles. */
			case 72 :
			case 74 :
			case 79 :
			case 81 :
				return note - 1;

			default :
				return note;
		}
	}
}
