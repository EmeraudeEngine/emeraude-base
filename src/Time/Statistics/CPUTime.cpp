/*
 * src/Time/Statistics/CPUTime.cpp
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

#include "CPUTime.hpp"

/* STL inclusions. */
#include <utility>

namespace EmEn::Base::Time::Statistics
{
	void
	CPUTime::stop () noexcept
	{
		/* NOTE: Without its start(), the duration would run from the start of the process: not a measurement either. */
		if ( !std::exchange(m_started, false) )
		{
			this->dropSample();

			return;
		}

		/* Gets the duration. */
		const auto stopTime = std::clock();

		/* NOTE: std::clock() answers (clock_t)-1 when the processor time is not available, and a 32-bit clock_t
		 * (Windows) wraps: a negative duration is not a measurement, converted to uint64_t it would poison both the
		 * averages and the one-second accounting below. The execution is dropped and counted (owner decision
		 * 2026-10-08). */
		if ( stopTime == static_cast< std::clock_t >(-1) || m_startTime == static_cast< std::clock_t >(-1) || stopTime < m_startTime )
		{
			this->dropSample();

			return;
		}

		const auto duration = static_cast< uint64_t >(stopTime - m_startTime);

		/* Increment executions count. */
		m_currentExecutionsPerSecond++;

		/* Insert duration for average statistics, in milliseconds whatever the tick rate. */
		this->insertDuration(ticksToMilliseconds(duration, static_cast< uint64_t >(CLOCKS_PER_SEC)));

		/* Keep track of time elapsed. */
		m_delta += duration;

		/* Checks if a second passed. */
		if ( m_delta >= CLOCKS_PER_SEC )
		{
			/* Insert EPS for average statistics. */
			this->insertEPS(m_currentExecutionsPerSecond);

			/* Reset statistics variables. */
			m_delta -= CLOCKS_PER_SEC;
			m_currentExecutionsPerSecond = 0;
		}
	}
}
