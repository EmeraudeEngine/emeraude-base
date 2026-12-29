/*
 * src/Testing/test_AlgorithmsFlowAccumulation.cpp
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
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <numbers>
#include <random>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Algorithms/DepressionFill.hpp"
#include "Algorithms/FlowAccumulation.hpp"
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
	/** @brief The exponent which gives everything to the steepest neighbour. */
	constexpr auto SteepestOnly{std::numeric_limits< float >::infinity()};

	/** @brief The size of the slope. */
	constexpr uint32_t SlopeColumns{8};
	constexpr uint32_t SlopeRows{5};

	/** @brief The size of the funnel, and the cell at its bottom (column 5, row 8). */
	constexpr uint32_t FunnelColumns{17};
	constexpr uint32_t FunnelRows{13};
	constexpr size_t FunnelBottom{(8 * FunnelColumns) + 5};

	/** @brief The size of the random relief. */
	constexpr uint32_t WideColumns{96};
	constexpr uint32_t WideRows{64};

	/** @brief A slope which goes down along the columns only, by 3 at each one. */
	std::vector< float >
	slopeRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(SlopeColumns) * SlopeRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			heights[cell] = static_cast< float >(SlopeColumns - (cell % SlopeColumns)) * 3.0F;
		}

		return heights;
	}

	/** @brief A funnel: the height is the squared distance to the cell FunnelBottom. */
	std::vector< float >
	funnelRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(FunnelColumns) * FunnelRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			const auto cellRow = cell / FunnelColumns;
			const auto column = static_cast< float >(cell % FunnelColumns) - 5.0F;
			const auto row = static_cast< float >(cellRow) - 8.0F;

			heights[cell] = (column * column) + (row * row);
		}

		return heights;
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

	/** @brief Whether a cell gives its water: not a sink, and a lower cell around it. */
	bool
	gives (const ReliefView & relief, size_t cell) noexcept
	{
		auto found = false;

		if ( !relief.isSink(cell) )
		{
			relief.forEachNeighbour(cell, [&relief, &found, cell] (size_t neighbour, bool /*diagonal*/) noexcept {
				found = found || relief.heights[neighbour] < relief.heights[cell];
			});
		}

		return found;
	}

	/** @brief The water held by the cells which give nothing: the sinks, and the cells without a lower cell around. */
	double
	waterAtRest (const ReliefView & relief, std::span< const double > drained) noexcept
	{
		double total = 0.0;

		for ( size_t cell = 0; cell < drained.size(); ++cell )
		{
			total += gives(relief, cell) ? 0.0 : drained[cell];
		}

		return total;
	}

	/** @brief How many cells do not hold exactly an amount of water. */
	size_t
	countNot (std::span< const double > drained, double amount) noexcept
	{
		return static_cast< size_t >(std::ranges::count_if(drained, [amount] (double water) noexcept {
			return water != amount;
		}));
	}

	/** @brief On the slope: how many cells do not hold exactly the water of their own row above them. */
	size_t
	cellsOffTheirRow (std::span< const double > drained) noexcept
	{
		size_t count = 0;

		for ( size_t cell = 0; cell < drained.size(); ++cell )
		{
			count += drained[cell] == static_cast< double >((cell % SlopeColumns) + 1) ? 0U : 1U;
		}

		return count;
	}

	/** @brief On the slope: the largest gap between the water of a column and the water of every column above it. */
	double
	largestColumnGap (std::span< const double > drained) noexcept
	{
		double largest = 0.0;

		for ( size_t column = 0; column < SlopeColumns; ++column )
		{
			double total = 0.0;

			for ( size_t row = 0; row < SlopeRows; ++row )
			{
				total += drained[(row * SlopeColumns) + column];
			}

			largest = std::max(largest, std::abs(total - static_cast< double >((column + 1) * SlopeRows)));
		}

		return largest;
	}

	/** @brief What an exponent gives on the slope. */
	struct OnSlope final
	{
		double columnGap{0.0};
		double middleOfLastColumn{0.0};
		double endOfLastColumn{0.0};
		bool accepted{false};
	};

	OnSlope
	onSlope (float exponent)
	{
		const auto heights = slopeRelief();

		FlowAccumulation flow;
		OnSlope result;

		result.accepted = flow.accumulate({.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, exponent);

		if ( result.accepted )
		{
			result.columnGap = largestColumnGap(flow.drained());
			result.middleOfLastColumn = flow.drained()[(2 * SlopeColumns) + (SlopeColumns - 1)];
			result.endOfLastColumn = flow.drained()[SlopeColumns - 1];
		}

		return result;
	}

	/** @brief What an exponent gives in the funnel: the water at its bottom and at its farthest corner. */
	struct InFunnel final
	{
		double bottom{0.0};
		double corner{0.0};
		bool accepted{false};
	};

	InFunnel
	inFunnel (float exponent)
	{
		const auto heights = funnelRelief();

		FlowAccumulation flow;
		InFunnel result;

		result.accepted = flow.accumulate({.heights = heights, .columns = FunnelColumns, .rows = FunnelRows, .sinks = {}}, exponent);

		if ( result.accepted )
		{
			result.bottom = flow.drained()[FunnelBottom];
			result.corner = flow.drained().back();
		}

		return result;
	}

	/** @brief How many cells of a level relief end with something else than their own unit; every cell when refused. */
	size_t
	movedOnALevelRelief (float exponent)
	{
		const std::vector< float > heights(30, 7.0F);

		FlowAccumulation flow;

		return flow.accumulate({.heights = heights, .columns = 6, .rows = 5, .sinks = {}}, exponent) ? countNot(flow.drained(), 1.0) : heights.size();
	}

	/** @brief A cell one step of a float above five cells, and far above the three cells of the last row. */
	std::vector< float >
	stepAndCliff ()
	{
		const auto above = std::nextafter(1000.0F, 2000.0F);

		return {
			1000.0F, 1000.0F, 1000.0F,
			1000.0F, above, 1000.0F,
			-1.0e30F, -1.0e30F, -1.0e30F
		};
	}

	/** @brief What an exponent gives on the step and the cliff. */
	struct OnCliff final
	{
		double atRest{0.0};
		double lastRow{0.0};
		double aboveTheStep{0.0};
		size_t notFinite{0};
		bool accepted{false};
	};

	OnCliff
	onCliff (float exponent)
	{
		const auto heights = stepAndCliff();
		const ReliefView relief{.heights = heights, .columns = 3, .rows = 3, .sinks = {}};

		FlowAccumulation flow;
		OnCliff result;

		result.accepted = flow.accumulate(relief, exponent);

		if ( result.accepted )
		{
			const auto drained = flow.drained();

			result.atRest = waterAtRest(relief, drained);
			result.lastRow = drained[6] + drained[7] + drained[8];
			result.aboveTheStep = drained[1];
			result.notFinite = static_cast< size_t >(std::ranges::count_if(drained, [] (double water) noexcept {
				return !std::isfinite(water);
			}));
		}

		return result;
	}

	/** @brief What an exponent gives on the random relief with its lake, filled first or not. */
	struct OnWide final
	{
		double atRest{0.0}; /**< The water of the cells which give nothing. */
		size_t belowOne{0}; /**< Cells which hold less than their own unit. */
		size_t keptInside{0}; /**< Cells which give nothing and are neither a sink nor on the border. */
		bool accepted{false};
		bool sameAgain{false}; /**< A second object gives the same numbers. */
	};

	OnWide
	onWide (float exponent, bool filledFirst)
	{
		const auto heights = wideRelief();
		const auto sinks = wideLake();

		DepressionFill fill;
		ReliefView relief{.heights = heights, .columns = WideColumns, .rows = WideRows, .sinks = sinks};
		OnWide result;

		if ( filledFirst )
		{
			if ( !fill.fill(relief) )
			{
				return result;
			}

			relief = fill.filledRelief(sinks);
		}

		FlowAccumulation flow;
		FlowAccumulation again;

		result.accepted = flow.accumulate(relief, exponent) && again.accumulate(relief, exponent);

		if ( !result.accepted )
		{
			return result;
		}

		const auto drained = flow.drained();

		result.atRest = waterAtRest(relief, drained);
		result.sameAgain = std::ranges::equal(drained, again.drained());

		for ( size_t cell = 0; cell < drained.size(); ++cell )
		{
			result.belowOne += drained[cell] < 1.0 ? 1U : 0U;
			result.keptInside += !relief.isSink(cell) && !relief.isOnBorder(cell) && !gives(relief, cell) ? 1U : 0U;
		}

		return result;
	}
}

TEST(AlgorithmsFlowAccumulation, RefusesWhatItCannotRead)
{
	Testing::DiagnosticsCapture diagnosticsCapture;

	const std::vector< float > heights(12, 1.0F);
	std::vector< float > broken(12, 1.0F);
	broken[5] = std::numeric_limits< float >::infinity();

	FlowAccumulation flow;

	ASSERT_TRUE(flow.accumulate({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, 4.0F));
	EXPECT_EQ(flow.drained().size(), 12U);

	/* A refusal forgets the result of before. */
	EXPECT_FALSE(flow.accumulate({.heights = heights, .columns = 4, .rows = 4, .sinks = {}}, 4.0F));
	EXPECT_TRUE(flow.drained().empty());
	EXPECT_FALSE(flow.accumulate({}, 4.0F));
	EXPECT_FALSE(flow.accumulate({.heights = broken, .columns = 4, .rows = 3, .sinks = {}}, 4.0F));
	EXPECT_FALSE(flow.accumulate({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, -0.5F));
	EXPECT_FALSE(flow.accumulate({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, std::numeric_limits< float >::quiet_NaN()));
	EXPECT_TRUE(flow.drained().empty());

	/* The two ends of the range are accepted. */
	EXPECT_TRUE(flow.accumulate({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, 0.0F));
	EXPECT_TRUE(flow.accumulate({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, SteepestOnly));

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(Severity::Error, FlowAccumulation::ClassId), 5U);
	EXPECT_EQ(captured.countWithoutDebug(), 5U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(AlgorithmsFlowAccumulation, NothingMovesOnALevelRelief)
{
	EXPECT_EQ(movedOnALevelRelief(0.0F), 0U);
	EXPECT_EQ(movedOnALevelRelief(FlowAccumulation::FreemanExponent), 0U);
	EXPECT_EQ(movedOnALevelRelief(4.0F), 0U);
	EXPECT_EQ(movedOnALevelRelief(SteepestOnly), 0U);
}

TEST(AlgorithmsFlowAccumulation, TheSteepestNeighbourAloneDrawsStraightLinesDownASlope)
{
	const auto heights = slopeRelief();

	FlowAccumulation flow;

	/* The straight step is steeper than the two diagonal ones: each row keeps its own water. */
	ASSERT_TRUE(flow.accumulate({.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, SteepestOnly));
	EXPECT_EQ(cellsOffTheirRow(flow.drained()), 0U);
	EXPECT_EQ(flow.drained()[SlopeColumns - 1], 8.0);
}

TEST(AlgorithmsFlowAccumulation, ASmallerExponentSpreadsTheWaterAndLosesNone)
{
	/* Each column holds the water of every column above it, whatever the way it was shared between the rows; and the rows
	 * exchange water: the middle of the last column holds more than a row alone would bring, its ends less. */
	const auto equalShares = onSlope(0.0F);

	ASSERT_TRUE(equalShares.accepted);
	EXPECT_LT(equalShares.columnGap, 1.0e-9);
	EXPECT_GT(equalShares.middleOfLastColumn, 8.0);
	EXPECT_LT(equalShares.endOfLastColumn, 8.0);

	const auto freeman = onSlope(FlowAccumulation::FreemanExponent);

	ASSERT_TRUE(freeman.accepted);
	EXPECT_LT(freeman.columnGap, 1.0e-9);
	EXPECT_GT(freeman.middleOfLastColumn, 8.0);
	EXPECT_LT(freeman.endOfLastColumn, 8.0);

	const auto narrow = onSlope(4.0F);

	ASSERT_TRUE(narrow.accepted);
	EXPECT_LT(narrow.columnGap, 1.0e-9);
	EXPECT_GT(narrow.middleOfLastColumn, 8.0);
	EXPECT_LT(narrow.endOfLastColumn, 8.0);

	/* The larger the exponent, the less the ends lose. */
	EXPECT_LT(equalShares.endOfLastColumn, freeman.endOfLastColumn);
	EXPECT_LT(freeman.endOfLastColumn, narrow.endOfLastColumn);
}

TEST(AlgorithmsFlowAccumulation, TheSharesFollowTheSlopes)
{
	const auto heights = slopeRelief();

	FlowAccumulation flow;

	/* Exponent 1: the straight step weighs 1, each diagonal one 1 / sqrt(2). The second column, middle row, holds its own
	 * unit, the straight share of the cell on its left and a diagonal share of the two cells of the first column on the
	 * rows beside, which have three lower cells around as the middle one has. */
	ASSERT_TRUE(flow.accumulate({.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, 1.0F));

	const auto straight = 1.0 / (1.0 + std::numbers::sqrt2);
	const auto diagonal = (1.0 - straight) / 2.0;

	EXPECT_NEAR(flow.drained()[(2 * SlopeColumns) + 1], 1.0 + straight + (2.0 * diagonal), 1.0e-6);

	/* The first row has two lower cells around only: its second cell holds its own unit, the straight share of the corner
	 * and the diagonal share of the cell below the corner. */
	const auto cornerStraight = 1.0 / (1.0 + (1.0 / std::numbers::sqrt2));

	EXPECT_NEAR(flow.drained()[1], 1.0 + cornerStraight + diagonal, 1.0e-6);
}

TEST(AlgorithmsFlowAccumulation, EverythingReachesTheOnlyBottom)
{
	constexpr auto Everything{static_cast< double >(FunnelColumns * FunnelRows)};

	const auto equalShares = inFunnel(0.0F);

	ASSERT_TRUE(equalShares.accepted);
	EXPECT_NEAR(equalShares.bottom, Everything, 1.0e-9);
	EXPECT_EQ(equalShares.corner, 1.0);

	const auto freeman = inFunnel(FlowAccumulation::FreemanExponent);

	ASSERT_TRUE(freeman.accepted);
	EXPECT_NEAR(freeman.bottom, Everything, 1.0e-9);
	EXPECT_EQ(freeman.corner, 1.0);

	const auto narrow = inFunnel(12.5F);

	ASSERT_TRUE(narrow.accepted);
	EXPECT_NEAR(narrow.bottom, Everything, 1.0e-9);
	EXPECT_EQ(narrow.corner, 1.0);

	const auto steepest = inFunnel(SteepestOnly);

	ASSERT_TRUE(steepest.accepted);
	EXPECT_NEAR(steepest.bottom, Everything, 1.0e-9);
	EXPECT_EQ(steepest.corner, 1.0);
}

TEST(AlgorithmsFlowAccumulation, ASinkTakesTheWaterAndGivesNothing)
{
	const auto heights = slopeRelief();
	std::vector< uint8_t > sinks(heights.size(), 0);

	/* A sink on the middle row, at the fourth column. */
	sinks[(2 * SlopeColumns) + 3] = 1;

	FlowAccumulation flow;

	ASSERT_TRUE(flow.accumulate({.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = sinks}, SteepestOnly));

	/* It holds the three cells above it and itself; the row starts again from 1 after it. */
	EXPECT_EQ(flow.drained()[(2 * SlopeColumns) + 3], 4.0);
	EXPECT_EQ(flow.drained()[(2 * SlopeColumns) + 4], 1.0);
	EXPECT_EQ(flow.drained()[(2 * SlopeColumns) + 7], 4.0);

	/* The other rows did not notice. */
	EXPECT_EQ(flow.drained()[SlopeColumns + 7], 8.0);
}

TEST(AlgorithmsFlowAccumulation, AVerySmallSlopeBesideACliffSharesWithoutDividingByZero)
{
	/* Equal shares: the centre gives an eighth of its unit to each cell around; the two ends of its row pass theirs down;
	 * the first row, which has no lower cell around, keeps what it got. Nothing is created nor lost. */
	const auto equalShares = onCliff(0.0F);

	ASSERT_TRUE(equalShares.accepted);
	EXPECT_EQ(equalShares.notFinite, 0U);
	EXPECT_NEAR(equalShares.atRest, 9.0, 1.0e-9);
	EXPECT_NEAR(equalShares.lastRow, 5.625, 1.0e-9);
	EXPECT_NEAR(equalShares.aboveTheStep, 1.125, 1.0e-9);

	/* A large exponent: beside a drop of 1e30, a step of a float weighs nothing. The last row takes the whole unit. */
	const auto narrow = onCliff(40.0F);

	ASSERT_TRUE(narrow.accepted);
	EXPECT_EQ(narrow.notFinite, 0U);
	EXPECT_NEAR(narrow.atRest, 9.0, 1.0e-9);
	EXPECT_NEAR(narrow.lastRow, 6.0, 1.0e-9);
	EXPECT_EQ(narrow.aboveTheStep, 1.0);

	const auto steepest = onCliff(SteepestOnly);

	ASSERT_TRUE(steepest.accepted);
	EXPECT_EQ(steepest.notFinite, 0U);
	EXPECT_NEAR(steepest.atRest, 9.0, 1.0e-9);
	EXPECT_NEAR(steepest.lastRow, 6.0, 1.0e-9);
}

TEST(AlgorithmsFlowAccumulation, OnAFilledReliefAllTheWaterLeavesByTheBorderOrASink)
{
	constexpr auto Everything{static_cast< double >(WideColumns * WideRows)};

	/* Nothing is created nor lost, no cell inside keeps its water, and a second object gives the same numbers. */
	const auto freeman = onWide(FlowAccumulation::FreemanExponent, true);

	ASSERT_TRUE(freeman.accepted);
	EXPECT_NEAR(freeman.atRest, Everything, 1.0e-6);
	EXPECT_EQ(freeman.belowOne, 0U);
	EXPECT_EQ(freeman.keptInside, 0U);
	EXPECT_TRUE(freeman.sameAgain);

	const auto narrow = onWide(4.0F, true);

	ASSERT_TRUE(narrow.accepted);
	EXPECT_NEAR(narrow.atRest, Everything, 1.0e-6);
	EXPECT_EQ(narrow.belowOne, 0U);
	EXPECT_EQ(narrow.keptInside, 0U);
	EXPECT_TRUE(narrow.sameAgain);

	const auto steepest = onWide(SteepestOnly, true);

	ASSERT_TRUE(steepest.accepted);
	EXPECT_NEAR(steepest.atRest, Everything, 1.0e-6);
	EXPECT_EQ(steepest.belowOne, 0U);
	EXPECT_EQ(steepest.keptInside, 0U);
	EXPECT_TRUE(steepest.sameAgain);

	/* Without the fill, the water stops in the depressions: nothing is lost either, but cells inside keep it. */
	const auto raw = onWide(4.0F, false);

	ASSERT_TRUE(raw.accepted);
	EXPECT_NEAR(raw.atRest, Everything, 1.0e-6);
	EXPECT_GT(raw.keptInside, 0U);
}
