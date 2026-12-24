/*
 * src/Time/Statistics/CPUTime.hpp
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
#include <ctime>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

namespace EmEn::Base::Time::Statistics
{
	/**
	 * @brief A chrono to get the duration in CPU time between two tops.
	 * @extends EmEn::Base::Time::Statistics::Abstract The interface for statistics.
	 */
	class CPUTime final : public Abstract
	{
		public:

			/**
			 * @brief Constructs a stat counter in CPU time.
			 * @param range The range of statistics to make an average. Default no averaging.
			 */
			explicit
			CPUTime (size_t range = 1) noexcept
				: Abstract{range}
			{

			}

			/** @copydoc EmEn::Base::Time::Statistics::Abstract::start() */
			void
			start () noexcept override
			{
				m_startTime = std::clock();
				m_started = true;
			}

			/** @copydoc EmEn::Base::Time::Statistics::Abstract::stop() */
			void stop () noexcept override;

			/**
			 * @brief Converts clock ticks to whole milliseconds for ANY tick rate, without overflow (the seconds and the
			 * remainder are converted apart). It used to handle CLOCKS_PER_SEC = 1e3, 1e6 and 1e9 only: any other rate
			 * recorded nothing.
			 * @param ticks The number of ticks.
			 * @param ticksPerSecond The tick rate. 0 is not a rate: 0 is returned.
			 * @return uint64_t
			 */
			[[nodiscard]]
			static
			constexpr
			uint64_t
			ticksToMilliseconds (uint64_t ticks, uint64_t ticksPerSecond) noexcept
			{
				if ( ticksPerSecond == 0 )
				{
					return 0;
				}

				return ((ticks / ticksPerSecond) * 1000) + (((ticks % ticksPerSecond) * 1000) / ticksPerSecond);
			}

		private:

			std::clock_t m_startTime{0};
			uint64_t m_delta{0};
			uint32_t m_currentExecutionsPerSecond{0};
			bool m_started{false};
	};
}
