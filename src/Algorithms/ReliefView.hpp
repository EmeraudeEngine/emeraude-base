/*
 * src/Algorithms/ReliefView.hpp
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
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

namespace EmEn::Base::Algorithms
{
	/**
	 * @brief A relief seen as rows of heights, with the cells the water leaves it through: what the algorithms on the flow of water
	 * read (DepressionFill, FlowAccumulation). It owns nothing.
	 * @note A cell is named by its index: its row times `columns`, plus its column. The unit of the heights and the distance between
	 * two cells are the caller's: the algorithms compare heights, and a diagonal step is the square root of two times a straight one.
	 * @warning The spans must outlive every use of the view.
	 */
	struct ReliefView final
	{
		/** @brief The most cells a relief may have: an index is 32 bits. */
		static constexpr size_t MaxCellCount{0xFFFFFFFFULL};

		/** @brief The cells around a cell, at most. */
		static constexpr size_t NeighbourCount{8};

		std::span< const float > heights; /**< Row by row, `columns` heights a row. */
		uint32_t columns{0}; /**< The cells of a row. */
		uint32_t rows{0}; /**< The rows. */
		std::span< const uint8_t > sinks; /**< Empty (no sink), or one value per cell: not 0 where the water leaves the relief (a sea, a lake). */

		/**
		 * @brief Returns the number of cells `columns` and `rows` announce.
		 * @return size_t
		 */
		[[nodiscard]]
		size_t
		cellCount () const noexcept
		{
			return static_cast< size_t >(columns) * static_cast< size_t >(rows);
		}

		/**
		 * @brief Returns whether the view can be read: at least one cell and at most MaxCellCount, one height per cell, and either no
		 * sink at all or one value per cell.
		 * @note The heights themselves are not looked at: see isFinite().
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isValid () const noexcept
		{
			const auto count = this->cellCount();

			return count != 0 && count <= MaxCellCount && heights.size() == count && (sinks.empty() || sinks.size() == count);
		}

		/**
		 * @brief Returns whether every height is a finite number.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isFinite () const noexcept
		{
			return std::ranges::all_of(heights, [] (float height) noexcept {
				return std::isfinite(height);
			});
		}

		/**
		 * @brief Returns whether the water leaves the relief at a cell.
		 * @pre isValid(), and `cell` below cellCount().
		 * @param cell The index of the cell.
		 * @return bool Always false without sinks.
		 */
		[[nodiscard]]
		bool
		isSink (size_t cell) const noexcept
		{
			return !sinks.empty() && sinks[cell] != 0;
		}

		/**
		 * @brief Returns whether a cell lies on the first or last row, or on the first or last column.
		 * @pre isValid(), and `cell` below cellCount().
		 * @param cell The index of the cell.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isOnBorder (size_t cell) const noexcept
		{
			const auto column = cell % columns;
			const auto row = cell / columns;

			return column == 0 || row == 0 || column + 1 == columns || row + 1 == rows;
		}

		/**
		 * @brief Calls a function with each cell around a cell: eight inside the relief, fewer on its border. Always in the same order:
		 * row by row, then column by column.
		 * @pre isValid(), and `cell` below cellCount().
		 * @tparam function_t A callable taking (size_t neighbour, bool diagonal): the index of the neighbour, and whether the step to
		 * it is a diagonal one.
		 * @param cell The index of the cell.
		 * @param function The function called.
		 */
		template< typename function_t >
		void
		forEachNeighbour (size_t cell, const function_t & function) const noexcept
		{
			static constexpr std::array< int64_t, 3 > Steps{-1, 0, 1};

			const auto column = static_cast< int64_t >(cell % columns);
			const auto row = static_cast< int64_t >(cell / columns);
			const auto columnCount = static_cast< int64_t >(columns);
			const auto rowCount = static_cast< int64_t >(rows);

			for ( const auto rowStep : Steps )
			{
				const auto neighbourRow = row + rowStep;

				if ( neighbourRow < 0 || neighbourRow >= rowCount )
				{
					continue;
				}

				for ( const auto columnStep : Steps )
				{
					const auto neighbourColumn = column + columnStep;

					if ( neighbourColumn < 0 || neighbourColumn >= columnCount || (rowStep == 0 && columnStep == 0) )
					{
						continue;
					}

					function(static_cast< size_t >((neighbourRow * columnCount) + neighbourColumn), rowStep != 0 && columnStep != 0);
				}
			}
		}
	};
}
