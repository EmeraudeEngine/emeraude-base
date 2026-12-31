/*
 * src/WaveFactory/InstrumentSynthesizer.cpp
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

#include "InstrumentSynthesizer.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <span>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Synthesizer.hpp"

namespace EmEn::Base::WaveFactory
{
	namespace
	{
		/* NOTE: Every decay and every release is the time constant of an exponential, in seconds: -8.7 dB each. */

		/** @brief The level of a note. */
		struct Shape
		{
			float attack{0.002F}; /* In seconds, a straight line. */
			float decay{1.0F};
			float sustain{1.0F}; /* 0: the instrument dies away by itself. */
			float release{0.05F};
		};

		/** @brief A sine whose phase is moved by another one: J. M. Chowning, "The Synthesis of Complex Audio Spectra by
		 * Means of Frequency Modulation", JAES 21(7), 1973. */
		struct Pair
		{
			float carrier{1.0F};	  /* The frequency of the sine heard, against the note. */
			float modulator{1.0F};	  /* The frequency of the other one, against the note. */
			float index{0.0F};		  /* How far it moves the phase when the note starts, in radians: the brightness. */
			float indexDecay{0.0F};	  /* 0: none, it stays. */
			float indexSustain{1.0F}; /* The part of the index that stays. */
			float level{0.0F};		  /* 0: no pair. */
			float decay{0.0F};		  /* Of its own level, beside the shape. 0: none. */
			float feedback{0.0F};	  /* How far the modulator moves its own phase, in cycles. */
		};

		/** @brief Two oscillators and a noise, before the filter. */
		struct Oscillators
		{
			float saw{0.0F};
			float pulse{0.0F};
			float width{0.5F};		/* Of the pulse, in ]0, 1[. */
			float widthSweep{0.0F}; /* How far it moves, each way. */
			float detune{0.0F};		/* Between the two oscillators, in cents. 0: a single one. */
			float sub{0.0F};		/* A sine an octave below. */
			float noise{0.0F};
			float noiseDecay{0.0F}; /* 0: none, it follows the shape. */
		};

		/** @brief The low-pass filter of the oscillators, 12 dB per octave. */
		struct Filter
		{
			float frequency{20000.0F}; /* In Hz, for a C4. It follows the note by half. */
			float resonance{0.7F};	   /* The Q. */
			float sweep{0.0F};		   /* How far its envelope opens it, in octaves. */
			float attack{0.0F};		   /* In seconds. */
			float decay{0.3F};
			float sustain{0.0F}; /* The part of the sweep that stays. */
		};

		/** @brief What moves the note. */
		struct Motion
		{
			float rate{5.5F};	 /* Of the vibrato and the tremolo, in Hz. */
			float vibrato{0.0F}; /* In cents, each way. */
			float delay{0.0F};	 /* Before the vibrato, in seconds. It then grows during as long. */
			float tremolo{0.0F}; /* From 0 to 1. */
			float bend{0.0F};	 /* How far from its pitch the note starts, in semitones. */
			float bendTime{0.05F};
		};

		/** @brief What an instrument is made of. */
		struct Recipe
		{
			float level{0.0F};
			Shape shape{};
			std::array< Pair, 2 > pairs{};
			Oscillators oscillators{};
			Filter filter{};
			Motion motion{};
		};

		constexpr size_t InstrumentCount{128};

		/* NOTE: The levels are fitted, all the others chosen (docs/subsystems/wavefactory/04-technical-details.md). */
		constexpr std::array< Recipe, InstrumentCount > Recipes{{
			/* 0: Acoustic grand piano. */
			{.level = 0.32F, .shape = {.attack = 0.002F, .decay = 1.1F, .sustain = 0.0F, .release = 0.09F}, .pairs = {{{.carrier = 1.0F, .index = 1.5F, .indexDecay = 0.35F, .indexSustain = 0.3F, .level = 1.0F}, {.carrier = 1.001F, .modulator = 3.0F, .index = 0.9F, .indexDecay = 0.07F, .indexSustain = 0.05F, .level = 0.45F, .decay = 0.5F}}}},
			/* 1: Bright acoustic piano. */
			{.level = 0.27F, .shape = {.attack = 0.002F, .decay = 1.0F, .sustain = 0.0F, .release = 0.09F}, .pairs = {{{.carrier = 1.0F, .index = 2.1F, .indexDecay = 0.4F, .indexSustain = 0.35F, .level = 1.0F}, {.carrier = 1.001F, .modulator = 3.0F, .index = 1.4F, .indexDecay = 0.1F, .indexSustain = 0.1F, .level = 0.5F, .decay = 0.5F}}}},
			/* 2: Electric grand piano. */
			{.level = 0.38F, .shape = {.attack = 0.002F, .decay = 1.0F, .sustain = 0.0F, .release = 0.09F}, .pairs = {{{.carrier = 1.0F, .index = 1.7F, .indexDecay = 0.5F, .indexSustain = 0.4F, .level = 1.0F}, {.carrier = 1.004F, .modulator = 2.0F, .index = 1.0F, .indexDecay = 0.2F, .indexSustain = 0.2F, .level = 0.6F, .decay = 0.8F}}}},
			/* 3: Honky-tonk piano. */
			{.level = 0.37F, .shape = {.attack = 0.002F, .decay = 0.9F, .sustain = 0.0F, .release = 0.08F}, .pairs = {{{.carrier = 1.0F, .index = 1.8F, .indexDecay = 0.35F, .indexSustain = 0.3F, .level = 1.0F}, {.carrier = 1.009F, .index = 1.8F, .indexDecay = 0.3F, .indexSustain = 0.3F, .level = 0.9F}}}},
			/* 4: Electric piano 1. */
			{.level = 0.43F, .shape = {.attack = 0.002F, .decay = 1.3F, .sustain = 0.0F, .release = 0.1F}, .pairs = {{{.carrier = 1.0F, .index = 1.0F, .indexDecay = 0.5F, .indexSustain = 0.4F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 14.0F, .index = 0.55F, .indexDecay = 0.12F, .indexSustain = 0.05F, .level = 0.5F, .decay = 0.6F}}}},
			/* 5: Electric piano 2. */
			{.level = 0.32F, .shape = {.attack = 0.002F, .decay = 1.2F, .sustain = 0.0F, .release = 0.1F}, .pairs = {{{.carrier = 1.0F, .index = 1.5F, .indexDecay = 0.4F, .indexSustain = 0.35F, .level = 1.0F}, {.carrier = 1.003F, .modulator = 7.0F, .index = 0.7F, .indexDecay = 0.15F, .indexSustain = 0.1F, .level = 0.6F, .decay = 0.9F}}}},
			/* 6: Harpsichord. */
			{.level = 0.22F, .shape = {.attack = 0.001F, .decay = 0.8F, .sustain = 0.0F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.0F, .index = 1.9F, .indexDecay = 0.6F, .indexSustain = 0.5F, .level = 1.0F}, {.carrier = 2.0F, .modulator = 5.0F, .index = 1.5F, .indexDecay = 0.3F, .indexSustain = 0.3F, .level = 0.4F, .decay = 0.4F}}}},
			/* 7: Clavinet. */
			{.level = 0.33F, .shape = {.attack = 0.001F, .decay = 0.6F, .sustain = 0.0F, .release = 0.03F}, .oscillators = {.pulse = 1.0F, .width = 0.18F}, .filter = {.frequency = 1400.0F, .resonance = 2.5F, .sweep = 2.2F, .decay = 0.22F, .sustain = 0.1F}},
			/* 8: Celesta. */
			{.level = 0.47F, .shape = {.attack = 0.001F, .decay = 0.6F, .sustain = 0.0F, .release = 0.35F}, .pairs = {{{.carrier = 1.0F, .modulator = 4.0F, .index = 0.6F, .indexDecay = 0.08F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 4.0F, .index = 0.2F, .indexDecay = 0.1F, .indexSustain = 0.0F, .level = 0.18F, .decay = 0.15F}}}},
			/* 9: Glockenspiel. */
			{.level = 0.48F, .shape = {.attack = 0.001F, .decay = 0.7F, .sustain = 0.0F, .release = 0.5F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.53F, .index = 0.9F, .indexDecay = 0.12F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 2.76F, .index = 0.3F, .indexDecay = 0.1F, .indexSustain = 0.0F, .level = 0.3F, .decay = 0.2F}}}},
			/* 10: Music box. */
			{.level = 0.45F, .shape = {.attack = 0.001F, .decay = 0.55F, .sustain = 0.0F, .release = 0.4F}, .pairs = {{{.carrier = 1.0F, .modulator = 7.0F, .index = 0.5F, .indexDecay = 0.06F, .indexSustain = 0.05F, .level = 1.0F}, {.carrier = 3.0F, .index = 0.3F, .indexDecay = 0.1F, .indexSustain = 0.0F, .level = 0.25F, .decay = 0.15F}}}},
			/* 11: Vibraphone. */
			{.level = 0.58F, .shape = {.attack = 0.002F, .decay = 1.5F, .sustain = 0.0F, .release = 0.5F}, .pairs = {{{.carrier = 1.0F, .modulator = 4.0F, .index = 0.5F, .indexDecay = 0.1F, .indexSustain = 0.08F, .level = 1.0F}}}, .motion = {.tremolo = 0.35F}},
			/* 12: Marimba. */
			{.level = 0.57F, .shape = {.attack = 0.001F, .decay = 0.22F, .sustain = 0.0F, .release = 0.12F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.93F, .index = 0.8F, .indexDecay = 0.025F, .indexSustain = 0.05F, .level = 1.0F}, {.carrier = 3.93F, .index = 0.2F, .indexDecay = 0.1F, .indexSustain = 0.0F, .level = 0.2F, .decay = 0.05F}}}},
			/* 13: Xylophone. */
			{.level = 0.41F, .shape = {.attack = 0.001F, .decay = 0.13F, .sustain = 0.0F, .release = 0.1F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.0F, .index = 1.3F, .indexDecay = 0.03F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 3.0F, .index = 0.4F, .indexDecay = 0.05F, .indexSustain = 0.0F, .level = 0.35F, .decay = 0.05F}}}},
			/* 14: Tubular bells. */
			{.level = 0.46F, .shape = {.attack = 0.001F, .decay = 1.9F, .sustain = 0.0F, .release = 0.9F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.4F, .index = 1.7F, .indexDecay = 1.2F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 2.76F, .modulator = 2.1F, .index = 0.9F, .indexDecay = 0.5F, .indexSustain = 0.1F, .level = 0.35F, .decay = 0.7F}}}},
			/* 15: Dulcimer. */
			{.level = 0.34F, .shape = {.attack = 0.001F, .decay = 0.6F, .sustain = 0.0F, .release = 0.2F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.6F, .indexDecay = 0.15F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 1.004F, .modulator = 3.0F, .index = 1.4F, .indexDecay = 0.12F, .indexSustain = 0.15F, .level = 0.8F}}}},
			/* 16: Drawbar organ. */
			{.level = 0.15F, .shape = {.attack = 0.004F, .decay = 1.0F, .sustain = 1.0F, .release = 0.02F}, .pairs = {{{.carrier = 0.5F, .index = 0.9F, .level = 0.8F}, {.carrier = 1.0F, .modulator = 2.0F, .index = 1.0F, .level = 1.0F}}}, .motion = {.rate = 6.0F, .vibrato = 4.0F}},
			/* 17: Percussive organ. */
			{.level = 0.24F, .shape = {.attack = 0.003F, .decay = 1.0F, .sustain = 1.0F, .release = 0.02F}, .pairs = {{{.carrier = 0.5F, .index = 0.8F, .level = 0.7F}, {.carrier = 1.0F, .modulator = 2.0F, .index = 2.2F, .indexDecay = 0.12F, .indexSustain = 0.35F, .level = 1.0F}}}},
			/* 18: Rock organ. */
			{.level = 0.3F, .shape = {.attack = 0.004F, .decay = 1.0F, .sustain = 1.0F, .release = 0.025F}, .pairs = {{{.carrier = 0.5F, .index = 1.4F, .level = 0.9F}, {.carrier = 1.0F, .modulator = 2.0F, .index = 1.8F, .level = 1.0F, .feedback = 0.06F}}}, .motion = {.rate = 6.6F, .vibrato = 10.0F, .tremolo = 0.18F}},
			/* 19: Church organ. */
			{.level = 0.36F, .shape = {.attack = 0.035F, .decay = 1.0F, .sustain = 1.0F, .release = 0.16F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.9F, .level = 1.0F}, {.carrier = 2.003F, .modulator = 2.0F, .index = 1.1F, .level = 0.7F}}}},
			/* 20: Reed organ. */
			{.level = 0.42F, .shape = {.attack = 0.03F, .decay = 1.0F, .sustain = 1.0F, .release = 0.05F}, .oscillators = {.pulse = 1.0F, .width = 0.3F, .detune = 5.0F}, .filter = {.frequency = 2200.0F}},
			/* 21: Accordion. */
			{.level = 1.06F, .shape = {.attack = 0.03F, .decay = 1.0F, .sustain = 1.0F, .release = 0.04F}, .oscillators = {.saw = 0.5F, .pulse = 0.6F, .width = 0.3F, .detune = 14.0F}, .filter = {.frequency = 3000.0F}},
			/* 22: Harmonica. */
			{.level = 0.38F, .shape = {.attack = 0.03F, .decay = 1.0F, .sustain = 1.0F, .release = 0.04F}, .oscillators = {.pulse = 1.0F, .width = 0.35F, .noise = 0.03F}, .filter = {.frequency = 2400.0F, .resonance = 1.2F}, .motion = {.vibrato = 9.0F, .delay = 0.2F, .tremolo = 0.12F}},
			/* 23: Tango accordion. */
			{.level = 1.47F, .shape = {.attack = 0.025F, .decay = 1.0F, .sustain = 1.0F, .release = 0.04F}, .oscillators = {.saw = 0.7F, .pulse = 0.4F, .width = 0.25F, .detune = 9.0F}, .filter = {.frequency = 3600.0F}},
			/* 24: Nylon guitar. */
			{.level = 0.43F, .shape = {.attack = 0.002F, .decay = 0.55F, .sustain = 0.0F, .release = 0.07F}, .pairs = {{{.carrier = 1.0F, .index = 1.4F, .indexDecay = 0.12F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 3.0F, .index = 1.0F, .indexDecay = 0.04F, .indexSustain = 0.05F, .level = 0.35F, .decay = 0.25F}}}},
			/* 25: Steel guitar. */
			{.level = 0.26F, .shape = {.attack = 0.001F, .decay = 0.75F, .sustain = 0.0F, .release = 0.07F}, .pairs = {{{.carrier = 1.0F, .index = 1.9F, .indexDecay = 0.2F, .indexSustain = 0.25F, .level = 1.0F}, {.carrier = 1.003F, .modulator = 3.0F, .index = 1.5F, .indexDecay = 0.12F, .indexSustain = 0.1F, .level = 0.45F, .decay = 0.45F}}}},
			/* 26: Jazz guitar. */
			{.level = 0.57F, .shape = {.attack = 0.002F, .decay = 0.75F, .sustain = 0.0F, .release = 0.06F}, .pairs = {{{.carrier = 1.0F, .index = 1.1F, .indexDecay = 0.12F, .indexSustain = 0.25F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 2.0F, .index = 0.8F, .indexDecay = 0.05F, .indexSustain = 0.1F, .level = 0.3F, .decay = 0.3F}}}},
			/* 27: Clean guitar. */
			{.level = 0.33F, .shape = {.attack = 0.001F, .decay = 0.9F, .sustain = 0.0F, .release = 0.06F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.3F, .indexDecay = 0.2F, .indexSustain = 0.25F, .level = 1.0F}, {.carrier = 1.005F, .index = 1.3F, .indexDecay = 0.3F, .indexSustain = 0.3F, .level = 0.7F}}}},
			/* 28: Muted guitar. */
			{.level = 0.52F, .shape = {.attack = 0.001F, .decay = 0.07F, .sustain = 0.0F, .release = 0.03F}, .pairs = {{{.carrier = 1.0F, .index = 2.2F, .indexDecay = 0.04F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 3.0F, .index = 1.2F, .indexDecay = 0.02F, .indexSustain = 0.0F, .level = 0.4F, .decay = 0.04F}}}},
			/* 29: Overdriven guitar. */
			{.level = 0.55F, .shape = {.attack = 0.003F, .decay = 1.6F, .sustain = 0.55F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .index = 1.8F, .indexDecay = 1.0F, .indexSustain = 0.7F, .level = 0.7F, .feedback = 0.1F}}}, .oscillators = {.saw = 0.7F, .detune = 6.0F}, .filter = {.frequency = 2600.0F, .resonance = 1.2F, .sweep = 0.8F, .decay = 0.3F, .sustain = 0.2F}, .motion = {.vibrato = 7.0F, .delay = 0.4F}},
			/* 30: Distortion guitar. */
			{.level = 0.84F, .shape = {.attack = 0.003F, .decay = 2.0F, .sustain = 0.7F, .release = 0.05F}, .pairs = {{{.carrier = 0.5F, .index = 2.6F, .level = 0.6F, .feedback = 0.12F}}}, .oscillators = {.saw = 0.8F, .pulse = 0.4F, .detune = 9.0F}, .filter = {.frequency = 3200.0F, .resonance = 1.4F, .sweep = 0.6F, .decay = 0.4F, .sustain = 0.3F}, .motion = {.vibrato = 7.0F, .delay = 0.4F}},
			/* 31: Guitar harmonics. */
			{.level = 0.74F, .shape = {.attack = 0.002F, .decay = 1.0F, .sustain = 0.0F, .release = 0.12F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.5F, .indexDecay = 0.1F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 3.0F, .index = 0.2F, .level = 0.2F, .decay = 0.4F}}}},
			/* 32: Acoustic bass. */
			{.level = 0.32F, .shape = {.attack = 0.004F, .decay = 0.55F, .sustain = 0.0F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .index = 1.3F, .indexDecay = 0.09F, .indexSustain = 0.3F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 3.0F, .index = 0.8F, .indexDecay = 0.03F, .indexSustain = 0.0F, .level = 0.25F, .decay = 0.1F}}}},
			/* 33: Fingered bass. */
			{.level = 0.4F, .shape = {.attack = 0.003F, .decay = 0.8F, .sustain = 0.0F, .release = 0.04F}, .pairs = {{{.carrier = 1.0F, .index = 1.8F, .indexDecay = 0.16F, .indexSustain = 0.4F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 2.0F, .index = 0.8F, .indexDecay = 0.06F, .indexSustain = 0.1F, .level = 0.3F, .decay = 0.3F}}}},
			/* 34: Picked bass. */
			{.level = 0.37F, .shape = {.attack = 0.001F, .decay = 0.8F, .sustain = 0.0F, .release = 0.04F}, .pairs = {{{.carrier = 1.0F, .index = 2.3F, .indexDecay = 0.2F, .indexSustain = 0.45F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 4.0F, .index = 1.5F, .indexDecay = 0.03F, .indexSustain = 0.05F, .level = 0.4F, .decay = 0.25F}}}},
			/* 35: Fretless bass. */
			{.level = 0.76F, .shape = {.attack = 0.015F, .decay = 1.3F, .sustain = 0.35F, .release = 0.06F}, .pairs = {{{.carrier = 1.0F, .index = 1.0F, .indexDecay = 0.3F, .indexSustain = 0.6F, .level = 1.0F}}}, .oscillators = {.saw = 0.5F}, .filter = {.frequency = 700.0F, .resonance = 1.0F, .sweep = 1.2F, .attack = 0.02F, .decay = 0.25F, .sustain = 0.3F}, .motion = {.vibrato = 9.0F, .delay = 0.25F}},
			/* 36: Slap bass 1. */
			{.level = 0.14F, .shape = {.attack = 0.001F, .decay = 0.6F, .sustain = 0.0F, .release = 0.03F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 2.6F, .indexDecay = 0.09F, .indexSustain = 0.25F, .level = 1.0F}, {.carrier = 1.0F, .index = 1.6F, .indexDecay = 0.2F, .indexSustain = 0.3F, .level = 0.7F}}}},
			/* 37: Slap bass 2. */
			{.level = 0.13F, .shape = {.attack = 0.001F, .decay = 0.55F, .sustain = 0.0F, .release = 0.03F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.0F, .index = 2.6F, .indexDecay = 0.07F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 1.0F, .index = 2.0F, .indexDecay = 0.2F, .indexSustain = 0.3F, .level = 0.7F}}}},
			/* 38: Synth bass 1. */
			{.level = 0.36F, .shape = {.attack = 0.002F, .decay = 0.6F, .sustain = 0.5F, .release = 0.03F}, .oscillators = {.saw = 1.0F, .sub = 0.5F}, .filter = {.frequency = 650.0F, .resonance = 3.5F, .sweep = 2.8F, .decay = 0.14F, .sustain = 0.1F}},
			/* 39: Synth bass 2. */
			{.level = 0.38F, .shape = {.attack = 0.002F, .decay = 0.8F, .sustain = 0.6F, .release = 0.03F}, .oscillators = {.saw = 0.3F, .pulse = 0.8F, .detune = 8.0F, .sub = 0.4F}, .filter = {.frequency = 500.0F, .resonance = 5.0F, .sweep = 2.6F, .decay = 0.25F, .sustain = 0.15F}},
			/* 40: Violin. */
			{.level = 0.5F, .shape = {.attack = 0.05F, .decay = 0.5F, .sustain = 0.85F, .release = 0.07F}, .oscillators = {.saw = 1.0F, .noise = 0.02F}, .filter = {.frequency = 3600.0F, .resonance = 0.9F, .sweep = 0.6F, .attack = 0.06F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.rate = 5.8F, .vibrato = 13.0F, .delay = 0.2F}},
			/* 41: Viola. */
			{.level = 0.44F, .shape = {.attack = 0.055F, .decay = 0.5F, .sustain = 0.85F, .release = 0.07F}, .oscillators = {.saw = 1.0F, .noise = 0.02F}, .filter = {.frequency = 2700.0F, .resonance = 1.0F, .sweep = 0.6F, .attack = 0.06F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.rate = 5.6F, .vibrato = 12.0F, .delay = 0.2F}},
			/* 42: Cello. */
			{.level = 0.42F, .shape = {.attack = 0.06F, .decay = 0.5F, .sustain = 0.85F, .release = 0.08F}, .oscillators = {.saw = 1.0F, .noise = 0.02F}, .filter = {.frequency = 2200.0F, .resonance = 1.0F, .sweep = 0.6F, .attack = 0.07F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.rate = 5.3F, .vibrato = 11.0F, .delay = 0.22F}},
			/* 43: Contrabass. */
			{.level = 0.47F, .shape = {.attack = 0.06F, .decay = 0.5F, .sustain = 0.85F, .release = 0.08F}, .oscillators = {.saw = 1.0F, .noise = 0.02F}, .filter = {.frequency = 1700.0F, .resonance = 1.0F, .sweep = 0.6F, .attack = 0.07F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.rate = 5.0F, .vibrato = 8.0F, .delay = 0.3F}},
			/* 44: Tremolo strings. */
			{.level = 0.5F, .shape = {.attack = 0.05F, .decay = 0.5F, .sustain = 0.9F, .release = 0.1F}, .oscillators = {.saw = 1.0F, .detune = 13.0F}, .filter = {.frequency = 3000.0F, .resonance = 0.8F}, .motion = {.rate = 7.5F, .tremolo = 0.65F}},
			/* 45: Pizzicato strings. */
			{.level = 0.67F, .shape = {.attack = 0.002F, .decay = 0.13F, .sustain = 0.0F, .release = 0.09F}, .oscillators = {.saw = 1.0F, .detune = 9.0F}, .filter = {.frequency = 1100.0F, .resonance = 1.0F, .sweep = 2.2F, .decay = 0.05F}},
			/* 46: Orchestral harp. */
			{.level = 0.48F, .shape = {.attack = 0.001F, .decay = 0.9F, .sustain = 0.0F, .release = 0.35F}, .pairs = {{{.carrier = 1.0F, .index = 1.1F, .indexDecay = 0.12F, .indexSustain = 0.15F, .level = 1.0F}, {.carrier = 1.0F, .modulator = 2.0F, .index = 0.7F, .indexDecay = 0.05F, .indexSustain = 0.05F, .level = 0.35F, .decay = 0.4F}}}},
			/* 47: Timpani. */
			{.level = 0.32F, .shape = {.attack = 0.001F, .decay = 0.45F, .sustain = 0.0F, .release = 0.3F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.5F, .index = 1.1F, .indexDecay = 0.08F, .indexSustain = 0.15F, .level = 1.0F}}}, .oscillators = {.noise = 0.5F, .noiseDecay = 0.03F}, .filter = {.frequency = 900.0F}, .motion = {.bend = 1.2F, .bendTime = 0.03F}},
			/* 48: String ensemble 1. */
			{.level = 0.33F, .shape = {.attack = 0.07F, .decay = 0.5F, .sustain = 0.9F, .release = 0.14F}, .oscillators = {.saw = 1.0F, .detune = 15.0F}, .filter = {.frequency = 2800.0F, .resonance = 0.8F, .sweep = 0.4F, .attack = 0.1F, .decay = 0.5F, .sustain = 0.6F}, .motion = {.vibrato = 4.0F}},
			/* 49: String ensemble 2. */
			{.level = 0.43F, .shape = {.attack = 0.18F, .decay = 0.5F, .sustain = 0.9F, .release = 0.2F}, .oscillators = {.saw = 1.0F, .detune = 18.0F}, .filter = {.frequency = 2200.0F, .resonance = 0.8F, .sweep = 0.4F, .attack = 0.25F, .decay = 0.6F, .sustain = 0.6F}, .motion = {.vibrato = 4.0F}},
			/* 50: Synth strings 1. */
			{.level = 0.79F, .shape = {.attack = 0.06F, .decay = 0.5F, .sustain = 0.9F, .release = 0.16F}, .oscillators = {.saw = 0.7F, .pulse = 0.6F, .widthSweep = 0.3F, .detune = 20.0F}, .filter = {.frequency = 3300.0F, .resonance = 1.1F, .sweep = 0.5F, .attack = 0.1F, .decay = 0.6F, .sustain = 0.4F}},
			/* 51: Synth strings 2. */
			{.level = 0.47F, .shape = {.attack = 0.15F, .decay = 0.5F, .sustain = 0.9F, .release = 0.22F}, .oscillators = {.pulse = 1.0F, .widthSweep = 0.35F, .detune = 22.0F}, .filter = {.frequency = 2200.0F, .resonance = 1.3F, .sweep = 0.8F, .attack = 0.3F, .decay = 0.8F, .sustain = 0.4F}},
			/* 52: Choir aahs. */
			{.level = 0.71F, .shape = {.attack = 0.08F, .decay = 0.5F, .sustain = 0.95F, .release = 0.14F}, .oscillators = {.saw = 0.8F, .pulse = 0.3F, .width = 0.3F, .detune = 16.0F, .noise = 0.05F}, .filter = {.frequency = 1000.0F, .resonance = 2.4F}, .motion = {.rate = 5.2F, .vibrato = 9.0F, .delay = 0.15F}},
			/* 53: Voice oohs. */
			{.level = 0.37F, .shape = {.attack = 0.08F, .decay = 0.5F, .sustain = 0.95F, .release = 0.13F}, .oscillators = {.saw = 0.8F, .detune = 12.0F, .noise = 0.05F}, .filter = {.frequency = 560.0F, .resonance = 2.0F}, .motion = {.rate = 5.2F, .vibrato = 9.0F, .delay = 0.15F}},
			/* 54: Synth voice. */
			{.level = 0.17F, .shape = {.attack = 0.05F, .decay = 0.5F, .sustain = 0.9F, .release = 0.13F}, .oscillators = {.pulse = 1.0F, .width = 0.35F, .widthSweep = 0.1F, .detune = 12.0F}, .filter = {.frequency = 900.0F, .resonance = 3.0F, .sweep = 0.8F, .attack = 0.1F, .decay = 0.4F, .sustain = 0.4F}, .motion = {.vibrato = 9.0F, .delay = 0.2F}},
			/* 55: Orchestra hit. */
			{.level = 0.68F, .shape = {.attack = 0.002F, .decay = 0.22F, .sustain = 0.0F, .release = 0.13F}, .oscillators = {.saw = 1.0F, .detune = 26.0F, .sub = 0.5F, .noise = 0.35F, .noiseDecay = 0.06F}, .filter = {.frequency = 3500.0F, .resonance = 0.8F, .sweep = 0.8F, .decay = 0.15F}},
			/* 56: Trumpet. */
			{.level = 0.41F, .shape = {.attack = 0.02F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 1.0F}, .filter = {.frequency = 1500.0F, .resonance = 1.0F, .sweep = 1.6F, .attack = 0.045F, .decay = 0.3F, .sustain = 0.65F}, .motion = {.vibrato = 7.0F, .delay = 0.35F}},
			/* 57: Trombone. */
			{.level = 0.52F, .shape = {.attack = 0.03F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 1.0F}, .filter = {.frequency = 1050.0F, .resonance = 1.0F, .sweep = 1.6F, .attack = 0.06F, .decay = 0.3F, .sustain = 0.65F}, .motion = {.vibrato = 6.0F, .delay = 0.4F}},
			/* 58: Tuba. */
			{.level = 0.39F, .shape = {.attack = 0.035F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 1.0F}, .filter = {.frequency = 750.0F, .resonance = 1.0F, .sweep = 1.3F, .attack = 0.06F, .decay = 0.25F, .sustain = 0.6F}},
			/* 59: Muted trumpet. */
			{.level = 0.19F, .shape = {.attack = 0.02F, .decay = 0.4F, .sustain = 0.85F, .release = 0.04F}, .oscillators = {.pulse = 1.0F, .width = 0.12F}, .filter = {.frequency = 2400.0F, .resonance = 2.5F, .sweep = 0.6F, .attack = 0.04F, .decay = 0.2F, .sustain = 0.6F}, .motion = {.vibrato = 7.0F, .delay = 0.35F}},
			/* 60: French horn. */
			{.level = 0.69F, .shape = {.attack = 0.045F, .decay = 0.5F, .sustain = 0.85F, .release = 0.08F}, .oscillators = {.saw = 1.0F, .detune = 4.0F}, .filter = {.frequency = 700.0F, .resonance = 0.9F, .sweep = 1.2F, .attack = 0.08F, .decay = 0.4F, .sustain = 0.6F}},
			/* 61: Brass section. */
			{.level = 0.56F, .shape = {.attack = 0.025F, .decay = 0.4F, .sustain = 0.85F, .release = 0.06F}, .oscillators = {.saw = 1.0F, .detune = 14.0F}, .filter = {.frequency = 1400.0F, .resonance = 1.0F, .sweep = 1.6F, .attack = 0.05F, .decay = 0.3F, .sustain = 0.6F}},
			/* 62: Synth brass 1. */
			{.level = 0.47F, .shape = {.attack = 0.01F, .decay = 0.5F, .sustain = 0.8F, .release = 0.08F}, .oscillators = {.saw = 1.0F, .detune = 17.0F}, .filter = {.frequency = 900.0F, .resonance = 1.8F, .sweep = 2.4F, .attack = 0.03F, .decay = 0.35F, .sustain = 0.45F}},
			/* 63: Synth brass 2. */
			{.level = 0.66F, .shape = {.attack = 0.03F, .decay = 0.6F, .sustain = 0.8F, .release = 0.12F}, .oscillators = {.saw = 0.8F, .pulse = 0.4F, .widthSweep = 0.2F, .detune = 14.0F}, .filter = {.frequency = 750.0F, .resonance = 1.4F, .sweep = 2.1F, .attack = 0.09F, .decay = 0.5F, .sustain = 0.45F}},
			/* 64: Soprano sax. */
			{.level = 0.77F, .shape = {.attack = 0.02F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 0.6F, .pulse = 0.5F, .width = 0.3F, .noise = 0.05F}, .filter = {.frequency = 2600.0F, .resonance = 1.5F, .sweep = 0.6F, .attack = 0.04F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.vibrato = 10.0F, .delay = 0.25F}},
			/* 65: Alto sax. */
			{.level = 1.01F, .shape = {.attack = 0.02F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 0.7F, .pulse = 0.4F, .width = 0.3F, .noise = 0.06F}, .filter = {.frequency = 1900.0F, .resonance = 1.6F, .sweep = 0.8F, .attack = 0.04F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.vibrato = 10.0F, .delay = 0.25F}},
			/* 66: Tenor sax. */
			{.level = 0.76F, .shape = {.attack = 0.022F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 0.8F, .pulse = 0.4F, .width = 0.3F, .noise = 0.07F}, .filter = {.frequency = 1500.0F, .resonance = 1.6F, .sweep = 0.9F, .attack = 0.04F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.vibrato = 9.0F, .delay = 0.28F}},
			/* 67: Baritone sax. */
			{.level = 0.63F, .shape = {.attack = 0.024F, .decay = 0.4F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 0.9F, .pulse = 0.4F, .width = 0.25F, .noise = 0.07F}, .filter = {.frequency = 1250.0F, .resonance = 1.6F, .sweep = 1.0F, .attack = 0.04F, .decay = 0.25F, .sustain = 0.5F}, .motion = {.vibrato = 7.0F, .delay = 0.3F}},
			/* 68: Oboe. */
			{.level = 0.32F, .shape = {.attack = 0.025F, .decay = 0.4F, .sustain = 0.9F, .release = 0.04F}, .oscillators = {.pulse = 1.0F, .width = 0.2F}, .filter = {.frequency = 3000.0F, .resonance = 1.8F}, .motion = {.vibrato = 9.0F, .delay = 0.25F}},
			/* 69: English horn. */
			{.level = 0.31F, .shape = {.attack = 0.03F, .decay = 0.4F, .sustain = 0.9F, .release = 0.05F}, .oscillators = {.pulse = 1.0F, .width = 0.22F}, .filter = {.frequency = 1900.0F, .resonance = 1.9F}, .motion = {.vibrato = 9.0F, .delay = 0.25F}},
			/* 70: Bassoon. */
			{.level = 0.24F, .shape = {.attack = 0.03F, .decay = 0.4F, .sustain = 0.9F, .release = 0.05F}, .oscillators = {.pulse = 1.0F, .width = 0.25F}, .filter = {.frequency = 1100.0F, .resonance = 1.8F}, .motion = {.vibrato = 6.0F, .delay = 0.3F}},
			/* 71: Clarinet. */
			{.level = 0.53F, .shape = {.attack = 0.025F, .decay = 0.4F, .sustain = 0.95F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.4F, .indexDecay = 0.3F, .indexSustain = 0.85F, .level = 1.0F}}}, .oscillators = {.noise = 0.02F}, .filter = {.frequency = 2500.0F}, .motion = {.vibrato = 3.0F, .delay = 0.4F}},
			/* 72: Piccolo. */
			{.level = 0.59F, .shape = {.attack = 0.025F, .decay = 0.4F, .sustain = 0.95F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .index = 0.35F, .indexDecay = 0.05F, .indexSustain = 0.7F, .level = 1.0F}}}, .oscillators = {.noise = 0.12F, .noiseDecay = 0.4F}, .filter = {.frequency = 5000.0F}, .motion = {.vibrato = 9.0F, .delay = 0.2F, .tremolo = 0.1F}},
			/* 73: Flute. */
			{.level = 0.61F, .shape = {.attack = 0.035F, .decay = 0.4F, .sustain = 0.95F, .release = 0.06F}, .pairs = {{{.carrier = 1.0F, .index = 0.45F, .indexDecay = 0.05F, .indexSustain = 0.8F, .level = 1.0F}, {.carrier = 2.0F, .index = 0.3F, .level = 0.12F}}}, .oscillators = {.noise = 0.14F, .noiseDecay = 0.4F}, .filter = {.frequency = 3200.0F}, .motion = {.rate = 5.2F, .vibrato = 8.0F, .delay = 0.2F, .tremolo = 0.14F}},
			/* 74: Recorder. */
			{.level = 0.45F, .shape = {.attack = 0.02F, .decay = 0.4F, .sustain = 0.95F, .release = 0.04F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.4F, .level = 1.0F}}}, .oscillators = {.noise = 0.08F, .noiseDecay = 0.1F}, .filter = {.frequency = 3500.0F}, .motion = {.vibrato = 5.0F, .delay = 0.3F}},
			/* 75: Pan flute. */
			{.level = 0.53F, .shape = {.attack = 0.03F, .decay = 0.5F, .sustain = 0.8F, .release = 0.09F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.35F, .indexDecay = 0.05F, .indexSustain = 0.6F, .level = 1.0F}}}, .oscillators = {.noise = 0.5F, .noiseDecay = 0.12F}, .filter = {.frequency = 1800.0F, .resonance = 2.0F}, .motion = {.vibrato = 8.0F, .delay = 0.3F}},
			/* 76: Blown bottle. */
			{.level = 0.54F, .shape = {.attack = 0.045F, .decay = 0.5F, .sustain = 0.85F, .release = 0.1F}, .pairs = {{{.carrier = 1.0F, .index = 0.15F, .level = 1.0F}}}, .oscillators = {.noise = 0.4F}, .filter = {.frequency = 700.0F, .resonance = 3.0F}},
			/* 77: Shakuhachi. */
			{.level = 0.5F, .shape = {.attack = 0.04F, .decay = 0.5F, .sustain = 0.85F, .release = 0.08F}, .pairs = {{{.carrier = 1.0F, .index = 0.6F, .indexDecay = 0.1F, .indexSustain = 0.7F, .level = 1.0F}}}, .oscillators = {.noise = 0.5F, .noiseDecay = 0.2F}, .filter = {.frequency = 1800.0F, .resonance = 1.8F}, .motion = {.rate = 5.0F, .vibrato = 18.0F, .delay = 0.3F, .bend = -0.9F}},
			/* 78: Whistle. */
			{.level = 0.64F, .shape = {.attack = 0.03F, .decay = 0.4F, .sustain = 0.95F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .index = 0.05F, .level = 1.0F}}}, .oscillators = {.noise = 0.04F}, .filter = {.frequency = 3500.0F, .resonance = 2.0F}, .motion = {.vibrato = 16.0F, .delay = 0.15F}},
			/* 79: Ocarina. */
			{.level = 0.5F, .shape = {.attack = 0.03F, .decay = 0.4F, .sustain = 0.95F, .release = 0.06F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.15F, .level = 1.0F}}}, .oscillators = {.noise = 0.05F}, .filter = {.frequency = 1800.0F}, .motion = {.vibrato = 8.0F, .delay = 0.25F}},
			/* 80: Lead 1 (square). */
			{.level = 0.43F, .shape = {.attack = 0.003F, .decay = 0.4F, .sustain = 0.9F, .release = 0.04F}, .oscillators = {.pulse = 1.0F, .detune = 4.0F}, .filter = {.frequency = 5000.0F, .resonance = 0.9F}, .motion = {.vibrato = 8.0F, .delay = 0.25F}},
			/* 81: Lead 2 (sawtooth). */
			{.level = 0.69F, .shape = {.attack = 0.003F, .decay = 0.4F, .sustain = 0.9F, .release = 0.04F}, .oscillators = {.saw = 1.0F, .detune = 11.0F}, .filter = {.frequency = 5000.0F, .resonance = 1.1F, .sweep = 0.6F, .decay = 0.3F, .sustain = 0.3F}, .motion = {.vibrato = 8.0F, .delay = 0.25F}},
			/* 82: Lead 3 (calliope). */
			{.level = 0.34F, .shape = {.attack = 0.02F, .decay = 0.4F, .sustain = 0.9F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.5F, .level = 1.0F}, {.carrier = 2.0F, .index = 0.4F, .level = 0.4F}}}, .oscillators = {.noise = 0.15F, .noiseDecay = 0.1F}, .filter = {.frequency = 3000.0F}},
			/* 83: Lead 4 (chiff). */
			{.level = 0.34F, .shape = {.attack = 0.004F, .decay = 0.4F, .sustain = 0.85F, .release = 0.06F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.2F, .indexDecay = 0.08F, .indexSustain = 0.4F, .level = 1.0F}}}, .oscillators = {.noise = 0.8F, .noiseDecay = 0.03F}, .filter = {.frequency = 3500.0F, .resonance = 1.5F}},
			/* 84: Lead 5 (charang). */
			{.level = 0.68F, .shape = {.attack = 0.002F, .decay = 0.8F, .sustain = 0.7F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .index = 2.2F, .indexDecay = 0.5F, .indexSustain = 0.6F, .level = 0.6F, .feedback = 0.12F}}}, .oscillators = {.saw = 0.7F, .detune = 8.0F}, .filter = {.frequency = 3000.0F, .resonance = 2.0F, .sweep = 1.2F, .decay = 0.25F, .sustain = 0.2F}},
			/* 85: Lead 6 (voice). */
			{.level = 0.59F, .shape = {.attack = 0.04F, .decay = 0.4F, .sustain = 0.9F, .release = 0.09F}, .oscillators = {.saw = 0.8F, .pulse = 0.3F, .detune = 10.0F}, .filter = {.frequency = 1100.0F, .resonance = 3.0F}, .motion = {.vibrato = 11.0F, .delay = 0.15F}},
			/* 86: Lead 7 (fifths). */
			{.level = 0.26F, .shape = {.attack = 0.003F, .decay = 0.6F, .sustain = 0.8F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .index = 1.9F, .indexDecay = 0.4F, .indexSustain = 0.7F, .level = 1.0F}, {.carrier = 1.498F, .modulator = 1.498F, .index = 1.9F, .indexDecay = 0.4F, .indexSustain = 0.7F, .level = 0.75F}}}},
			/* 87: Lead 8 (bass and lead). */
			{.level = 0.84F, .shape = {.attack = 0.002F, .decay = 0.6F, .sustain = 0.75F, .release = 0.05F}, .oscillators = {.saw = 1.0F, .pulse = 0.4F, .detune = 9.0F, .sub = 0.6F}, .filter = {.frequency = 1500.0F, .resonance = 2.4F, .sweep = 1.8F, .decay = 0.25F, .sustain = 0.3F}},
			/* 88: Pad 1 (new age). */
			{.level = 0.69F, .shape = {.attack = 0.02F, .decay = 1.4F, .sustain = 0.55F, .release = 0.4F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.99F, .index = 0.9F, .indexDecay = 0.35F, .indexSustain = 0.05F, .level = 0.6F, .decay = 0.9F}}}, .oscillators = {.saw = 0.5F, .detune = 15.0F}, .filter = {.frequency = 1600.0F}},
			/* 89: Pad 2 (warm). */
			{.level = 0.36F, .shape = {.attack = 0.2F, .decay = 0.6F, .sustain = 0.95F, .release = 0.35F}, .oscillators = {.saw = 1.0F, .detune = 16.0F, .sub = 0.2F}, .filter = {.frequency = 1000.0F, .resonance = 0.9F, .sweep = 0.5F, .attack = 0.5F, .decay = 1.0F, .sustain = 0.5F}},
			/* 90: Pad 3 (polysynth). */
			{.level = 0.81F, .shape = {.attack = 0.03F, .decay = 0.7F, .sustain = 0.85F, .release = 0.2F}, .oscillators = {.saw = 0.8F, .pulse = 0.6F, .widthSweep = 0.3F, .detune = 16.0F}, .filter = {.frequency = 2600.0F, .resonance = 1.3F, .sweep = 1.0F, .attack = 0.02F, .decay = 0.5F, .sustain = 0.3F}},
			/* 91: Pad 4 (choir). */
			{.level = 0.37F, .shape = {.attack = 0.18F, .decay = 0.6F, .sustain = 0.95F, .release = 0.3F}, .oscillators = {.saw = 0.9F, .detune = 18.0F, .noise = 0.05F}, .filter = {.frequency = 850.0F, .resonance = 2.6F}, .motion = {.rate = 5.0F, .vibrato = 7.0F, .delay = 0.2F}},
			/* 92: Pad 5 (bowed). */
			{.level = 0.31F, .shape = {.attack = 0.25F, .decay = 0.6F, .sustain = 0.95F, .release = 0.4F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 0.8F, .level = 1.0F}, {.carrier = 3.005F, .index = 0.3F, .level = 0.25F}}}, .motion = {.rate = 4.5F, .tremolo = 0.12F}},
			/* 93: Pad 6 (metallic). */
			{.level = 0.37F, .shape = {.attack = 0.03F, .decay = 1.2F, .sustain = 0.6F, .release = 0.4F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.41F, .index = 1.2F, .indexDecay = 0.8F, .indexSustain = 0.4F, .level = 1.0F}, {.carrier = 1.004F, .modulator = 2.76F, .index = 0.9F, .indexDecay = 0.6F, .indexSustain = 0.3F, .level = 0.6F}}}},
			/* 94: Pad 7 (halo). */
			{.level = 0.55F, .shape = {.attack = 0.22F, .decay = 0.6F, .sustain = 0.95F, .release = 0.45F}, .oscillators = {.saw = 0.7F, .pulse = 0.4F, .widthSweep = 0.3F, .detune = 20.0F}, .filter = {.frequency = 900.0F, .resonance = 2.2F, .sweep = 1.4F, .attack = 0.8F, .decay = 1.2F, .sustain = 0.5F}},
			/* 95: Pad 8 (sweep). */
			{.level = 0.25F, .shape = {.attack = 0.2F, .decay = 0.6F, .sustain = 0.95F, .release = 0.4F}, .oscillators = {.saw = 1.0F, .detune = 18.0F}, .filter = {.frequency = 500.0F, .resonance = 3.0F, .sweep = 3.2F, .attack = 1.2F, .decay = 1.5F, .sustain = 0.2F}},
			/* 96: FX 1 (rain). */
			{.level = 0.31F, .shape = {.attack = 0.002F, .decay = 0.9F, .sustain = 0.25F, .release = 0.4F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.5F, .index = 1.6F, .indexDecay = 0.12F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 2.01F, .modulator = 5.2F, .index = 1.1F, .indexDecay = 0.1F, .indexSustain = 0.05F, .level = 0.4F, .decay = 0.4F}}}, .oscillators = {.saw = 0.2F, .detune = 15.0F}, .filter = {.frequency = 1500.0F}},
			/* 97: FX 2 (soundtrack). */
			{.level = 0.53F, .shape = {.attack = 0.25F, .decay = 0.8F, .sustain = 0.9F, .release = 0.45F}, .pairs = {{{.carrier = 1.0F, .index = 1.2F, .indexDecay = 0.8F, .indexSustain = 0.7F, .level = 0.6F}, {.carrier = 1.498F, .modulator = 1.498F, .index = 1.2F, .indexDecay = 0.8F, .indexSustain = 0.7F, .level = 0.45F}}}, .oscillators = {.saw = 0.5F, .detune = 16.0F}, .filter = {.frequency = 1300.0F, .resonance = 1.2F}},
			/* 98: FX 3 (crystal). */
			{.level = 0.31F, .shape = {.attack = 0.001F, .decay = 1.0F, .sustain = 0.0F, .release = 0.6F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.53F, .index = 1.1F, .indexDecay = 0.25F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 2.004F, .modulator = 7.06F, .index = 0.7F, .indexDecay = 0.12F, .indexSustain = 0.05F, .level = 0.4F, .decay = 0.5F}}}},
			/* 99: FX 4 (atmosphere). */
			{.level = 0.56F, .shape = {.attack = 0.002F, .decay = 1.2F, .sustain = 0.35F, .release = 0.35F}, .pairs = {{{.carrier = 1.0F, .index = 1.8F, .indexDecay = 0.15F, .indexSustain = 0.2F, .level = 0.9F, .decay = 0.6F}}}, .oscillators = {.saw = 0.5F, .detune = 15.0F}, .filter = {.frequency = 1300.0F, .resonance = 1.0F, .sweep = 0.8F, .decay = 0.6F}},
			/* 100: FX 5 (brightness). */
			{.level = 0.38F, .shape = {.attack = 0.002F, .decay = 1.2F, .sustain = 0.4F, .release = 0.35F}, .pairs = {{{.carrier = 1.0F, .modulator = 5.0F, .index = 1.3F, .indexDecay = 0.3F, .indexSustain = 0.15F, .level = 0.7F, .decay = 0.8F}}}, .oscillators = {.saw = 0.5F, .pulse = 0.2F, .detune = 14.0F}, .filter = {.frequency = 3500.0F, .resonance = 1.2F}},
			/* 101: FX 6 (goblins). */
			{.level = 0.3F, .shape = {.attack = 0.35F, .decay = 0.8F, .sustain = 0.9F, .release = 0.5F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.007F, .index = 1.6F, .level = 1.0F}}}, .oscillators = {.saw = 0.4F, .detune = 25.0F}, .filter = {.frequency = 900.0F, .resonance = 2.5F, .sweep = 1.5F, .attack = 1.0F, .decay = 1.0F, .sustain = 0.4F}, .motion = {.rate = 2.5F, .vibrato = 25.0F, .tremolo = 0.25F}},
			/* 102: FX 7 (echoes). */
			{.level = 0.61F, .shape = {.attack = 0.01F, .decay = 0.6F, .sustain = 0.5F, .release = 0.5F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.1F, .indexDecay = 0.25F, .indexSustain = 0.3F, .level = 1.0F}}}, .oscillators = {.saw = 0.4F, .detune = 16.0F}, .filter = {.frequency = 1700.0F, .resonance = 1.5F, .sweep = 1.0F, .decay = 0.3F}, .motion = {.rate = 4.0F, .tremolo = 0.5F}},
			/* 103: FX 8 (sci-fi). */
			{.level = 0.37F, .shape = {.attack = 0.01F, .decay = 1.2F, .sustain = 0.6F, .release = 0.5F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.5F, .index = 1.7F, .indexDecay = 0.9F, .indexSustain = 0.4F, .level = 1.0F}, {.carrier = 1.006F, .modulator = 2.51F, .index = 1.0F, .indexDecay = 0.5F, .indexSustain = 0.3F, .level = 0.5F}}}, .motion = {.rate = 6.0F, .vibrato = 12.0F, .tremolo = 0.2F}},
			/* 104: Sitar. */
			{.level = 0.63F, .shape = {.attack = 0.001F, .decay = 0.9F, .sustain = 0.0F, .release = 0.15F}, .pairs = {{{.carrier = 1.0F, .index = 1.6F, .indexDecay = 0.5F, .indexSustain = 0.4F, .level = 0.6F, .feedback = 0.1F}}}, .oscillators = {.saw = 0.7F, .detune = 5.0F}, .filter = {.frequency = 1800.0F, .resonance = 4.0F, .sweep = 1.6F, .decay = 0.35F}, .motion = {.bend = 0.5F, .bendTime = 0.04F}},
			/* 105: Banjo. */
			{.level = 0.29F, .shape = {.attack = 0.001F, .decay = 0.25F, .sustain = 0.0F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .modulator = 3.0F, .index = 1.8F, .indexDecay = 0.08F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 1.002F, .index = 2.0F, .indexDecay = 0.1F, .indexSustain = 0.2F, .level = 0.7F}}}},
			/* 106: Shamisen. */
			{.level = 0.32F, .shape = {.attack = 0.001F, .decay = 0.28F, .sustain = 0.0F, .release = 0.05F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 2.4F, .indexDecay = 0.09F, .indexSustain = 0.25F, .level = 1.0F}}}, .oscillators = {.noise = 0.5F, .noiseDecay = 0.012F}, .filter = {.frequency = 2500.0F}},
			/* 107: Koto. */
			{.level = 0.34F, .shape = {.attack = 0.001F, .decay = 0.65F, .sustain = 0.0F, .release = 0.15F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.7F, .indexDecay = 0.12F, .indexSustain = 0.2F, .level = 1.0F}, {.carrier = 1.003F, .modulator = 3.0F, .index = 1.1F, .indexDecay = 0.06F, .indexSustain = 0.1F, .level = 0.5F, .decay = 0.4F}}}, .motion = {.bend = 0.3F, .bendTime = 0.03F}},
			/* 108: Kalimba. */
			{.level = 0.21F, .shape = {.attack = 0.001F, .decay = 0.35F, .sustain = 0.0F, .release = 0.2F}, .pairs = {{{.carrier = 1.0F, .modulator = 5.4F, .index = 0.7F, .indexDecay = 0.03F, .indexSustain = 0.03F, .level = 1.0F}, {.carrier = 1.0F, .index = 0.3F, .indexDecay = 0.1F, .indexSustain = 0.0F, .level = 0.4F}}}},
			/* 109: Bagpipe. */
			{.level = 0.66F, .shape = {.attack = 0.02F, .decay = 1.0F, .sustain = 1.0F, .release = 0.04F}, .oscillators = {.saw = 0.3F, .pulse = 0.8F, .width = 0.15F, .detune = 8.0F}, .filter = {.frequency = 3500.0F, .resonance = 1.2F}},
			/* 110: Fiddle. */
			{.level = 0.48F, .shape = {.attack = 0.03F, .decay = 0.5F, .sustain = 0.85F, .release = 0.05F}, .oscillators = {.saw = 1.0F, .noise = 0.04F}, .filter = {.frequency = 4000.0F, .resonance = 1.1F, .sweep = 0.5F, .attack = 0.04F, .decay = 0.3F, .sustain = 0.5F}, .motion = {.rate = 6.0F, .vibrato = 11.0F, .delay = 0.15F}},
			/* 111: Shanai. */
			{.level = 0.28F, .shape = {.attack = 0.02F, .decay = 0.5F, .sustain = 0.9F, .release = 0.04F}, .oscillators = {.pulse = 1.0F, .width = 0.15F}, .filter = {.frequency = 3000.0F, .resonance = 2.4F}, .motion = {.rate = 6.0F, .vibrato = 16.0F, .delay = 0.12F}},
			/* 112: Tinkle bell. */
			{.level = 0.32F, .shape = {.attack = 0.001F, .decay = 0.45F, .sustain = 0.0F, .release = 0.35F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.76F, .index = 1.0F, .indexDecay = 0.15F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 3.3F, .modulator = 1.5F, .index = 0.4F, .indexDecay = 0.1F, .indexSustain = 0.0F, .level = 0.4F, .decay = 0.2F}}}},
			/* 113: Agogo. */
			{.level = 0.45F, .shape = {.attack = 0.001F, .decay = 0.18F, .sustain = 0.0F, .release = 0.12F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.48F, .index = 1.5F, .indexDecay = 0.1F, .indexSustain = 0.3F, .level = 1.0F}, {.carrier = 2.7F, .index = 0.3F, .indexDecay = 0.05F, .indexSustain = 0.0F, .level = 0.3F, .decay = 0.08F}}}},
			/* 114: Steel drums. */
			{.level = 0.48F, .shape = {.attack = 0.002F, .decay = 0.4F, .sustain = 0.0F, .release = 0.18F}, .pairs = {{{.carrier = 1.0F, .modulator = 2.0F, .index = 1.4F, .indexDecay = 0.12F, .indexSustain = 0.25F, .level = 1.0F}, {.carrier = 2.004F, .index = 0.8F, .indexDecay = 0.2F, .indexSustain = 0.1F, .level = 0.5F, .decay = 0.25F}}}},
			/* 115: Woodblock. */
			{.level = 0.64F, .shape = {.attack = 0.001F, .decay = 0.04F, .sustain = 0.0F, .release = 0.04F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.52F, .index = 1.2F, .indexDecay = 0.015F, .indexSustain = 0.1F, .level = 1.0F}, {.carrier = 2.4F, .index = 0.3F, .indexDecay = 0.02F, .indexSustain = 0.0F, .level = 0.3F, .decay = 0.02F}}}},
			/* 116: Taiko drum. */
			{.level = 0.3F, .shape = {.attack = 0.001F, .decay = 0.3F, .sustain = 0.0F, .release = 0.25F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.4F, .index = 1.0F, .indexDecay = 0.04F, .indexSustain = 0.1F, .level = 1.0F}}}, .oscillators = {.noise = 0.6F, .noiseDecay = 0.02F}, .filter = {.frequency = 700.0F}, .motion = {.bend = 6.0F, .bendTime = 0.025F}},
			/* 117: Melodic tom. */
			{.level = 0.39F, .shape = {.attack = 0.001F, .decay = 0.24F, .sustain = 0.0F, .release = 0.2F}, .pairs = {{{.carrier = 1.0F, .modulator = 1.5F, .index = 0.8F, .indexDecay = 0.03F, .indexSustain = 0.1F, .level = 1.0F}}}, .oscillators = {.noise = 0.3F, .noiseDecay = 0.02F}, .filter = {.frequency = 1200.0F}, .motion = {.bend = 5.0F, .bendTime = 0.03F}},
			/* 118: Synth drum. */
			{.level = 0.47F, .shape = {.attack = 0.001F, .decay = 0.28F, .sustain = 0.0F, .release = 0.2F}, .pairs = {{{.carrier = 1.0F, .index = 0.4F, .indexDecay = 0.05F, .indexSustain = 0.2F, .level = 1.0F}}}, .motion = {.bend = 14.0F}},
			/* 119: Reverse cymbal. */
			{.level = 0.29F, .shape = {.attack = 1.4F, .decay = 0.08F, .sustain = 0.0F, .release = 0.06F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 4500.0F, .resonance = 0.8F, .sweep = 1.2F, .attack = 1.4F, .decay = 0.1F}},
			/* 120: Guitar fret noise. */
			{.level = 0.49F, .shape = {.attack = 0.01F, .decay = 0.06F, .sustain = 0.0F, .release = 0.04F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 2200.0F, .resonance = 4.0F, .sweep = 1.2F, .decay = 0.08F}},
			/* 121: Breath noise. */
			{.level = 0.73F, .shape = {.attack = 0.08F, .decay = 0.18F, .sustain = 0.0F, .release = 0.1F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 1800.0F, .resonance = 1.6F}},
			/* 122: Seashore. */
			{.level = 3.54F, .shape = {.attack = 0.6F, .decay = 1.0F, .sustain = 0.8F, .release = 0.6F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 900.0F, .resonance = 0.8F, .sweep = 1.2F, .attack = 1.4F, .decay = 1.4F, .sustain = 0.3F}, .motion = {.rate = 0.25F, .tremolo = 0.7F}},
			/* 123: Bird tweet. */
			{.level = 0.3F, .shape = {.attack = 0.01F, .decay = 0.35F, .sustain = 0.0F, .release = 0.1F}, .pairs = {{{.carrier = 4.0F, .index = 0.1F, .level = 1.0F}}}, .motion = {.rate = 11.0F, .vibrato = 420.0F, .bend = 5.0F, .bendTime = 0.12F}},
			/* 124: Telephone ring. */
			{.level = 0.48F, .shape = {.attack = 0.002F, .decay = 1.0F, .sustain = 1.0F, .release = 0.05F}, .pairs = {{{.carrier = 2.0F, .modulator = 3.02F, .index = 0.8F, .level = 1.0F}}}, .motion = {.rate = 20.0F, .tremolo = 0.95F}},
			/* 125: Helicopter. */
			{.level = 1.48F, .shape = {.attack = 0.1F, .decay = 1.0F, .sustain = 1.0F, .release = 0.2F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 500.0F, .resonance = 1.2F}, .motion = {.rate = 11.0F, .tremolo = 0.9F}},
			/* 126: Applause. */
			{.level = 0.55F, .shape = {.attack = 0.3F, .decay = 1.0F, .sustain = 0.9F, .release = 0.5F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 3000.0F, .resonance = 1.0F}, .motion = {.rate = 13.0F, .tremolo = 0.3F}},
			/* 127: Gunshot. */
			{.level = 1.13F, .shape = {.attack = 0.001F, .decay = 0.13F, .sustain = 0.0F, .release = 0.15F}, .oscillators = {.noise = 1.0F}, .filter = {.frequency = 500.0F, .resonance = 0.8F, .sweep = 4.5F, .decay = 0.07F}}
		}};

		/** @brief The time constants after which a sound is inaudible: -60 dB. */
		constexpr float DecaysToSilence{6.9F};

		/** @brief The C4, where the recipes are written, in Hz. */
		constexpr float ReferenceFrequency{261.6256F};

		/** @brief The sweep of the width of a pulse, in Hz. */
		constexpr float WidthSweepRate{0.6F};

		[[nodiscard]]
		const Recipe &
		recipeOf (const InstrumentSynthesizer::Note & note) noexcept
		{
			return std::span{Recipes}[note.program & 0x7FU];
		}

		/** @brief Returns how much longer than a C4 a note dies away: twice, two octaves below. */
		[[nodiscard]]
		float
		decayScaleOf (float frequency) noexcept
		{
			return std::clamp(std::sqrt(ReferenceFrequency / frequency), 0.25F, 2.5F);
		}

		/** @brief Returns the level of a decay at a time, 1 without one. */
		[[nodiscard]]
		float
		decayAt (float time, float decay) noexcept
		{
			if ( decay <= 0.0F )
			{
				return 1.0F;
			}

			/* NOTE: -174 dB. Further on, the exponential takes its slow path. */
			return time < decay * 20.0F ? Math::exponential(-time / decay) : 0.0F;
		}

		/** @brief Returns the level of a note at a time, its release excluded. */
		[[nodiscard]]
		float
		levelAt (float time, const Shape & shape, float decayScale) noexcept
		{
			if ( shape.attack > 0.0F && time < shape.attack )
			{
				return time / shape.attack;
			}

			if ( shape.sustain >= 1.0F )
			{
				return 1.0F;
			}

			/* NOTE: The decay of an instrument that is held is a settling, the same for every note. */
			const float decay = shape.sustain > 0.0F ? shape.decay : shape.decay * decayScale;

			return shape.sustain + ((1.0F - shape.sustain) * decayAt(time - shape.attack, decay));
		}

		/** @brief Returns the level of a release at a time after the key is up: 0 at its end, and after. */
		[[nodiscard]]
		float
		releaseAt (const Shape & shape, float time) noexcept
		{
			if ( time <= 0.0F )
			{
				return 1.0F;
			}

			return decayAt(time, shape.release) * std::max(1.0F - (time / (shape.release * DecaysToSilence)), 0.0F);
		}

		/** @brief Returns how open the envelope of a filter is at a time, from 0 to 1. */
		[[nodiscard]]
		float
		openingAt (const Filter & filter, float time) noexcept
		{
			if ( filter.attack > 0.0F && time < filter.attack )
			{
				return time / filter.attack;
			}

			return filter.sustain + ((1.0F - filter.sustain) * decayAt(time - filter.attack, filter.decay));
		}

		/** @brief Returns the slow wave of a motion at a time, from -1 to 1. */
		[[nodiscard]]
		float
		slowWave (float rate, float time) noexcept
		{
			return Synthesizer< float >::sineOfCycles(static_cast< double >(rate) * static_cast< double >(time));
		}

		/** @brief Returns what the motion of an instrument multiplies the frequency by. */
		[[nodiscard]]
		float
		pitchAt (const Motion & motion, float time) noexcept
		{
			float cents = 0.0F;

			if ( motion.vibrato > 0.0F && time > motion.delay )
			{
				const float growth = motion.delay > 0.0F ? std::min((time - motion.delay) / motion.delay, 1.0F) : 1.0F;

				cents += motion.vibrato * growth * slowWave(motion.rate, time - motion.delay);
			}

			if ( motion.bend != 0.0F )
			{
				cents += motion.bend * 100.0F * decayAt(time, motion.bendTime);
			}

			return cents == 0.0F ? 1.0F : Math::exponential2(cents / 1200.0F);
		}

		/** @brief Returns how much of a partial is heard: 1 up to 90 % of the Nyquist frequency, 0 from it on. */
		[[nodiscard]]
		float
		audibleAt (float relativeFrequency) noexcept
		{
			return std::clamp((1.0F - relativeFrequency) * 10.0F, 0.0F, 1.0F);
		}

		/** @brief Returns the fraction of a count of cycles, 0 or more. */
		[[nodiscard]]
		float
		phaseOf (double cycles) noexcept
		{
			return static_cast< float >(cycles - static_cast< double >(static_cast< int64_t >(cycles)));
		}

		/** @brief An oscillator over a block. */
		struct Oscillator
		{
			float phase{0.0F}; /* At the start of the block, in [0, 1). */
			float step{0.0F};  /* The cycles covered by a sample, in ]0, 0.5[. */

			/** @brief Returns a rising saw at a sample, its edge rounded over a sample each way (polynomial band-limited step).
			 * The offset is in [0, 1). */
			[[nodiscard]]
			float
			saw (size_t index, float offset) const noexcept
			{
				/* NOTE: Below 2^31 (a block is short): the conversion drops the whole cycles. */
				const float cycles = phase + (step * static_cast< float >(index)) + offset;
				const float wrapped = cycles - static_cast< float >(static_cast< int32_t >(cycles));
				float value = (2.0F * wrapped) - 1.0F;

				if ( wrapped < step )
				{
					const float x = 1.0F - (wrapped / step);

					value += x * x;
				}
				else if ( wrapped > 1.0F - step )
				{
					const float x = 1.0F - ((1.0F - wrapped) / step);

					value -= x * x;
				}

				return value;
			}
		};
	}

	InstrumentSynthesizer::InstrumentSynthesizer (const Note & note) noexcept
		: m_note{note},
		m_decayScale{decayScaleOf(note.frequency)},
		m_noiseSeed{(uint32_t{note.program} << 16U) + static_cast< uint32_t >(std::clamp(note.frequency, 0.0F, 48000.0F))}
	{
		const auto & recipe = recipeOf(m_note);

		for ( size_t index = 0; index < m_pairs.size(); ++index )
		{
			const auto & pair = std::span{recipe.pairs}[index];
			auto & state = std::span{m_pairs}[index];

			state.level = pair.level;
			state.index = pair.index;
		}

		m_noiseLevel = recipe.oscillators.noise;
	}

	uint32_t
	InstrumentSynthesizer::sampleCount (const Note & note) noexcept
	{
		const auto & shape = recipeOf(note).shape;
		const auto rate = static_cast< double >(note.sampleRate);
		double samples = static_cast< double >(note.heldSamples) + (static_cast< double >(shape.release * DecaysToSilence) * rate);

		if ( shape.sustain <= 0.0F )
		{
			const float seconds = shape.attack + (shape.decay * decayScaleOf(note.frequency) * DecaysToSilence);

			samples = std::min(samples, static_cast< double >(seconds) * rate);
		}

		return static_cast< uint32_t >(std::clamp(samples, 1.0, static_cast< double >(std::numeric_limits< uint32_t >::max())));
	}

	void
	InstrumentSynthesizer::render (float frequency, std::span< float > block) noexcept
	{
		const auto & recipe = recipeOf(m_note);
		const auto rate = static_cast< float >(m_note.sampleRate);
		const auto end = m_position + static_cast< uint32_t >(block.size());

		/* What the block reaches at its end. Its samples go there in a straight line. */
		const float time = static_cast< float >(end) / rate;
		const float releaseTime = end > m_note.heldSamples ? static_cast< float >(end - m_note.heldSamples) / rate : 0.0F;
		const float tremolo = recipe.motion.tremolo > 0.0F ? 1.0F - (recipe.motion.tremolo * 0.5F * (1.0F + slowWave(recipe.motion.rate, time))) : 1.0F;
		const float level = recipe.level * levelAt(time, recipe.shape, m_decayScale) * releaseAt(recipe.shape, releaseTime) * tremolo;
		const float moved = frequency * pitchAt(recipe.motion, time);

		std::ranges::fill(block, 0.0F);

		this->addOscillators(moved, block, time);
		this->addPairs(moved, block, time);

		const float levelStep = (level - m_level) / static_cast< float >(std::max< size_t >(block.size(), 1));

		for ( size_t index = 0; index < block.size(); ++index )
		{
			block[index] *= m_level + (levelStep * static_cast< float >(index));
		}

		m_level = level;
		m_position = end;
		m_cycles += static_cast< double >(moved / rate) * static_cast< double >(block.size());
	}

	void
	InstrumentSynthesizer::hold (uint32_t heldSamples) noexcept
	{
		if ( m_position <= m_note.heldSamples )
		{
			m_note.heldSamples = std::max(heldSamples, m_position);
		}
	}

	void
	InstrumentSynthesizer::addPairs (float frequency, std::span< float > block, float time) noexcept
	{
		const auto & recipe = recipeOf(m_note);
		const float relative = frequency * 2.0F / static_cast< float >(m_note.sampleRate);
		const auto step = static_cast< double >(frequency / static_cast< float >(m_note.sampleRate));
		const float blockScale = 1.0F / static_cast< float >(std::max< size_t >(block.size(), 1));

		/* A soft note is darker, and so is a high one. */
		const float brightness = (0.5F + (0.625F * m_note.velocity)) * std::clamp(std::cbrt(ReferenceFrequency / frequency), 0.3F, 1.3F);

		for ( size_t number = 0; number < m_pairs.size(); ++number )
		{
			const auto & pair = std::span{recipe.pairs}[number];
			auto & state = std::span{m_pairs}[number];

			if ( pair.level <= 0.0F )
			{
				continue;
			}

			/* The sidebands reach (index + 1) modulators above the carrier (J. R. Carson's rule): they stay below Nyquist. */
			const float room = std::max((((1.0F / relative) - pair.carrier) / pair.modulator) - 1.0F, 0.0F);
			const float indexLevel = pair.indexSustain + ((1.0F - pair.indexSustain) * decayAt(time, pair.indexDecay * m_decayScale));
			const float index = std::min(pair.index * brightness * indexLevel, room) / (2.0F * std::numbers::pi_v< float >);
			const float level = pair.level * decayAt(time, pair.decay * m_decayScale) * audibleAt(pair.carrier * relative);

			if ( m_position == 0 )
			{
				state.index = index;
				state.level = level;
			}

			/* A pair that has died away (-80 dB) while the note goes on. */
			if ( std::max(level, state.level) < 0.0001F )
			{
				state.index = index;
				state.level = level;

				continue;
			}

			const float indexStep = (index - state.index) * blockScale;
			const float levelStep = (level - state.level) * blockScale;

			for ( size_t sample = 0; sample < block.size(); ++sample )
			{
				const auto offset = static_cast< float >(sample);
				const double cycles = m_cycles + (step * static_cast< double >(sample));

				state.modulator = Synthesizer< float >::sineOfCycles((cycles * static_cast< double >(pair.modulator)) + static_cast< double >(pair.feedback * state.modulator));

				const float moved = state.modulator * (state.index + (indexStep * offset));

				block[sample] += (state.level + (levelStep * offset)) * Synthesizer< float >::sineOfCycles((cycles * static_cast< double >(pair.carrier)) + static_cast< double >(moved));
			}

			state.index = index;
			state.level = level;
		}
	}

	void
	InstrumentSynthesizer::addOscillators (float frequency, std::span< float > block, float time) noexcept
	{
		const auto & recipe = recipeOf(m_note);
		const auto & source = recipe.oscillators;

		if ( source.saw <= 0.0F && source.pulse <= 0.0F && source.noise <= 0.0F )
		{
			return;
		}

		const auto rate = static_cast< float >(m_note.sampleRate);

		/* The filter: it follows the note by half, a soft note closes it. */
		const float octaves = (recipe.filter.sweep * openingAt(recipe.filter, time)) + (1.5F * (m_note.velocity - 0.8F));
		const float cutoff = recipe.filter.frequency * std::sqrt(frequency / ReferenceFrequency) * Math::exponential2(octaves);
		const float g = Math::tangent(std::numbers::pi_v< float > * std::clamp(cutoff / rate, 0.0005F, 0.45F));
		const float k = 1.0F / recipe.filter.resonance;
		const float a = 1.0F / (1.0F + (g * (g + k)));

		/* The oscillators: they are silent once the note is above Nyquist. */
		const float audible = audibleAt(frequency * 2.0F / rate);
		const bool isDouble = source.detune > 0.0F;
		const double spread = isDouble ? static_cast< double >(Math::exponential2(source.detune / 2400.0F)) : 1.0;
		const float step = std::min(frequency / rate, 0.48F);
		const float mix = audible * (isDouble ? 0.6F : 1.0F);
		const float width = source.width + (source.widthSweep * slowWave(WidthSweepRate, time));
		const std::array< Oscillator, 2 > oscillators{{
			{.phase = phaseOf(m_cycles * spread), .step = step * static_cast< float >(spread)},
			/* NOTE: Apart from the start, else the two begin as one and the attack is a peak. */
			{.phase = phaseOf((m_cycles / spread) + 0.31), .step = step / static_cast< float >(spread)}
		}};
		const size_t count = isDouble ? 2 : 1;
		const auto sounding = std::span{oscillators}.first(audible > 0.0F ? count : 0);

		const float noiseLevel = source.noise * decayAt(time, source.noiseDecay);
		const float noiseStep = (noiseLevel - m_noiseLevel) / static_cast< float >(std::max< size_t >(block.size(), 1));

		for ( size_t sample = 0; sample < block.size(); ++sample )
		{
			float wave = 0.0F;

			for ( const auto & oscillator : sounding )
			{
				const float saw = oscillator.saw(sample, 0.0F);

				wave += source.saw * saw;

				if ( source.pulse > 0.0F )
				{
					/* The difference of two saws: a pulse without a constant offset. */
					wave += source.pulse * (oscillator.saw(sample, width) - saw);
				}
			}

			wave *= mix;

			if ( source.sub > 0.0F )
			{
				wave += source.sub * audible * Synthesizer< float >::sineOfCycles((m_cycles + (static_cast< double >(frequency / rate) * static_cast< double >(sample))) * 0.5);
			}

			if ( source.noise > 0.0F )
			{
				/* W. H. Press et al., "Numerical Recipes in C", 1992, § 7.1: a linear congruential generator. */
				m_noiseSeed = (m_noiseSeed * 1664525U) + 1013904223U;
				wave += (m_noiseLevel + (noiseStep * static_cast< float >(sample))) * (static_cast< float >(m_noiseSeed) / 2147483648.0F - 1.0F);
			}

			/* A. Simper (Cytomic), "Linear Trapezoidal Integrated State Variable Filter With Low Noise Optimisation", 2013. */
			const float band = a * (m_filterBand + (g * (wave - m_filterLow)));
			const float low = m_filterLow + (g * band);

			m_filterBand = (2.0F * band) - m_filterBand;
			m_filterLow = (2.0F * low) - m_filterLow;

			block[sample] += low;
		}

		m_noiseLevel = noiseLevel;
	}
}
