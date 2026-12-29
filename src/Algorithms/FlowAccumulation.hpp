/*
 * src/Algorithms/FlowAccumulation.hpp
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
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <ranges>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Algorithms/KeyOrder.hpp"
#include "Algorithms/ReliefView.hpp"
#include "Logging/Logging.hpp"
#include "Math/Base.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief Lets one unit of water fall on every cell of a relief and follows it down: each cell ends with the number of cells
	 * whose water passes through it, itself included. The drained area, once multiplied by the area of a cell: large along the
	 * talwegs, 1 on the crests.
	 * @note A cell shares its water between the cells around it which are lower, in proportion to the slope towards each one raised
	 * to an exponent (P. Holmgren, "Multiple flow direction algorithms for runoff modelling in grid based elevation models: An
	 * empirical evaluation", Hydrological Processes 8(4), 1994, pages 327-334). The exponent is the caller's: 1.1 spreads the water
	 * widely (T. G. Freeman, "Calculating catchment area with divergent flow based on a regular grid", Computers & Geosciences 17(3),
	 * 1991, pages 413-422); the larger, the narrower; infinity gives everything to the steepest neighbour, which is the single
	 * direction "D8" of J. F. O'Callaghan and D. M. Mark, "The extraction of drainage networks from digital elevation data", Computer
	 * Vision, Graphics, and Image Processing 28(3), 1984, pages 323-344.
	 * @note The water stops where no cell around is lower: at the bottom of a depression, on a level stretch, at the border. Fill the
	 * relief first (DepressionFill) for the water to reach the outlets. A sink (ReliefView::sinks) takes what reaches it and gives
	 * nothing.
	 * @note The shares do not depend on the unit of the heights nor on the size of a cell: only the ratios between slopes count.
	 * @note The same relief gives the same result on every run, compiler and OS (with EMERAUDE_PORTABLE_FLOATING_POINT, the power is
	 * the correctly rounded one).
	 * @note Not thread-safe: one thread at a time.
	 */
	class FlowAccumulation final
	{
		public:

			/** @brief The tag of the messages. */
			static constexpr auto ClassId{"Algorithms::FlowAccumulation"};

			/** @brief The exponent of T. G. Freeman (1991): the water spreads widely over a slope. */
			static constexpr float FreemanExponent{1.1F};

			/**
			 * @brief Follows the water down a relief. What was computed before is forgotten.
			 * @param relief The relief. Its spans are read during the call only.
			 * @param exponent The exponent of the slopes, from 0 (equal shares between the lower cells) upward; infinity for the
			 * steepest neighbour alone.
			 * @return bool False, with an empty result and a message, for a view which is not valid (ReliefView::isValid()), a height
			 * which is not a finite number, or an exponent below 0 or which is not a number.
			 */
			[[nodiscard]]
			bool
			accumulate (const ReliefView & relief, float exponent) noexcept
			{
				m_drained.clear();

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

				/* NOTE: Written so that a NaN is refused too. */
				if ( !(exponent >= 0.0F) )
				{
					Logging::error(ClassId, "The exponent of the slopes must be 0 or more!");

					return false;
				}

				const auto cellCount = relief.cellCount();

				m_exponent = exponent;

				/* The cells from the lowest to the highest, the sinks left out: the key of the height in the upper half, the
				 * index of the cell in the lower one. No two entries are equal, so the order does not depend on the sort. */
				std::vector< uint64_t > ascending;
				ascending.reserve(cellCount);

				for ( size_t cell = 0; cell < cellCount; ++cell )
				{
					if ( !relief.isSink(cell) )
					{
						ascending.push_back((KeyOrder::keyOf(relief.heights[cell]) << CellBits) | static_cast< uint64_t >(cell));
					}
				}

				std::ranges::sort(ascending);

				m_drained.assign(cellCount, 1.0);

				/* From the highest cell down: when a cell gives its water, everything above it has already given its own. */
				for ( const auto entry : std::ranges::reverse_view(ascending) )
				{
					this->giveDown(relief, static_cast< size_t >(entry & CellMask));
				}

				return true;
			}

			/**
			 * @brief Returns, for each cell of the relief, the number of cells whose water passes through it, itself included.
			 * @note A sink holds its own unit and everything which reached it.
			 * @return std::span< const double > Empty before accumulate() and after a refused one. Valid until the next accumulate().
			 */
			[[nodiscard]]
			std::span< const double >
			drained () const noexcept
			{
				return m_drained;
			}

		private:

			/** @brief The bits of an entry of the order which hold the index of its cell. */
			static constexpr uint64_t CellBits{32};
			static constexpr uint64_t CellMask{0xFFFFFFFFULL};

			/** @brief A lower cell around a cell. */
			struct LowerCell final
			{
				size_t cell{0};
				double slope{0.0}; /**< The drop to it over the length of the step; then its share of the water. */
			};

			/**
			 * @brief Shares the water of a cell between the lower cells around it, with the exponent of the call in progress.
			 * @param relief The relief. @pre Valid, every height finite.
			 * @param cell The index of the cell. @pre Below the number of cells.
			 */
			void
			giveDown (const ReliefView & relief, size_t cell) noexcept
			{
				const auto level = static_cast< double >(relief.heights[cell]);
				StaticVector< LowerCell, ReliefView::NeighbourCount > lower;
				double steepest = 0.0;

				relief.forEachNeighbour(cell, [&relief, &lower, &steepest, level] (size_t neighbour, bool diagonal) noexcept {
					const auto drop = level - static_cast< double >(relief.heights[neighbour]);

					if ( drop > 0.0 )
					{
						const auto slope = diagonal ? drop / std::numbers::sqrt2 : drop;

						/* NOTE: At most NeighbourCount calls: the capacity is never passed. */
						lower.push_back({.cell = neighbour, .slope = slope});
						steepest = std::max(steepest, slope);
					}
				});

				if ( lower.empty() )
				{
					return;
				}

				/* Each slope over the steepest one: the steepest weighs 1, so the total is never 0, whatever the exponent. */
				double total = 0.0;

				for ( auto & lowerCell : lower )
				{
					lowerCell.slope = lowerCell.slope >= steepest ? 1.0 : static_cast< double >(Math::power(static_cast< float >(lowerCell.slope / steepest), m_exponent));
					total += lowerCell.slope;
				}

				const auto water = m_drained[cell];

				for ( const auto & lowerCell : lower )
				{
					m_drained[lowerCell.cell] += water * (lowerCell.slope / total);
				}
			}

			std::vector< double > m_drained;
			float m_exponent{0.0F}; /**< The exponent of the slopes of the call in progress. */
	};
}
