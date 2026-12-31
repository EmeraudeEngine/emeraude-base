/*
 * src/WaveFactory/SendEffects.cpp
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

#include "SendEffects.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>

/* Local inclusions. */
#include "Synthesizer.hpp"

namespace EmEn::Base::WaveFactory
{
	namespace
	{
		/** @brief The sample rate the lengths of the reverb are written for, in Hz (Dattorro, 1997, figure 1). */
		constexpr float ReferenceRate{29761.0F};

		/** @brief The part of the sound that stays at each half turn: 2.4 s to -60 dB. */
		constexpr float Decay{0.6F};

		/** @brief The part of the high frequencies lost at each half turn. */
		constexpr float Damping{0.35F};

		/** @brief The high frequencies the reverb takes: 1 for all of them. */
		constexpr float Bandwidth{0.6F};

		/** @brief How far the modulated diffusers move, in samples of the reference, and how fast, in Hz. */
		constexpr float Excursion{8.0F};
		constexpr double ExcursionRate{0.9};

		/** @brief The level of the reverb of a channel that sends all its sound. */
		constexpr float ReverbLevel{0.3F};

		/** @brief The delays of the chorus swing between these two, in seconds, at this rate, in Hz. */
		constexpr float ChorusShortest{0.0017F};
		constexpr float ChorusLongest{0.0054F};
		constexpr double ChorusRate{0.51};

		/** @brief The level of the chorus of a channel that sends all its sound. */
		constexpr float ChorusLevel{0.8F};

		/** @brief Below this level the effects have died away: -140 dB. */
		constexpr float Silence{1e-7F};

		/** @brief The taps of the output: 7 on the left, 7 on the right (Dattorro, 1997, table 2). */
		constexpr std::array< float, 14 > Taps{266.0F, 2974.0F, 1913.0F, 1996.0F, 1990.0F, 187.0F, 1066.0F, 353.0F, 3627.0F, 1228.0F, 2673.0F, 2111.0F, 335.0F, 121.0F};

		/** @brief Returns a sample, or silence for one that is not finite. */
		[[nodiscard]]
		float
		finite (float sample) noexcept
		{
			return std::isfinite(sample) ? sample : 0.0F;
		}
	}

	SendEffects::Delay::Delay (size_t longest) noexcept
		: m_samples(std::bit_ceil(longest + 2), 0.0F)
	{

	}

	void
	SendEffects::Delay::push (float sample) noexcept
	{
		m_samples[m_next] = sample;
		m_next = (m_next + 1) & (m_samples.size() - 1);
	}

	float
	SendEffects::Delay::at (size_t delay) const noexcept
	{
		/* NOTE: The size is a power of two: the difference wraps. */
		return m_samples[(m_next - delay) & (m_samples.size() - 1)];
	}

	float
	SendEffects::Delay::between (float delay) const noexcept
	{
		const auto whole = static_cast< size_t >(delay);
		const float value = this->at(whole);

		return value + ((delay - static_cast< float >(whole)) * (this->at(whole + 1) - value));
	}

	void
	SendEffects::Delay::clear () noexcept
	{
		std::ranges::fill(m_samples, 0.0F);
	}

	float
	SendEffects::AllPass::process (float input) noexcept
	{
		const float delayed = line.at(length);
		const float stored = input - (gain * delayed);

		line.push(stored);

		return delayed + (gain * stored);
	}

	float
	SendEffects::AllPass::processMoved (float input) noexcept
	{
		const float delayed = line.between(static_cast< float >(length) + offset);
		const float stored = input - (gain * delayed);

		line.push(stored);

		return delayed + (gain * stored);
	}

	size_t
	SendEffects::scaled (float length) const noexcept
	{
		return std::max< size_t >(static_cast< size_t >(length * m_sampleRate / ReferenceRate), 1);
	}

	SendEffects::AllPass
	SendEffects::makeAllPass (const Diffusion & diffusion) const noexcept
	{
		const auto samples = this->scaled(diffusion.length);

		return {.line = Delay{samples + this->scaled(Excursion * 2.0F) + 1}, .length = samples, .gain = diffusion.gain};
	}

	SendEffects::SendEffects (uint32_t sampleRate) noexcept
		: m_sampleRate{static_cast< float >(sampleRate)},
		m_lowCutStep{std::min(2.0F * std::numbers::pi_v< float > * 120.0F / m_sampleRate, 1.0F)},
		m_preDelay{std::max< size_t >(static_cast< size_t >(0.015F * m_sampleRate), 1)},
		m_diffusers{this->makeAllPass({.length = 142.0F, .gain = 0.75F}), this->makeAllPass({.length = 107.0F, .gain = 0.75F}), this->makeAllPass({.length = 379.0F, .gain = 0.625F}), this->makeAllPass({.length = 277.0F, .gain = 0.625F})},
		m_halves{{
			{.modulated = this->makeAllPass({.length = 672.0F, .gain = -0.7F}), .first = Delay{this->scaled(4453.0F)}, .second = this->makeAllPass({.length = 1800.0F, .gain = 0.5F}), .last = Delay{this->scaled(3720.0F)}, .firstLength = this->scaled(4453.0F), .lastLength = this->scaled(3720.0F)},
			{.modulated = this->makeAllPass({.length = 908.0F, .gain = -0.7F}), .first = Delay{this->scaled(4217.0F)}, .second = this->makeAllPass({.length = 2656.0F, .gain = 0.5F}), .last = Delay{this->scaled(3163.0F)}, .firstLength = this->scaled(4217.0F), .lastLength = this->scaled(3163.0F)}
		}},
		m_input{m_preDelay},
		m_chorus{static_cast< size_t >(ChorusLongest * m_sampleRate) + 2}
	{
		std::ranges::transform(Taps, m_taps.begin(), [this] (float tap) {
			return this->scaled(tap);
		});
	}

	void
	SendEffects::process (std::span< const float > reverbSend, std::span< const float > chorusSend, std::span< float > output) noexcept
	{
		const auto isHeard = [] (float sample) {
			return std::abs(sample) > Silence;
		};
		const auto count = std::min({reverbSend.size(), chorusSend.size(), output.size() / 2});

		/* NOTE: Nothing in, nothing left: no time is spent, and no sample decays to the slow denormal numbers. */
		if ( m_isSilent && std::ranges::none_of(reverbSend, isHeard) && std::ranges::none_of(chorusSend, isHeard) )
		{
			return;
		}

		float loudest = 0.0F;

		for ( size_t index = 0; index < count; ++index )
		{
			std::array< float, 2 > wet{};

			this->addReverb(finite(reverbSend[index]), wet);
			this->addChorus(finite(chorusSend[index]), wet);

			const auto & [left, right] = wet;

			output[index * 2] += left;
			output[(index * 2) + 1] += right;

			loudest = std::max({loudest, std::abs(reverbSend[index]), std::abs(chorusSend[index]), std::abs(left), std::abs(right)});
			++m_position;
		}

		m_heard = loudest > Silence ? m_position : m_heard;

		/* Longer than the longest line: what is left in them is no louder. */
		m_isSilent = static_cast< float >(m_position - m_heard) > m_sampleRate * 0.5F;

		if ( m_isSilent )
		{
			this->clear();
		}
	}

	void
	SendEffects::addReverb (float input, std::span< float, 2 > output) noexcept
	{
		m_lowCut += m_lowCutStep * (input - m_lowCut);
		m_input.push(input - m_lowCut);
		m_bandLimited += Bandwidth * (m_input.at(m_preDelay) - m_bandLimited);

		float diffused = m_bandLimited;

		for ( auto & diffuser : m_diffusers )
		{
			diffused = diffuser.process(diffused);
		}

		/* The tank: each half feeds the other one. */
		auto & [left, right] = m_halves;
		const double turns = static_cast< double >(m_position) * ExcursionRate / static_cast< double >(m_sampleRate);
		const float reach = Excursion * m_sampleRate / ReferenceRate;
		const float fromLeft = left.last.at(left.lastLength);
		const float fromRight = right.last.at(right.lastLength);

		const auto turn = [] (Half & half, float entering) {
			half.first.push(half.modulated.processMoved(entering));
			half.damped += (1.0F - Damping) * (half.first.at(half.firstLength) - half.damped);
			half.last.push(half.second.process(half.damped * Decay));
		};

		left.modulated.offset = reach * (1.0F + Synthesizer< float >::sineOfCycles(turns));
		right.modulated.offset = reach * (1.0F + Synthesizer< float >::sineOfCycles(turns + 0.25));

		turn(left, diffused + (Decay * fromRight));
		turn(right, diffused + (Decay * fromLeft));

		const auto & [l0, l1, l2, l3, l4, l5, l6, r0, r1, r2, r3, r4, r5, r6] = m_taps;

		output[0] += ReverbLevel * (right.first.at(l0) + right.first.at(l1) - right.second.line.at(l2) + right.last.at(l3) - left.first.at(l4) - left.second.line.at(l5) - left.last.at(l6));
		output[1] += ReverbLevel * (left.first.at(r0) + left.first.at(r1) - left.second.line.at(r2) + left.last.at(r3) - right.first.at(r4) - right.second.line.at(r5) - right.last.at(r6));
	}

	void
	SendEffects::addChorus (float input, std::span< float, 2 > output) noexcept
	{
		m_chorus.push(input);

		/* A triangle, from 0 to 1. */
		const double turns = static_cast< double >(m_position) * ChorusRate / static_cast< double >(m_sampleRate);
		const auto phase = static_cast< float >(turns - static_cast< double >(static_cast< int64_t >(turns)));
		const float swing = std::abs((2.0F * phase) - 1.0F);
		const auto delayAt = [this] (float position) {
			return std::max((ChorusShortest + ((ChorusLongest - ChorusShortest) * position)) * m_sampleRate, 1.0F);
		};

		output[0] += ChorusLevel * m_chorus.between(delayAt(swing));
		output[1] += ChorusLevel * m_chorus.between(delayAt(1.0F - swing));
	}

	void
	SendEffects::clear () noexcept
	{
		for ( auto & diffuser : m_diffusers )
		{
			diffuser.line.clear();
		}

		for ( auto & half : m_halves )
		{
			half.modulated.line.clear();
			half.first.clear();
			half.second.line.clear();
			half.last.clear();
			half.damped = 0.0F;
		}

		m_input.clear();
		m_chorus.clear();
		m_lowCut = 0.0F;
		m_bandLimited = 0.0F;
	}
}
