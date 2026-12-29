/*
 * src/Testing/test_AlgorithmsStreamCourses.cpp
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
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ranges>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Algorithms/DepressionFill.hpp"
#include "Algorithms/FlowAccumulation.hpp"
#include "Algorithms/ReliefView.hpp"
#include "Algorithms/StreamCourses.hpp"
#include "DiagnosticsCapture.hpp"
#include "Logging/Severity.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::Algorithms;

/* NOTE: The bodies of these tests hold assertions only, and the helpers which walk a relief hold none: how clang-tidy
 * counts a GoogleTest assertion (docs/static-analysis-ledger.md). */

namespace
{
	/** @brief The exponent which gives everything to the steepest neighbour. */
	constexpr auto SteepestOnly{std::numeric_limits< float >::infinity()};

	/** @brief The size of the slopes. */
	constexpr uint32_t SlopeColumns{8};
	constexpr uint32_t SlopeRows{5};

	/** @brief The size of the valley, and the column of its talweg. */
	constexpr uint32_t ValleyColumns{9};
	constexpr uint32_t ValleyRows{6};
	constexpr size_t ValleyTalweg{4};

	/** @brief The size of the rough relief, and what a cell must drain there to start a stretch. */
	constexpr uint32_t RoughColumns{48};
	constexpr uint32_t RoughRows{40};
	constexpr double RoughThreshold{6.0};

	/** @brief What a cell of the fan must drain to start a stretch: the axis does above the mouth, not far below it. */
	constexpr double FanThreshold{60.0};

	/** @brief The first cell of the row of the slope which carries the course of slopeCourse(). */
	constexpr uint32_t SlopeCourseRow{2 * SlopeColumns};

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

	/** @brief A slope which goes down towards the first row and the first column, by 1 at each step. */
	std::vector< float >
	diagonalRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(SlopeColumns) * SlopeRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			const size_t row = cell / SlopeColumns;

			heights[cell] = static_cast< float >((cell % SlopeColumns) + row);
		}

		return heights;
	}

	/** @brief A valley: steep sides towards the column ValleyTalweg, which goes gently down the rows. No two slopes around a cell are equal. */
	std::vector< float >
	valleyRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(ValleyColumns) * ValleyRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			const auto column = cell % ValleyColumns;
			const size_t row = cell / ValleyColumns;
			const auto fromTalweg = column > ValleyTalweg ? column - ValleyTalweg : ValleyTalweg - column;

			heights[cell] = static_cast< float >((fromTalweg * 10) + (ValleyRows - 1 - row));
		}

		return heights;
	}

	/** @brief A rough relief of pits and bumps, from whole numbers only: the same everywhere, many equal heights. */
	std::vector< float >
	roughRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(RoughColumns) * RoughRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			const size_t row = cell / RoughColumns;

			heights[cell] = static_cast< float >((((cell % RoughColumns) * 37) + (row * 91)) % 53);
		}

		return heights;
	}

	/** @brief The size of the fan, the column of its axis and the row where its valley opens. */
	constexpr uint32_t FanColumns{21};
	constexpr uint32_t FanRows{16};
	constexpr size_t FanAxis{10};
	constexpr size_t FanMouth{8};

	/**
	 * @brief A valley which opens on a rounded ridge: above the mouth the water gathers on the axis, below it a shared
	 * water spreads to both sides, and the axis drains less and less.
	 */
	std::vector< float >
	fanRelief ()
	{
		std::vector< float > heights(static_cast< size_t >(FanColumns) * FanRows);

		for ( size_t cell = 0; cell < heights.size(); ++cell )
		{
			const auto column = cell % FanColumns;
			const size_t row = cell / FanColumns;
			const auto fromAxis = column > FanAxis ? column - FanAxis : FanAxis - column;
			const auto fall = (FanRows - 1 - row) * 10;

			/* Whole numbers: 100 keeps the lowest corner at 0. */
			heights[cell] = static_cast< float >(row < FanMouth ? 100 + fall + (fromAxis * 10) : 100 + fall - (fromAxis * fromAxis));
		}

		return heights;
	}

	/** @brief A lake in the middle of the rough relief: 8 cells by 6. */
	std::vector< uint8_t >
	roughLake ()
	{
		std::vector< uint8_t > sinks(static_cast< size_t >(RoughColumns) * RoughRows, 0);

		for ( size_t row = 17; row < 23; ++row )
		{
			for ( size_t column = 20; column < 28; ++column )
			{
				sinks[(row * RoughColumns) + column] = 1;
			}
		}

		return sinks;
	}

	/** @brief What the stretches of a relief are, counted. */
	struct Census final
	{
		size_t count{0}; /**< The stretches. */
		size_t notByTheStep{0}; /**< Stretches which do not end at the cell they start from plus the step asked. */
		size_t notLower{0}; /**< Stretches which do not end at a strictly lower cell. */
		size_t fromASink{0}; /**< Stretches which start from a sink. */
		size_t intoASink{0}; /**< Stretches which end at a sink. */
		size_t underfed{0}; /**< Stretches which carry less than the threshold, or less than their own cell drains when it begins a course. */
		size_t unordered{0}; /**< Stretches which do not start from a cell after the one of the stretch before. */
		size_t cutShort{0}; /**< Stretches which end at a cell which starts none although a cell around it is lower. */
		size_t narrowing{0}; /**< Stretches which carry more than the stretch which starts where they end. */
		bool accepted{false};
	};

	/** @brief Whether a cell around a cell is lower. */
	bool
	hasLower (const ReliefView & relief, size_t cell) noexcept
	{
		auto found = false;

		relief.forEachNeighbour(cell, [&relief, &found, cell] (size_t neighbour, bool /*diagonal*/) noexcept {
			found = found || relief.heights[neighbour] < relief.heights[cell];
		});

		return found;
	}

	/** @brief Whether a stretch starts from a cell. */
	bool
	startsAt (std::span< const StreamCourses::Reach > reaches, uint32_t cell) noexcept
	{
		return std::ranges::any_of(reaches, [cell] (const StreamCourses::Reach & reach) noexcept {
			return reach.from == cell;
		});
	}

	/** @brief What the stretch which starts from a cell carries; -1 when none starts there. */
	double
	carriedFrom (std::span< const StreamCourses::Reach > reaches, uint32_t cell) noexcept
	{
		const auto found = std::ranges::find_if(reaches, [cell] (const StreamCourses::Reach & reach) noexcept {
			return reach.from == cell;
		});

		return found != reaches.end() ? found->carried : -1.0;
	}

	/** @brief What is traced, and the step every stretch is expected to make. */
	struct Traced final
	{
		ReliefView relief;
		std::span< const double > drained;
		double threshold{0.0};
		int64_t step{0}; /**< The index of the cell a stretch ends at, minus the index of the one it starts from. */
	};

	/** @brief Counts one stretch into a census. */
	void
	countReach (Census & census, const Traced & traced, std::span< const StreamCourses::Reach > reaches, size_t index) noexcept
	{
		const auto & relief = traced.relief;
		const auto & reach = reaches[index];

		++census.count;
		census.notByTheStep += static_cast< int64_t >(reach.to) == static_cast< int64_t >(reach.from) + traced.step ? 0U : 1U;
		census.notLower += relief.heights[reach.to] < relief.heights[reach.from] ? 0U : 1U;
		census.fromASink += relief.isSink(reach.from) ? 1U : 0U;
		census.intoASink += relief.isSink(reach.to) ? 1U : 0U;
		census.underfed += reach.carried < traced.threshold || ( traced.drained[reach.from] >= traced.threshold && reach.carried < traced.drained[reach.from] ) ? 1U : 0U;
		census.unordered += index == 0 || reaches[index - 1].from < reach.from ? 0U : 1U;
		census.cutShort += relief.isSink(reach.to) || startsAt(reaches, reach.to) || !hasLower(relief, reach.to) ? 0U : 1U;
		census.narrowing += startsAt(reaches, reach.to) && carriedFrom(reaches, reach.to) < reach.carried ? 1U : 0U;
	}

	/** @brief Traces a relief and counts its stretches. */
	Census
	census (const Traced & traced)
	{
		StreamCourses courses;
		Census result;

		result.accepted = courses.trace(traced.relief, traced.drained, traced.threshold);

		const auto reaches = courses.reaches();

		for ( size_t index = 0; index < reaches.size(); ++index )
		{
			countReach(result, traced, reaches, index);
		}

		return result;
	}

	/** @brief The valley, its water followed towards the steepest neighbour alone, traced from a threshold. */
	Census
	valleyCensus (double threshold)
	{
		const auto heights = valleyRelief();
		const ReliefView relief{.heights = heights, .columns = ValleyColumns, .rows = ValleyRows, .sinks = {}};

		FlowAccumulation flow;

		if ( !flow.accumulate(relief, SteepestOnly) )
		{
			return {};
		}

		return census({.relief = relief, .drained = flow.drained(), .threshold = threshold, .step = static_cast< int64_t >(ValleyColumns)});
	}

	/** @brief The fan, its water shared with an exponent, traced from a threshold the axis falls under below the mouth. */
	Census
	fanCensus (float exponent)
	{
		const auto heights = fanRelief();
		const ReliefView relief{.heights = heights, .columns = FanColumns, .rows = FanRows, .sinks = {}};

		FlowAccumulation flow;

		if ( !flow.accumulate(relief, exponent) )
		{
			return {};
		}

		return census({.relief = relief, .drained = flow.drained(), .threshold = FanThreshold, .step = 0});
	}

	/** @brief The stretches of one row of the slope, of which three cells alone drain something. */
	std::vector< StreamCourses::Reach >
	slopeCourse ()
	{
		const auto heights = slopeRelief();
		std::vector< double > drained(heights.size(), 0.0);
		drained[SlopeCourseRow + 1] = 9.0;
		drained[SlopeCourseRow + 4] = 20.0;
		drained[SlopeCourseRow + 5] = 7.0;

		StreamCourses courses;

		if ( !courses.trace({.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, drained, 5.0) )
		{
			return {};
		}

		return {courses.reaches().begin(), courses.reaches().end()};
	}

	/** @brief The rough relief with its lake, filled, its water shared with an exponent, traced from RoughThreshold. */
	Census
	roughCensus (float exponent)
	{
		const auto heights = roughRelief();
		const auto sinks = roughLake();

		DepressionFill fill;

		if ( !fill.fill({.heights = heights, .columns = RoughColumns, .rows = RoughRows, .sinks = sinks}) )
		{
			return {};
		}

		const auto relief = fill.filledRelief(sinks);

		FlowAccumulation flow;

		if ( !flow.accumulate(relief, exponent) )
		{
			return {};
		}

		return census({.relief = relief, .drained = flow.drained(), .threshold = RoughThreshold, .step = 0});
	}
}

TEST(AlgorithmsStreamCourses, RefusesWhatItCannotRead)
{
	Testing::DiagnosticsCapture diagnosticsCapture;

	const std::vector< float > heights(12, 1.0F);
	std::vector< float > broken(12, 1.0F);
	broken[5] = std::numeric_limits< float >::infinity();
	const std::vector< double > drained(12, 1.0);
	const std::vector< double > tooFew(11, 1.0);

	const auto slope = slopeRelief();
	const std::vector< double > slopeDrained(slope.size(), 1.0);

	StreamCourses courses;

	ASSERT_TRUE(courses.trace({.heights = slope, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, slopeDrained, 0.0));
	EXPECT_EQ(courses.reaches().size(), 35U);

	/* A refusal forgets the result of before. */
	EXPECT_FALSE(courses.trace({.heights = heights, .columns = 4, .rows = 4, .sinks = {}}, drained, 0.0));
	EXPECT_TRUE(courses.reaches().empty());
	EXPECT_FALSE(courses.trace({}, drained, 0.0));
	EXPECT_FALSE(courses.trace({.heights = broken, .columns = 4, .rows = 3, .sinks = {}}, drained, 0.0));
	EXPECT_FALSE(courses.trace({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, tooFew, 0.0));
	EXPECT_FALSE(courses.trace({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, drained, -1.0));
	EXPECT_FALSE(courses.trace({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, drained, std::numeric_limits< double >::quiet_NaN()));
	EXPECT_TRUE(courses.reaches().empty());

	/* A level relief and a threshold nothing reaches are accepted: no stretch. */
	EXPECT_TRUE(courses.trace({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, drained, 0.0));
	EXPECT_TRUE(courses.reaches().empty());
	EXPECT_TRUE(courses.trace({.heights = heights, .columns = 4, .rows = 3, .sinks = {}}, drained, std::numeric_limits< double >::infinity()));
	EXPECT_TRUE(courses.reaches().empty());

	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(Severity::Error, StreamCourses::ClassId), 6U);
	EXPECT_EQ(captured.countWithoutDebug(), 6U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(AlgorithmsStreamCourses, DownASlopeEveryCellGoesToTheNextColumn)
{
	const auto heights = slopeRelief();
	const std::vector< double > drained(heights.size(), 1.0);

	const auto result = census({.relief = {.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, .drained = drained, .threshold = 0.0, .step = 1});

	ASSERT_TRUE(result.accepted);
	/* The cells of the last column have no lower cell around: they start nothing. */
	EXPECT_EQ(result.count, static_cast< size_t >(SlopeRows) * (SlopeColumns - 1));
	EXPECT_EQ(result.notByTheStep, 0U);
	EXPECT_EQ(result.notLower, 0U);
	EXPECT_EQ(result.underfed, 0U);
	EXPECT_EQ(result.unordered, 0U);
	EXPECT_EQ(result.cutShort, 0U);
}

TEST(AlgorithmsStreamCourses, ADiagonalStepWinsWhenItIsTheSteepest)
{
	const auto heights = diagonalRelief();
	const std::vector< double > drained(heights.size(), 1.0);

	/* Inside, a drop of 2 over a diagonal step is steeper than a drop of 1 over a straight one. */
	const auto result = census({.relief = {.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, .drained = drained, .threshold = 0.0, .step = -static_cast< int64_t >(SlopeColumns) - 1});

	ASSERT_TRUE(result.accepted);
	/* Every cell but the lowest one has a lower cell; those of the first row and of the first column have no diagonal one. */
	EXPECT_EQ(result.count, (static_cast< size_t >(SlopeRows) * SlopeColumns) - 1);
	EXPECT_EQ(result.notByTheStep, static_cast< size_t >(SlopeRows) + SlopeColumns - 2);
	EXPECT_EQ(result.notLower, 0U);
	EXPECT_EQ(result.cutShort, 0U);
}

TEST(AlgorithmsStreamCourses, OfTwoEqualSlopesTheFirstCellAroundIsKept)
{
	/* A bump: four straight steps with the same drop, four diagonal ones which are gentler. */
	const std::vector< float > heights{
		0.0F, 0.0F, 0.0F,
		0.0F, 1.0F, 0.0F,
		0.0F, 0.0F, 0.0F
	};
	const std::vector< double > drained(9, 1.0);

	StreamCourses courses;

	ASSERT_TRUE(courses.trace({.heights = heights, .columns = 3, .rows = 3, .sinks = {}}, drained, 0.0));
	ASSERT_EQ(courses.reaches().size(), 1U);
	EXPECT_EQ(courses.reaches().front().from, 4U);
	EXPECT_EQ(courses.reaches().front().to, 1U);
	EXPECT_EQ(courses.reaches().front().carried, 1.0);
}

TEST(AlgorithmsStreamCourses, ACourseBeginsWhereACellDrainsEnough)
{
	/* The talweg alone drains 9 cells or more: one stretch per row but the last, each to the row below. */
	const auto talweg = valleyCensus(5.0);

	ASSERT_TRUE(talweg.accepted);
	EXPECT_EQ(talweg.count, static_cast< size_t >(ValleyRows) - 1);
	EXPECT_EQ(talweg.notByTheStep, 0U);
	EXPECT_EQ(talweg.underfed, 0U);
	EXPECT_EQ(talweg.cutShort, 0U);

	/* From 3 cells: two cells of each side join the talweg in every row, and no course stops before the last row. */
	const auto withSides = valleyCensus(3.0);

	ASSERT_TRUE(withSides.accepted);
	EXPECT_EQ(withSides.count, (static_cast< size_t >(ValleyRows) * 4) + ValleyRows - 1);
	EXPECT_EQ(withSides.notLower, 0U);
	EXPECT_EQ(withSides.underfed, 0U);
	EXPECT_EQ(withSides.unordered, 0U);
	EXPECT_EQ(withSides.cutShort, 0U);

	/* Nothing drains that much. */
	const auto none = valleyCensus(1000.0);

	ASSERT_TRUE(none.accepted);
	EXPECT_EQ(none.count, 0U);
}

TEST(AlgorithmsStreamCourses, ASinkStartsNoStretchAndMayEndOne)
{
	const auto heights = slopeRelief();
	const std::vector< double > drained(heights.size(), 1.0);
	std::vector< uint8_t > sinks(heights.size(), 0);

	for ( size_t row = 0; row < SlopeRows; ++row )
	{
		sinks[(row * SlopeColumns) + 4] = 1;
	}

	const auto result = census({.relief = {.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = sinks}, .drained = drained, .threshold = 0.0, .step = 1});

	ASSERT_TRUE(result.accepted);
	EXPECT_EQ(result.count, static_cast< size_t >(SlopeRows) * (SlopeColumns - 2));
	EXPECT_EQ(result.fromASink, 0U);
	EXPECT_EQ(result.intoASink, static_cast< size_t >(SlopeRows));
	EXPECT_EQ(result.notByTheStep, 0U);
	EXPECT_EQ(result.cutShort, 0U);
}

TEST(AlgorithmsStreamCourses, AValueWhichIsNotANumberIsBelowEveryThreshold)
{
	const auto heights = slopeRelief();
	std::vector< double > drained(heights.size(), 1.0);
	/* The first cell of two rows, which nothing feeds, and a cell further down a third row. */
	drained[0] = std::numeric_limits< double >::quiet_NaN();
	drained[SlopeColumns] = std::numeric_limits< double >::quiet_NaN();
	drained[SlopeCourseRow + 4] = std::numeric_limits< double >::quiet_NaN();

	StreamCourses courses;

	ASSERT_TRUE(courses.trace({.heights = heights, .columns = SlopeColumns, .rows = SlopeRows, .sinks = {}}, drained, 0.0));
	EXPECT_EQ(courses.reaches().size(), (static_cast< size_t >(SlopeRows) * (SlopeColumns - 1)) - 2);
	EXPECT_FALSE(startsAt(courses.reaches(), 0));
	EXPECT_FALSE(startsAt(courses.reaches(), SlopeColumns));
	EXPECT_TRUE(startsAt(courses.reaches(), 1));
	/* It begins no course, and carries the one which reaches it: a number. */
	EXPECT_EQ(carriedFrom(courses.reaches(), SlopeCourseRow + 4), 1.0);
}

TEST(AlgorithmsStreamCourses, OnAFilledReliefEveryStretchGoesStrictlyDown)
{
	/* The water shared between several cells, then given to the steepest one alone. */
	const auto shared = roughCensus(4.0F);

	ASSERT_TRUE(shared.accepted);
	EXPECT_GT(shared.count, 0U);
	EXPECT_EQ(shared.notLower, 0U);
	EXPECT_EQ(shared.fromASink, 0U);
	EXPECT_EQ(shared.underfed, 0U);
	EXPECT_EQ(shared.unordered, 0U);
	EXPECT_EQ(shared.cutShort, 0U);

	const auto steepest = roughCensus(SteepestOnly);

	ASSERT_TRUE(steepest.accepted);
	EXPECT_GT(steepest.count, 0U);
	EXPECT_EQ(steepest.notLower, 0U);
	EXPECT_EQ(steepest.fromASink, 0U);
	EXPECT_EQ(steepest.underfed, 0U);
	EXPECT_EQ(steepest.unordered, 0U);
}

TEST(AlgorithmsStreamCourses, ACourseBegunGoesDownToTheEnd)
{
	/* One row of the slope: 9 at its second cell, 20 at its fifth, 7 at its sixth, nothing elsewhere; from 5. */
	const auto reaches = slopeCourse();

	/* From the second cell to the last but one: the last has no lower cell around. */
	ASSERT_EQ(reaches.size(), static_cast< size_t >(SlopeColumns) - 2);
	EXPECT_EQ(reaches.front().from, SlopeCourseRow + 1);
	EXPECT_EQ(reaches.back().to, SlopeCourseRow + SlopeColumns - 1);

	/* The cells which drain nothing carry what came from above; a cell which drains less than came carries what came. */
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow), -1.0);
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow + 1), 9.0);
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow + 2), 9.0);
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow + 3), 9.0);
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow + 4), 20.0);
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow + 5), 20.0);
	EXPECT_EQ(carriedFrom(reaches, SlopeCourseRow + 6), 20.0);
}

TEST(AlgorithmsStreamCourses, AWaterWhichSpreadsDoesNotCutItsCourse)
{
	/* Below the mouth of the valley the shared water leaves the axis, which soon drains less than the threshold. */
	const auto fan = fanCensus(4.0F);

	ASSERT_TRUE(fan.accepted);
	EXPECT_GT(fan.count, static_cast< size_t >(FanRows) - 2);
	EXPECT_EQ(fan.notLower, 0U);
	EXPECT_EQ(fan.unordered, 0U);
	EXPECT_EQ(fan.cutShort, 0U);
	EXPECT_EQ(fan.narrowing, 0U);
}
