/*
 * src/Algorithms/StreamCourses.hpp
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
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Algorithms/ReliefView.hpp"
#include "Logging/Logging.hpp"

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief Traces the courses of the streams of a relief: for every cell which drains enough, the stretch from it to the cell its
	 * water mostly goes to. End to end, the stretches are lines which can be drawn: a bed, a river, a path of erosion.
	 * @note The cell the water mostly goes to is the lower cell around with the steepest slope, the drop over the length of the step
	 * (the single direction "D8" of J. F. O'Callaghan and D. M. Mark, "The extraction of drainage networks from digital elevation
	 * data", Computer Vision, Graphics, and Image Processing 28(3), 1984, pages 323-344). Of two equal slopes, the first one in the
	 * order of ReliefView::forEachNeighbour() is kept: the same relief gives the same courses on every run, compiler and OS.
	 * @note What a cell drains is the caller's: FlowAccumulation::drained(), or anything else of one value per cell. A sink starts no
	 * stretch and may end one; a cell without a lower cell around (a bottom, a level stretch, the border) starts none either.
	 * @note Fill the relief first (DepressionFill) for the courses to reach the outlets. When the water was followed towards the
	 * steepest neighbour alone and no cell has two equal steepest slopes, the cell a stretch ends at drains more than the one it
	 * starts from, so a course goes on down to an outlet. With the water shared between several cells, a course may end one stretch
	 * past the last cell which drains enough.
	 * @note Not thread-safe: one thread at a time.
	 */
	class StreamCourses final
	{
		public:

			/** @brief The tag of the messages. */
			static constexpr auto ClassId{"Algorithms::StreamCourses"};

			/** @brief A stretch of a stream, from a cell to the next one down. */
			struct Reach final
			{
				uint32_t from{0}; /**< The index of the cell the stretch starts from. */
				uint32_t to{0}; /**< The index of the cell around it the water mostly goes to: strictly lower. */
				double drained{0.0}; /**< What the cell it starts from drains, as given. */
			};

			/**
			 * @brief Traces the stretches of a relief. What was traced before is forgotten.
			 * @param relief The relief. Its spans are read during the call only.
			 * @param drained What each cell drains, one value per cell, read during the call only. A value which is not a number
			 * is below every threshold.
			 * @param threshold What a cell must drain, at least, to start a stretch: 0 or more. Infinity gives no stretch.
			 * @return bool False, with an empty result and a message, for a view which is not valid (ReliefView::isValid()), a height
			 * which is not a finite number, a number of drained values which is not the number of cells, or a threshold below 0
			 * or which is not a number.
			 */
			[[nodiscard]]
			bool
			trace (const ReliefView & relief, std::span< const double > drained, double threshold) noexcept
			{
				m_reaches.clear();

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

				if ( drained.size() != cellCount )
				{
					Logging::error(ClassId, "There must be one drained value per cell of the relief!");

					return false;
				}

				/* NOTE: Written so that a NaN is refused too. */
				if ( !(threshold >= 0.0) )
				{
					Logging::error(ClassId, "The threshold must be 0 or more!");

					return false;
				}

				/* One allocation: no more stretches than cells which drain enough. */
				size_t sourceCount = 0;

				for ( size_t cell = 0; cell < cellCount; ++cell )
				{
					sourceCount += StreamCourses::isSource(relief, drained, threshold, cell) ? 1U : 0U;
				}

				m_reaches.reserve(sourceCount);

				for ( size_t cell = 0; cell < cellCount; ++cell )
				{
					if ( !StreamCourses::isSource(relief, drained, threshold, cell) )
					{
						continue;
					}

					const auto lower = StreamCourses::steepestLower(relief, cell);

					if ( lower != cell )
					{
						/* NOTE: A valid view has at most ReliefView::MaxCellCount cells: an index fits in 32 bits. */
						m_reaches.push_back({.from = static_cast< uint32_t >(cell), .to = static_cast< uint32_t >(lower), .drained = drained[cell]});
					}
				}

				return true;
			}

			/**
			 * @brief Returns the stretches, by increasing index of the cell they start from; a cell starts one at most.
			 * @return std::span< const Reach > Empty before trace() and after a refused one. Valid until the next trace().
			 */
			[[nodiscard]]
			std::span< const Reach >
			reaches () const noexcept
			{
				return m_reaches;
			}

		private:

			/**
			 * @brief Returns whether a cell may start a stretch: not a sink, and it drains the threshold at least.
			 * @param relief The relief. @pre Valid.
			 * @param drained What each cell drains. @pre One value per cell.
			 * @param threshold The threshold.
			 * @param cell The index of the cell. @pre Below the number of cells.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isSource (const ReliefView & relief, std::span< const double > drained, double threshold, size_t cell) noexcept
			{
				return !relief.isSink(cell) && drained[cell] >= threshold;
			}

			/**
			 * @brief Returns the lower cell around a cell with the steepest slope towards it.
			 * @param relief The relief. @pre Valid, every height finite.
			 * @param cell The index of the cell. @pre Below the number of cells.
			 * @return size_t The cell itself when no cell around is lower.
			 */
			[[nodiscard]]
			static
			size_t
			steepestLower (const ReliefView & relief, size_t cell) noexcept
			{
				const auto level = static_cast< double >(relief.heights[cell]);
				auto lowest = cell;
				double steepest = 0.0;

				relief.forEachNeighbour(cell, [&relief, &lowest, &steepest, level] (size_t neighbour, bool diagonal) noexcept {
					const auto drop = level - static_cast< double >(relief.heights[neighbour]);
					const auto slope = diagonal ? drop / std::numbers::sqrt2 : drop;

					/* NOTE: A strict comparison: the first of two equal slopes is kept, and a cell which is not lower never is. */
					if ( slope > steepest )
					{
						steepest = slope;
						lowest = neighbour;
					}
				});

				return lowest;
			}

			std::vector< Reach > m_reaches;
	};
}
