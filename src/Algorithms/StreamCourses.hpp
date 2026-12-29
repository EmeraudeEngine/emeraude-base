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
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <numbers>
#include <span>
#include <vector>

/* Local inclusions. */
#include "Algorithms/ReliefView.hpp"
#include "Logging/Logging.hpp"

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief Traces the courses of the streams of a relief: from every cell which drains enough, the way its water mostly takes
	 * down to an outlet, one stretch per cell. End to end, the stretches are lines which can be drawn: a bed, a river, a path of
	 * erosion.
	 * @note The cell the water mostly goes to is the lower cell around with the steepest slope, the drop over the length of the step
	 * (the single direction "D8" of J. F. O'Callaghan and D. M. Mark, "The extraction of drainage networks from digital elevation
	 * data", Computer Vision, Graphics, and Image Processing 28(3), 1984, pages 323-344). Of two equal slopes, the first one in the
	 * order of ReliefView::forEachNeighbour() is kept: the same relief gives the same courses on every run, compiler and OS.
	 * @note A course begun goes down to the end (owner decision, 2026-12-29): every cell below a cell which drains enough is on
	 * the course, whatever it drains itself, down to a sink or to a cell without a lower cell around. So a water which was shared
	 * between several cells, and spreads until no cell drains the threshold any more, does not cut the line. The network of a
	 * terrain tool: all that lies below a source is a stream.
	 * @note What a cell drains is the caller's: FlowAccumulation::drained(), or anything else of one value per cell. A sink starts no
	 * stretch and may end one; a cell without a lower cell around (a bottom, a level stretch, the border) starts none either. Fill
	 * the relief first (DepressionFill) for the courses to reach the outlets.
	 * @note The cost: one byte per cell during the call, and a sort of the stretches by height.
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
				/**
				 * @brief What the stretch carries: the most that a cell drains among its own, when it drains the threshold, and those
				 * above it on the course. Never less than the threshold, and never less than a stretch which ends where this one starts:
				 * drawn as a width, a course does not narrow on its way down.
				 */
				double carried{0.0};
			};

			/**
			 * @brief Traces the stretches of a relief. What was traced before is forgotten.
			 * @param relief The relief. Its spans are read during the call only.
			 * @param drained What each cell drains, one value per cell, read during the call only. A value which is not a number
			 * is below every threshold.
			 * @param threshold What a cell must drain, at least, to begin a course: 0 or more. Infinity gives no stretch.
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

				if ( drained.size() != relief.cellCount() )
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

				const Waters waters{.relief = relief, .drained = drained, .threshold = threshold};

				/* The cells of the courses, then one stretch per cell which has a lower one, by increasing index. */
				std::vector< uint8_t > onCourse(relief.cellCount(), 0);

				m_reaches.reserve(StreamCourses::markCourses(waters, onCourse));

				for ( size_t cell = 0; cell < onCourse.size(); ++cell )
				{
					if ( onCourse[cell] == 0 )
					{
						continue;
					}

					const auto lower = StreamCourses::steepestLower(relief, cell);

					if ( lower != cell )
					{
						/* NOTE: A valid view has at most ReliefView::MaxCellCount cells: an index fits in 32 bits. */
						m_reaches.push_back({.from = static_cast< uint32_t >(cell), .to = static_cast< uint32_t >(lower), .carried = waters.begins(cell) ? drained[cell] : 0.0});
					}
				}

				this->carryDown(relief);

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

			/** @brief What trace() was given, checked. Views: it lives no longer than the call. */
			struct Waters final
			{
				ReliefView relief;
				std::span< const double > drained;
				double threshold{0.0};

				/**
				 * @brief Returns whether a cell begins a course: not a sink, and it drains the threshold at least.
				 * @param cell The index of the cell. @pre Below the number of cells.
				 * @return bool
				 */
				[[nodiscard]]
				bool
				begins (size_t cell) const noexcept
				{
					return !relief.isSink(cell) && drained[cell] >= threshold;
				}
			};

			/**
			 * @brief Marks the cells of the courses: every cell which begins one, and every cell below it along the steepest way down,
			 * a sink left out.
			 * @param waters What is traced.
			 * @param onCourse One byte per cell, all 0: 1 for a cell of a course on return. @pre As many as the relief has cells.
			 * @return size_t How many cells were marked.
			 */
			[[nodiscard]]
			static
			size_t
			markCourses (const Waters & waters, std::vector< uint8_t > & onCourse) noexcept
			{
				size_t marked = 0;

				for ( size_t source = 0; source < onCourse.size(); ++source )
				{
					if ( !waters.begins(source) )
					{
						continue;
					}

					/* NOTE: Each turn marks a cell which was not: every walk together takes no more turns than there are cells. */
					for ( auto cell = source; onCourse[cell] == 0; )
					{
						onCourse[cell] = 1;
						++marked;

						const auto lower = StreamCourses::steepestLower(waters.relief, cell);

						if ( lower == cell || waters.relief.isSink(lower) )
						{
							break;
						}

						cell = lower;
					}
				}

				return marked;
			}

			/**
			 * @brief Gives every stretch the most that is carried by the stretches which end where it starts, from the highest down.
			 * @param relief The relief the stretches were traced on. @pre Valid; the stretches by increasing 'from'.
			 */
			void
			carryDown (const ReliefView & relief) noexcept
			{
				/* NOTE: A stretch ends strictly lower than it starts: by decreasing height, every stretch comes before the one it feeds. */
				std::vector< uint32_t > order(m_reaches.size());

				for ( size_t index = 0; index < order.size(); ++index )
				{
					order[index] = static_cast< uint32_t >(index);
				}

				std::ranges::sort(order, [this, &relief] (uint32_t left, uint32_t right) noexcept {
					const auto leftHeight = relief.heights[m_reaches[left].from];
					const auto rightHeight = relief.heights[m_reaches[right].from];

					return leftHeight > rightHeight || ( leftHeight == rightHeight && left < right );
				});

				for ( const auto index : order )
				{
					const auto & reach = m_reaches[index];
					const auto fed = std::ranges::lower_bound(m_reaches, reach.to, {}, &Reach::from);

					if ( fed != m_reaches.end() && fed->from == reach.to && fed->carried < reach.carried )
					{
						fed->carried = reach.carried;
					}
				}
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
