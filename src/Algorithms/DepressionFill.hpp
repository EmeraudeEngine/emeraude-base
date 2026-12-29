/*
 * src/Algorithms/DepressionFill.hpp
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
 */


#pragma once

/* STL inclusions. */
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <queue>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Algorithms/ReliefView.hpp"
#include "Logging/Logging.hpp"

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief Fills the closed depressions of a relief: on the surface it gives, the water of every cell reaches an outlet by going
	 * down, never across a level stretch. What a flow is routed on (FlowAccumulation), and what tells where a lake would lie.
	 * @note The outlets are the cells of the border of the relief and the cells beside a sink (ReliefView::sinks) which is lower than
	 * they are. The relief is flooded from them, the lowest cell of the shore first; a cell reached from a higher one keeps its height, a cell reached from a cell as
	 * high or higher than itself is raised just above it, by the smallest step a float can make: the "priority-flood + epsilon" of
	 * R. Barnes, C. Lehman and D. Mulla, "Priority-flood: An optimal depression-filling and watershed-labeling algorithm for digital
	 * elevation models", Computers & Geosciences 62, 2014, pages 117-127.
	 * @note The same relief gives the same surface on every run, compiler and OS: two cells of the shore at the same height are taken in
	 * the order they joined it.
	 * @note A sink keeps its height and is never raised. A cell of the border is never raised either. On the surface, every other
	 * cell the flood reached has a lower cell around it. The flood does not cross the sinks: a cell enclosed by sinks which are
	 * all as high as it or higher is not reached, and keeps its height.
	 * @warning Across a filled depression or a level stretch the surface climbs by one step of a float per cell, from the outlet: it
	 * tells a way out, not the way the water would take across a real lake. A flow routed on it draws straight lines there.
	 * @note Not thread-safe: one thread at a time.
	 */
	class DepressionFill final
	{
		public:

			/** @brief The tag of the messages. */
			static constexpr auto ClassId{"Algorithms::DepressionFill"};

			/**
			 * @brief Fills the depressions of a relief. What was computed before is forgotten.
			 * @param relief The relief. Its spans are read during the call only.
			 * @return bool False, with an empty surface and a message, for a view which is not valid (ReliefView::isValid()) or a
			 * height which is not a finite number.
			 */
			[[nodiscard]]
			bool
			fill (const ReliefView & relief) noexcept
			{
				m_surface.clear();
				m_columns = 0;
				m_rows = 0;
				m_raisedCount = 0;

				if ( !relief.isValid() )
				{
					Logging::error(ClassId, "The relief is not valid: its heights or its sinks do not match its columns and rows!");

					return false;
				}

				if ( !relief.isFinite() )
				{
					Logging::error(ClassId, "The relief holds a height which is not a finite number!");

					return false;
				}

				const auto cellCount = relief.cellCount();

				m_surface.assign(relief.heights.begin(), relief.heights.end());
				m_columns = relief.columns;
				m_rows = relief.rows;

				/* A cell is closed once it joined the shore, and a sink from the start: the flood never enters one. */
				std::vector< uint8_t > closed(cellCount, 0);
				std::priority_queue< ShoreCell, std::vector< ShoreCell >, Higher > shore;
				uint32_t rank = 0;

				for ( size_t cell = 0; cell < cellCount; ++cell )
				{
					if ( relief.isSink(cell) )
					{
						closed[cell] = 1;

						continue;
					}

					auto isOutlet = relief.isOnBorder(cell);

					if ( !isOutlet && !relief.sinks.empty() )
					{
						relief.forEachNeighbour(cell, [&relief, &isOutlet, cell] (size_t neighbour, bool /*diagonal*/) noexcept {
							isOutlet = isOutlet || (relief.isSink(neighbour) && relief.heights[neighbour] < relief.heights[cell]);
						});
					}

					if ( isOutlet )
					{
						closed[cell] = 1;

						shore.push({.height = m_surface[cell], .rank = rank++, .cell = static_cast< uint32_t >(cell)});
					}
				}

				while ( !shore.empty() )
				{
					const auto lowest = shore.top();

					shore.pop();

					/* The lowest height a cell reached from this one may keep. The largest float has no next one: it stays. */
					const auto next = std::nextafter(lowest.height, std::numeric_limits< float >::infinity());
					const auto least = std::isfinite(next) ? next : lowest.height;

					relief.forEachNeighbour(lowest.cell, [this, &closed, &shore, &rank, least] (size_t neighbour, bool /*diagonal*/) noexcept {
						if ( closed[neighbour] != 0 )
						{
							return;
						}

						closed[neighbour] = 1;

						if ( m_surface[neighbour] < least )
						{
							m_surface[neighbour] = least;

							++m_raisedCount;
						}

						shore.push({.height = m_surface[neighbour], .rank = rank++, .cell = static_cast< uint32_t >(neighbour)});
					});
				}

				return true;
			}

			/**
			 * @brief Returns the filled surface: one height per cell of the relief, never below it.
			 * @return std::span< const float > Empty before fill() and after a refused one. Valid until the next fill().
			 */
			[[nodiscard]]
			std::span< const float >
			surface () const noexcept
			{
				return m_surface;
			}

			/**
			 * @brief Returns the filled surface as a relief, with the sinks given: what FlowAccumulation::accumulate() takes.
			 * @param sinks The sinks the relief was filled with, or none. @pre They outlive the view.
			 * @return ReliefView Valid until the next fill().
			 */
			[[nodiscard]]
			ReliefView
			filledRelief (std::span< const uint8_t > sinks = {}) const noexcept
			{
				return {.heights = m_surface, .columns = m_columns, .rows = m_rows, .sinks = sinks};
			}

			/**
			 * @brief Returns how many cells were raised: the bottom of the depressions and the level stretches.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			raisedCount () const noexcept
			{
				return m_raisedCount;
			}

		private:

			/** @brief A cell of the shore of the flood. */
			struct ShoreCell final
			{
				float height{0.0F};
				uint32_t rank{0}; /**< The order it joined the shore in: no two cells are equal. */
				uint32_t cell{0};
			};

			/** @brief Orders the shore: the lowest cell first, then the one which joined it first. */
			struct Higher final
			{
				[[nodiscard]]
				bool
				operator() (const ShoreCell & left, const ShoreCell & right) const noexcept
				{
					if ( left.height > right.height )
					{
						return true;
					}

					if ( left.height < right.height )
					{
						return false;
					}

					return left.rank > right.rank;
				}
			};

			std::vector< float > m_surface;
			size_t m_raisedCount{0};
			uint32_t m_columns{0};
			uint32_t m_rows{0};
	};
}
