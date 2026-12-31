/*
 * src/WaveFactory/MIDILiveControls.hpp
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
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief The instruments by family: the sixteen groups of eight programs of General MIDI, in their order, then the
	 * percussion channel.
	 */
	enum class InstrumentFamily : uint8_t
	{
		Piano,
		ChromaticPercussion, /* Vibraphone, bells... */
		Organ,
		Guitar,
		Bass,
		Strings,			 /* Violin to harp, and the timpani. */
		Ensemble,			 /* String sections, choirs. */
		Brass,
		Reed,				 /* Saxophones, oboe, clarinet. */
		Pipe,				 /* Flutes. */
		SynthLead,
		SynthPad,
		SynthEffects,
		Ethnic,
		Percussive,			 /* The programs of that name: steel drums, taiko... Not the drum kit. */
		SoundEffects,
		Drums				 /* The percussion channel, whatever its program. */
	};

	/** @brief The number of instrument families. */
	static constexpr size_t InstrumentFamilyCount{17};

	/** @brief The names of the instrument families, in the order of the enumeration. */
	static constexpr std::array< std::string_view, InstrumentFamilyCount > InstrumentFamilyNames{
		"Piano", "ChromaticPercussion", "Organ", "Guitar", "Bass", "Strings", "Ensemble", "Brass", "Reed", "Pipe",
		"SynthLead", "SynthPad", "SynthEffects", "Ethnic", "Percussive", "SoundEffects", "Drums"
	};

	/**
	 * @brief Finds an instrument family by its name.
	 * @param name The name, its case included (InstrumentFamilyNames).
	 * @return std::optional< InstrumentFamily > Nothing for another name.
	 */
	[[nodiscard]]
	constexpr
	std::optional< InstrumentFamily >
	toInstrumentFamily (std::string_view name) noexcept
	{
		/* NOTE: Through a span, whose iterator is a class on every platform: the one of std::array is a pointer or a class. */
		const std::span names{InstrumentFamilyNames};
		const auto found = std::ranges::find(names, name);

		if ( found == names.end() )
		{
			return std::nullopt;
		}

		return static_cast< InstrumentFamily >(found - names.begin());
	}

	/** @brief When a change of a song being rendered is heard. */
	enum class MIDIMoment : uint8_t
	{
		Now,
		NextBeat, /* The beat of the time signature: the eighth note in 6/8. */
		NextBar
	};

	/** @brief A change asked to a song while it is rendered. */
	struct MIDIChange final
	{
		/** @brief What changes. */
		enum class Target : uint8_t
		{
			Speed,
			Channel, /* The level of a MIDI channel. */
			Family	 /* The level of an instrument family, on every channel that plays one. */
		};

		/** @brief The number of MIDI channels. */
		static constexpr size_t ChannelCount{16};

		/** @brief The slowest speed. */
		static constexpr float MinSpeed{0.25F};

		/** @brief The fastest speed. */
		static constexpr float MaxSpeed{4.0F};

		/** @brief The longest transition, in seconds. */
		static constexpr float MaxSeconds{60.0F};

		Target target{Target::Speed};
		uint8_t index{0};	  /* The channel from 0, or the family. */
		float value{1.0F};	  /* The speed (1: as written), or the level (0 silent, 1 as written). */
		float seconds{0.0F};  /* The length of the transition. */
		MIDIMoment moment{MIDIMoment::Now};

		/** @brief Returns whether the change can be done: a finite value in its range, a channel or a family that exists. */
		[[nodiscard]]
		bool
		isValid () const noexcept
		{
			/* NOTE: A NaN fails every comparison. */
			const bool isLengthValid = seconds >= 0.0F && seconds <= MaxSeconds;

			if ( !isLengthValid || moment > MIDIMoment::NextBar )
			{
				return false;
			}

			switch ( target )
			{
				case Target::Speed :
					return value >= MinSpeed && value <= MaxSpeed;

				case Target::Channel :
					return index < ChannelCount && value >= 0.0F && value <= 1.0F;

				case Target::Family :
					return index < InstrumentFamilyCount && value >= 0.0F && value <= 1.0F;
			}

			return false;
		}
	};

	/** @brief How a song is played beside what its file says. By default, as it is written. */
	struct MIDILiveSettings final
	{
		float speed{1.0F};
		std::array< float, MIDIChange::ChannelCount > channelLevels{1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F};
		std::array< float, InstrumentFamilyCount > familyLevels{1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F, 1.0F};

		/**
		 * @brief Takes the value a change leads to, its transition and its moment left aside.
		 * @param change The change.
		 * @return bool False when it is not valid: nothing changed.
		 */
		[[nodiscard]]
		bool
		apply (const MIDIChange & change) noexcept
		{
			if ( !change.isValid() )
			{
				return false;
			}

			switch ( change.target )
			{
				case MIDIChange::Target::Speed :
					speed = change.value;
					break;

				case MIDIChange::Target::Channel :
					std::span{channelLevels}[change.index] = change.value;
					break;

				case MIDIChange::Target::Family :
					std::span{familyLevels}[change.index] = change.value;
					break;
			}

			return true;
		}
	};

	/** @brief A value that goes to another one in a straight line, now or from a position of the song. */
	class MIDILiveValue final
	{
		public:

			/** @brief Returns the value. */
			[[nodiscard]]
			float
			value () const noexcept
			{
				/* NOTE: Computed from both ends, never added up. */
				return m_elapsed >= m_length ? m_to : m_from + ((m_to - m_from) * (static_cast< float >(m_elapsed) / static_cast< float >(m_length)));
			}

			/** @brief Takes a value at once. What was asked before is forgotten. */
			void
			set (float value) noexcept
			{
				m_from = value;
				m_to = value;
				m_length = 0;
				m_elapsed = 0;
				m_isWaiting = false;
			}

			/**
			 * @brief Asks for a transition. It replaces the one that waits, and starts at once until setStart().
			 * @param change The change.
			 * @param frames The length of its transition.
			 */
			void
			ask (const MIDIChange & change, uint32_t frames) noexcept
			{
				m_nextValue = change.value;
				m_nextLength = frames;
				m_moment = change.moment;
				m_start = 0;
				m_isWaiting = true;
			}

			/** @brief Returns whether a transition waits for its position. */
			[[nodiscard]]
			bool
			isWaiting () const noexcept
			{
				return m_isWaiting;
			}

			/** @brief Returns whether the transition that waits raises the value. */
			[[nodiscard]]
			bool
			isRising () const noexcept
			{
				return m_nextValue > this->value();
			}

			/** @brief Returns when the transition that waits was asked for. */
			[[nodiscard]]
			MIDIMoment
			moment () const noexcept
			{
				return m_moment;
			}

			/** @brief Returns the position the transition waits for. */
			[[nodiscard]]
			uint32_t
			start () const noexcept
			{
				return m_start;
			}

			/** @brief Moves the position the transition waits for. */
			void
			setStart (uint32_t start) noexcept
			{
				m_start = start;
			}

			/** @brief Starts the transition that waits, when its position is reached. */
			void
			startAt (uint32_t position) noexcept
			{
				if ( !m_isWaiting || position < m_start )
				{
					return;
				}

				m_from = this->value();
				m_to = m_nextValue;
				m_length = m_nextLength;
				m_elapsed = 0;
				m_isWaiting = false;
			}

			/** @brief Goes forward in the transition. */
			void
			advance (uint32_t frames) noexcept
			{
				m_elapsed += std::min(frames, m_length - m_elapsed);
			}

		private:

			float m_from{1.0F};
			float m_to{1.0F};
			uint32_t m_length{0};  /* In samples. */
			uint32_t m_elapsed{0}; /* m_length at most. */
			float m_nextValue{1.0F};
			uint32_t m_nextLength{0};
			uint32_t m_start{0};
			MIDIMoment m_moment{MIDIMoment::Now};
			bool m_isWaiting{false};
	};
}
