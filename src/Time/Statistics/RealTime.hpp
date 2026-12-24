/*
 * src/Time/Statistics/RealTime.hpp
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
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <utility>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

namespace EmEn::Base::Time::Statistics
{
	/**
	 * @brief A chrono to get the duration in wall clock time between two tops.
	 * @extends EmEn::Base::Time::Statistics::Abstract The interface for statistics.
	 * @tparam clockType The type of clock used. Default std::chrono::steady_clock: an interval needs a MONOTONIC clock
	 * (libstdc++'s high_resolution_clock, the former default, is system_clock, which NTP can move backwards).
	 */
	template< typename clockType = std::chrono::steady_clock >
	class RealTime final : public Abstract
	{
		public:

			/**
			 * @brief Constructs a stat counter in wall clock time.
			 * @param range The range of statistics to make an average. Default no averaging.
			 */
			explicit
			RealTime (size_t range = 1) noexcept
				: Abstract(range)
			{

			}

			/** @copydoc EmEn::Base::Time::Statistics::Abstract::start() */
			void
			start () noexcept override
			{
				m_startTime = clockType::now();
				m_started = true;
			}

			/** @copydoc EmEn::Base::Time::Statistics::Abstract::stop() */
			void
			stop () noexcept override
			{
				/* NOTE: Without its start(), the duration would run from the clock's epoch (1.8e12 ms on a wall clock) and
				 * poison the averages of the whole range: dropped and counted, like every sample that is not a measurement. */
				if ( !std::exchange(m_started, false) )
				{
					this->dropSample();

					return;
				}

				/* Gets the current time. */
				const auto now = clockType::now();

				/* Gets the duration of the execution. */
				const auto duration = std::chrono::duration_cast< std::chrono::milliseconds >(now - m_startTime).count();

				/* NOTE: A clock that is not monotonic (a caller's choice) can go backwards: a negative duration is not a
				 * measurement — converted to uint64_t it would poison the averages. The execution is dropped and
				 * counted, as CPUTime::stop() does. */
				if ( duration < 0 )
				{
					this->dropSample();

					return;
				}

				/* Increment executions count. */
				m_currentExecutionsPerSecond++;

				/* Insert duration for average statistics. */
				this->insertDuration(static_cast< uint64_t >(duration));

				/* Checks if a second passed using real elapsed time. */
				const auto elapsed = std::chrono::duration_cast< std::chrono::milliseconds >(now - m_lastEPSTime).count();

				if ( elapsed >= TimeCorrection )
				{
					/* Insert EPS for average statistics. */
					this->insertEPS(m_currentExecutionsPerSecond);

					/* Reset statistics variables. */
					m_lastEPSTime = now;
					m_currentExecutionsPerSecond = 0;
				}
			}

		private:

			static constexpr auto TimeCorrection{1000};

			std::chrono::time_point< clockType > m_startTime{};
			std::chrono::time_point< clockType > m_lastEPSTime{clockType::now()};
			uint32_t m_currentExecutionsPerSecond{0};
			bool m_started{false};
	};
}
