/*
 * src/Testing/test_AlgorithmsDepressionFill.cpp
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


#include <gtest/gtest.h>

/* STL inclusions. */
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <random>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Algorithms/DepressionFill.hpp"
#include "Algorithms/ReliefView.hpp"
#include "DiagnosticsCapture.hpp"
#include "Logging/Severity.hpp"
#include "PortableRandom.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Algorithms;

/* NOTE: The bodies of these tests hold assertions only, and the helpers which walk a relief hold none: how clang-tidy
 * counts a GoogleTest assertion (docs/static-analysis-ledger.md). */

namespace
{
	/** @brief The size of the random relief. */
	constexpr uint32_t WideColumns{96};
	constexpr uint32_t WideRows{64};

	/** @brief The size of the relief which only goes down. */
	constexpr uint32_t TiltedColumns{9};
	constexpr uint32_t TiltedRows{7};

	/** @brief The next float above a number. */
	float
	stepAbove (float value) noexcept
	{
		return std::nextafter(value, std::numeric_limits< float >::infinity());
	}

	/** @brief A relief of random heights, the same on every OS. */
	std::vector< float >
	wideRelief ()
	{
		std::mt19937 generator{20261229U};
		std::vector< float > heights(static_cast< size_t >(WideColumns) * WideRows);

		for ( auto & height : heights )
		{
			height = PortableRandom::uniformReal< float >(generator, 0.0F, 100.0F);
		}

		return heights;
	}

	/** @brief A lake in the middle of the random relief: 16 cells by 8. */
	std::vector< uint8_t >
	wideLake ()
	{
		std::vector< uint8_t > sinks(static_cast< size_t >(WideColumns) * WideRows, 0);

		for ( size_t row = 28; row < 36; ++row )
		{
			for ( size_t column = 40; column < 56; ++column )
			{
				sinks[(row * WideColumns) + column] = 1;
			}
		}

		return sinks;
	}

	/** @brief A relief which goes down towards its first column and its first row, without any level stretch. */
	std::vector< float >
	tiltedRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(TiltedColumns) * TiltedRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			const auto column = cell % TiltedColumns;
			const auto row = cell / TiltedColumns;

			heights[cell] = (static_cast< float >(column) * 2.0F) + (static_cast< float >(row) * 0.5F);
		}

		return heights;
	}

	/** @brief A cell at 1 in the middle of a level relief at 3, enclosed by a ring of sinks at 8. */
	struct Enclosed final
	{
		std::vector< float > heights;
		std::vector< uint8_t > sinks;
	};

	Enclosed
	enclosedCell ()
	{
		Enclosed relief{.heights = std::vector< float >(25, 3.0F), .sinks = std::vector< uint8_t >(25, 0)};

		for ( const size_t cell : {6U, 7U, 8U, 11U, 13U, 16U, 17U, 18U} )
		{
			relief.heights[cell] = 8.0F;
			relief.sinks[cell] = 1;
		}

		relief.heights[12] = 1.0F;

		return relief;
	}

	/** @brief The cells ReliefView::forEachNeighbour() names around a cell, in its order. */
	struct Around final
	{
		std::vector< size_t > straight;
		std::vector< size_t > diagonal;

		[[nodiscard]]
		bool operator== (const Around &) const noexcept = default;
	};

	Around
	around (const ReliefView & relief, size_t cell)
	{
		Around cells;

		relief.forEachNeighbour(cell, [&cells] (size_t neighbour, bool isDiagonal) {
			(isDiagonal ? cells.diagonal : cells.straight).push_back(neighbour);
		});

		return cells;
	}

	/** @brief How many of the cells listed are exactly at a height. */
	size_t
	countAt (std::span< const float > surface, std::initializer_list< size_t > cells, float height) noexcept
	{
		size_t count = 0;

		for ( const auto cell : cells )
		{
			count += surface[cell] == height ? 1U : 0U;
		}

		return count;
	}

	/** @brief A copy of a surface, to compare it. */
	std::vector< float >
	copyOf (std::span< const float > surface)
	{
		return {surface.begin(), surface.end()};
	}

	/** @brief What a filled surface is, against the relief it was made from. */
	struct Census final
	{
		size_t lowered{0}; /**< Cells below the relief. */
		size_t raised{0}; /**< Cells above the relief. */
		size_t movedOutlets{0}; /**< Sinks and cells of the border which are not at their height any more. */
		size_t withoutAWayDown{0}; /**< Other cells which have no lower cell around. */
	};

	Census
	census (const ReliefView & relief, const ReliefView & filled) noexcept
	{
		Census result;

		for ( size_t cell = 0; cell < relief.heights.size(); ++cell )
		{
			result.lowered += filled.heights[cell] < relief.heights[cell] ? 1U : 0U;
			result.raised += filled.heights[cell] > relief.heights[cell] ? 1U : 0U;

			if ( relief.isSink(cell) || relief.isOnBorder(cell) )
			{
				result.movedOutlets += filled.heights[cell] == relief.heights[cell] ? 0U : 1U;

				continue;
			}

			auto hasAWayDown = false;

			filled.forEachNeighbour(cell, [&filled, &hasAWayDown, cell] (size_t neighbour, bool /*diagonal*/) noexcept {
				hasAWayDown = hasAWayDown || filled.heights[neighbour] < filled.heights[cell];
			});

			result.withoutAWayDown += hasAWayDown ? 0U : 1U;
		}

		return result;
	}

	/** @brief The random relief filled, with or without its lake. */
	struct WideFill final
	{
		std::vector< float > surface;
		Census census;
		size_t raisedCount{0};
		bool accepted{false};
	};

	WideFill
	fillWide (std::span< const uint8_t > sinks)
	{
		const auto heights = wideRelief();
		const ReliefView relief{.heights = heights, .columns = WideColumns, .rows = WideRows, .sinks = sinks};

		DepressionFill fill;
		WideFill result;

		result.accepted = fill.fill(relief);
		result.surface = copyOf(fill.surface());
		result.raisedCount = fill.raisedCount();

		if ( result.accepted )
		{
			result.census = census(relief, fill.filledRelief(sinks));
		}

		return result;
	}
}

TEST(AlgorithmsReliefView, SaysWhatItCanRead)
{
	const std::vector< float > heights(12, 1.0F);
	const std::vector< uint8_t > sinks(12, 0);

	EXPECT_TRUE((ReliefView{.heights = heights, .columns = 4, .rows = 3, .sinks = {}}).isValid());
	EXPECT_TRUE((ReliefView{.heights = heights, .columns = 4, .rows = 3, .sinks = sinks}).isValid());
	EXPECT_TRUE((ReliefView{.heights = heights, .columns = 12, .rows = 1, .sinks = {}}).isValid());
	EXPECT_FALSE((ReliefView{}).isValid());
	EXPECT_FALSE((ReliefView{.heights = heights, .columns = 4, .rows = 4, .sinks = {}}).isValid());
	EXPECT_FALSE((ReliefView{.heights = heights, .columns = 0, .rows = 3, .sinks = {}}).isValid());
	EXPECT_FALSE((ReliefView{.heights = heights, .columns = 4, .rows = 3, .sinks = std::span< const uint8_t >{sinks}.first(11)}).isValid());

	std::vector< float > broken(12, 1.0F);
	broken[7] = std::numeric_limits< float >::quiet_NaN();

	EXPECT_TRUE((ReliefView{.heights = heights, .columns = 4, .rows = 3, .sinks = {}}).isFinite());
	EXPECT_FALSE((ReliefView{.heights = broken, .columns = 4, .rows = 3, .sinks = {}}).isFinite());

	broken[7] = std::numeric_limits< float >::infinity();

	EXPECT_FALSE((ReliefView{.heights = broken, .columns = 4, .rows = 3, .sinks = {}}).isFinite());
}

TEST(AlgorithmsReliefView, NamesTheCellsAroundACell)
{
	const std::vector< float > heights(12, 0.0F);
	const ReliefView relief{.heights = heights, .columns = 4, .rows = 3, .sinks = {}};

	/* The cell 5 (column 1, row 1) is inside; 0 is a corner; 7 is on the last column. */
	EXPECT_EQ(around(relief, 5), (Around{.straight = {1, 4, 6, 9}, .diagonal = {0, 2, 8, 10}}));
	EXPECT_EQ(around(relief, 0), (Around{.straight = {1, 4}, .diagonal = {5}}));
	EXPECT_EQ(around(relief, 7), (Around{.straight = {3, 6, 11}, .diagonal = {2, 10}}));

	EXPECT_TRUE(relief.isOnBorder(0));
	EXPECT_TRUE(relief.isOnBorder(7));
	EXPECT_TRUE(relief.isOnBorder(9));
	EXPECT_FALSE(relief.isOnBorder(5));
	EXPECT_FALSE(relief.isOnBorder(6));

	/* A single row: every cell is on the border and has at most two cells around. */
	const ReliefView row{.heights = heights, .columns = 12, .rows = 1, .sinks = {}};

	EXPECT_EQ(around(row, 4), (Around{.straight = {3, 5}, .diagonal = {}}));
	EXPECT_EQ(around(row, 11), (Around{.straight = {10}, .diagonal = {}}));
	EXPECT_TRUE(row.isOnBorder(4));

	/* A single cell has none. */
	const ReliefView alone{.heights = std::span< const float >{heights}.first(1), .columns = 1, .rows = 1, .sinks = {}};

	EXPECT_EQ(around(alone, 0), Around{});
}

TEST(AlgorithmsDepressionFill, RefusesAReliefItCannotRead)
{
	Testing::DiagnosticsCapture diagnosticsCapture;

	const std::vector< float > heights(12, 1.0F);
	std::vector< float > broken(12, 1.0F);
	broken[5] = std::numeric_limits< float >::quiet_NaN();

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}));
	EXPECT_EQ(fill.surface().size(), 12U);

	/* A refusal forgets the surface of before. */
	EXPECT_FALSE(fill.fill({.heights = heights, .columns = 5, .rows = 3, .sinks = {}}));
	EXPECT_TRUE(fill.surface().empty());
	EXPECT_FALSE(fill.filledRelief().isValid());
	EXPECT_FALSE(fill.fill({}));
	EXPECT_FALSE(fill.fill({.heights = broken, .columns = 4, .rows = 3, .sinks = {}}));
	EXPECT_TRUE(fill.surface().empty());
	EXPECT_EQ(fill.raisedCount(), 0U);

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(Severity::Error, DepressionFill::ClassId), 3U);
	EXPECT_EQ(captured.countWithoutDebug(), 3U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(AlgorithmsDepressionFill, LeavesASlopeAsItIs)
{
	const auto heights = tiltedRelief();

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = TiltedColumns, .rows = TiltedRows, .sinks = {}}));
	EXPECT_EQ(fill.raisedCount(), 0U);
	EXPECT_EQ(copyOf(fill.surface()), heights);
	EXPECT_EQ(fill.filledRelief().columns, TiltedColumns);
	EXPECT_EQ(fill.filledRelief().rows, TiltedRows);
}

TEST(AlgorithmsDepressionFill, RaisesABowlJustAboveItsRim)
{
	/* A rim at 10, a ring at 5 inside it, a bottom at 1. */
	const std::vector< float > heights{
		10.0F, 10.0F, 10.0F, 10.0F, 10.0F,
		10.0F,  5.0F,  5.0F,  5.0F, 10.0F,
		10.0F,  5.0F,  1.0F,  5.0F, 10.0F,
		10.0F,  5.0F,  5.0F,  5.0F, 10.0F,
		10.0F, 10.0F, 10.0F, 10.0F, 10.0F
	};

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = 5, .rows = 5, .sinks = {}}));

	const auto ring = stepAbove(10.0F);

	EXPECT_EQ(fill.raisedCount(), 9U);
	EXPECT_EQ(countAt(fill.surface(), {6, 7, 8, 11, 13, 16, 17, 18}, ring), 8U);
	EXPECT_EQ(fill.surface()[12], stepAbove(ring));
	EXPECT_EQ(countAt(fill.surface(), {0, 4, 10, 14, 20, 24}, 10.0F), 6U);
}

TEST(AlgorithmsDepressionFill, FillsABasinUpToItsLowestPass)
{
	/* A basin at 2 behind a wall at 9, with a pass at 6 towards the border at 0 on the right. */
	const std::vector< float > heights{
		9.0F, 9.0F, 9.0F, 9.0F, 9.0F, 9.0F,
		9.0F, 2.0F, 2.0F, 9.0F, 9.0F, 9.0F,
		9.0F, 2.0F, 2.0F, 6.0F, 3.0F, 0.0F,
		9.0F, 2.0F, 2.0F, 9.0F, 9.0F, 9.0F,
		9.0F, 9.0F, 9.0F, 9.0F, 9.0F, 9.0F
	};

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = 6, .rows = 5, .sinks = {}}));

	const auto first = stepAbove(6.0F);

	/* The pass and the cell below it keep their heights; the basin is raised just above the pass, not up to the wall:
	 * the cells beside the pass by one step of a float, the others by two. */
	EXPECT_EQ(fill.surface()[15], 6.0F);
	EXPECT_EQ(fill.surface()[16], 3.0F);
	EXPECT_EQ(fill.raisedCount(), 6U);
	EXPECT_EQ(countAt(fill.surface(), {8, 14, 20}, first), 3U);
	EXPECT_EQ(countAt(fill.surface(), {7, 13, 19}, stepAbove(first)), 3U);
}

TEST(AlgorithmsDepressionFill, ALowerSinkIsAnOutletInsideTheRelief)
{
	/* The same bowl, with its bottom given as a sink (a lake): nothing is left to fill. */
	const std::vector< float > heights{
		10.0F, 10.0F, 10.0F, 10.0F, 10.0F,
		10.0F,  5.0F,  5.0F,  5.0F, 10.0F,
		10.0F,  5.0F,  1.0F,  5.0F, 10.0F,
		10.0F,  5.0F,  5.0F,  5.0F, 10.0F,
		10.0F, 10.0F, 10.0F, 10.0F, 10.0F
	};
	std::vector< uint8_t > sinks(25, 0);
	sinks[12] = 1;

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = 5, .rows = 5, .sinks = sinks}));
	EXPECT_EQ(fill.raisedCount(), 0U);
	EXPECT_EQ(copyOf(fill.surface()), heights);
	EXPECT_EQ(fill.filledRelief(sinks).sinks.size(), 25U);

	/* A relief which is nothing but sinks. */
	const std::vector< uint8_t > everywhere(25, 1);

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = 5, .rows = 5, .sinks = everywhere}));
	EXPECT_EQ(fill.raisedCount(), 0U);
	EXPECT_EQ(copyOf(fill.surface()), heights);
}

TEST(AlgorithmsDepressionFill, AHigherSinkIsNoOutlet)
{
	std::vector< uint8_t > sinks(25, 0);
	sinks[12] = 1;

	/* A sink higher than the cells beside it: the level ring is raised from the border, the sink is not touched. */
	std::vector< float > island(25, 3.0F);
	island[12] = 8.0F;

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = island, .columns = 5, .rows = 5, .sinks = sinks}));
	EXPECT_EQ(fill.raisedCount(), 8U);
	EXPECT_EQ(fill.surface()[12], 8.0F);
	EXPECT_EQ(countAt(fill.surface(), {6, 7, 8, 11, 13, 16, 17, 18}, stepAbove(3.0F)), 8U);
	EXPECT_EQ(fill.surface()[0], 3.0F);

	/* A cell enclosed by sinks which are all higher: the flood does not reach it, it keeps its height. */
	const auto enclosed = enclosedCell();

	ASSERT_TRUE(fill.fill({.heights = enclosed.heights, .columns = 5, .rows = 5, .sinks = enclosed.sinks}));
	EXPECT_EQ(fill.raisedCount(), 0U);
	EXPECT_EQ(fill.surface()[12], 1.0F);
}

TEST(AlgorithmsDepressionFill, ALevelStretchClimbsFromItsOutlets)
{
	/* A single row at one height: every cell is on the border, nothing is raised. */
	const std::vector< float > row(7, 4.0F);

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = row, .columns = 7, .rows = 1, .sinks = {}}));
	EXPECT_EQ(fill.raisedCount(), 0U);

	/* A level square: one step of a float more at each ring from the border. */
	const std::vector< float > plateau(49, 4.0F);

	ASSERT_TRUE(fill.fill({.heights = plateau, .columns = 7, .rows = 7, .sinks = {}}));
	EXPECT_EQ(fill.raisedCount(), 25U);
	EXPECT_EQ(fill.surface()[8], stepAbove(4.0F));
	EXPECT_EQ(fill.surface()[16], stepAbove(stepAbove(4.0F)));
	EXPECT_EQ(fill.surface()[24], stepAbove(stepAbove(stepAbove(4.0F))));
}

TEST(AlgorithmsDepressionFill, TheLargestFloatHasNoStepAbove)
{
	const std::vector< float > heights(9, std::numeric_limits< float >::max());

	DepressionFill fill;

	ASSERT_TRUE(fill.fill({.heights = heights, .columns = 3, .rows = 3, .sinks = {}}));
	EXPECT_EQ(fill.raisedCount(), 0U);
	EXPECT_EQ(fill.surface()[4], std::numeric_limits< float >::max());
}

TEST(AlgorithmsDepressionFill, EveryCellOfARandomReliefHasAWayDown)
{
	const auto open = fillWide({});

	ASSERT_TRUE(open.accepted);
	EXPECT_EQ(open.census.lowered, 0U);
	EXPECT_EQ(open.census.movedOutlets, 0U);
	EXPECT_EQ(open.census.withoutAWayDown, 0U);
	EXPECT_EQ(open.census.raised, open.raisedCount);
	EXPECT_GT(open.census.raised, 0U);

	/* The same relief, the same surface. */
	EXPECT_EQ(fillWide({}).surface, open.surface);

	/* With a lake in its middle. */
	const auto lake = wideLake();
	const auto withLake = fillWide(lake);

	ASSERT_TRUE(withLake.accepted);
	EXPECT_EQ(withLake.census.lowered, 0U);
	EXPECT_EQ(withLake.census.movedOutlets, 0U);
	EXPECT_EQ(withLake.census.withoutAWayDown, 0U);
	EXPECT_EQ(withLake.census.raised, withLake.raisedCount);
	EXPECT_GT(withLake.census.raised, 0U);
	EXPECT_LT(withLake.census.raised, open.census.raised);
	EXPECT_EQ(fillWide(lake).surface, withLake.surface);
}
