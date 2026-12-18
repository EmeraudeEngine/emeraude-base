/*
 * src/Testing/test_VertexFactoryGrid.cpp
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
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "Logging/Severity.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Types.hpp"
#include "StaticVector.hpp"
#include "VertexFactory/Grid.hpp"
#include "VertexFactory/GridQuad.hpp"

using namespace EmEn::Base;
using namespace EmEn::Base::VertexFactory;

/* (cellCount + 1)² points must fit the index type: 254 cells per side is the last count a 16-bit grid
 * can index (255² = 65025 points), 255 would wrap 256² = 65536 to 0. */

TEST(VertexFactoryGrid, ACellCountWhosePointCountOverflowsTheIndexTypeIsRefused)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	Grid< float, uint16_t > smallGrid;

	ASSERT_EQ((Grid< float, uint16_t >::MaxCellCount), 254U);
	ASSERT_EQ((Grid< float, uint32_t >::MaxCellCount), 65534U);

	ASSERT_TRUE(smallGrid.initializeByCellSize(254U));
	ASSERT_EQ(smallGrid.pointCount(), 65025U);

	ASSERT_FALSE(smallGrid.initializeByCellSize(255U));
	ASSERT_FALSE(smallGrid.initializeByGridSize(10.0F, 255U));

	Grid< float > grid;

	ASSERT_FALSE(grid.initializeByGridSize(1.0F, 65535U));
	/* cellCount + 1 itself would wrap to 0. */
	ASSERT_FALSE(grid.initializeByGridSize(1.0F, UINT32_MAX));
	ASSERT_FALSE(grid.initializeByCellSize(UINT32_MAX));

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Grid"), 5U);
	EXPECT_EQ(captured.countWithoutDebug(), 5U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(VertexFactoryGrid, ANonFiniteSizeIsRefused)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	Grid< float > grid;

	ASSERT_FALSE(grid.initializeByGridSize(NAN, 4U));
	ASSERT_FALSE(grid.initializeByGridSize(INFINITY, 4U));
	ASSERT_FALSE(grid.initializeByCellSize(4U, NAN));
	ASSERT_FALSE(grid.initializeByCellSize(4U, INFINITY));

	/* A finite one still goes. */
	ASSERT_TRUE(grid.initializeByGridSize(8.0F, 4U));
	ASSERT_EQ(grid.pointCount(), 25U);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Grid"), 4U);
	EXPECT_EQ(captured.countWithoutDebug(), 4U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* A 1024 m grid of 1 m cells, streamed through a 256-cell window: the window's centre may travel
 * from -384 to +384 m; beyond that the window would leave the grid and is held at the border. */

TEST(VertexFactoryGrid, SubGridCenterSnapsToACellCornerInsideTheGrid)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));

	const auto center = grid.subGridCenter({100.4F, -37.6F}, 256U);

	/* floor((100.4 + 512) / 1) = 612 → 612 - 512 = 100 ; floor((-37.6 + 512)) = 474 → -38. */
	ASSERT_FLOAT_EQ(center[0], 100.0F);
	ASSERT_FLOAT_EQ(center[1], -38.0F);
}

TEST(VertexFactoryGrid, SubGridCenterIsHeldAtTheBorderWindow)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));

	/* Far outside on both axes: the window sits against the +X / -Z corner of the grid. */
	const auto center = grid.subGridCenter({5000.0F, -5000.0F}, 256U);

	ASSERT_FLOAT_EQ(center[0], 384.0F);
	ASSERT_FLOAT_EQ(center[1], -384.0F);

	/* And two requests beyond the border give the SAME centre: nothing to re-extract. */
	ASSERT_EQ(grid.subGridCenter({9000.0F, -9000.0F}, 256U), center);
}

TEST(VertexFactoryGrid, SubGridCenterMatchesTheExtractedSubGrid)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));

	const Math::Vector< 2, float > request{300.0F, 450.0F};
	const auto center = grid.subGridCenter(request, 256U);
	const auto window = grid.subGrid(request, 256U);

	/* The extracted window's middle point is the announced centre (in X and Z), with the grid's heights (0 here). */
	const auto middle = window.position(128U, 128U);

	ASSERT_FLOAT_EQ(middle[Math::X], center[0]);
	ASSERT_FLOAT_EQ(middle[Math::Z], center[1]);
}

TEST(VertexFactoryGrid, SubGridCenterSnapsToAMultipleOfTheGivenCells)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));

	/* A 256-cell window snapped to 128 cells: centres are multiples of 128 (in grid index space, i.e.
	 * -512 + k × 128 in world units), held inside [-384, +384]. */
	ASSERT_EQ(grid.subGridCenter({100.0F, -37.0F}, 256U, 128U), (Math::Vector< 2, float >{128.0F, 0.0F}));
	ASSERT_EQ(grid.subGridCenter({70.0F, -70.0F}, 256U, 128U), (Math::Vector< 2, float >{128.0F, -128.0F})); /* 582 is nearer 640 than 512 */
	ASSERT_EQ(grid.subGridCenter({50.0F, -70.0F}, 256U, 128U), (Math::Vector< 2, float >{0.0F, -128.0F}));
	ASSERT_EQ(grid.subGridCenter({5000.0F, -5000.0F}, 256U, 128U), (Math::Vector< 2, float >{384.0F, -384.0F}));

	/* The extraction agrees with the announced centre. */
	const auto window = grid.subGrid({100.0F, -37.0F}, 256U, 128U);
	const auto middle = window.position(128U, 128U);

	ASSERT_FLOAT_EQ(middle[Math::X], 128.0F);
	ASSERT_FLOAT_EQ(middle[Math::Z], 0.0F);
}

TEST(VertexFactoryGrid, ASubGridKeepsTheTextureCoordinatesOfItsParent)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));
	grid.setUVMultiplier(100.0F); /* 100 tiles over the grid: 0.09765625 tile per cell, so an offset is never a whole tile. */

	const auto window = grid.subGrid({300.0F, -200.0F}, 256U);

	/* The same world point, addressed in the parent and in the window, has the same UV. */
	const auto parentUV = grid.textureCoordinates2D(700U, 400U);
	const auto windowUV = window.textureCoordinates2D(700U - (812U - 128U), 400U - (312U - 128U));

	ASSERT_FLOAT_EQ(windowUV[0], parentUV[0]);
	ASSERT_FLOAT_EQ(windowUV[1], parentUV[1]);
}

TEST(VertexFactoryGrid, ACoarsenedGridCoincidesWithItsParentAtTheSharedPoints)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));
	grid.setUVMultiplier(64.0F);
	grid.applyPerlinNoise(64.0F, 50.0F);

	const auto coarse = grid.coarsened(32U);

	ASSERT_TRUE(coarse.isValid());
	ASSERT_EQ(coarse.squaredQuadCount(), 32U);
	ASSERT_FLOAT_EQ(coarse.quadSize(), 32.0F);

	for ( uint32_t y = 0; y <= 32U; y += 8U )
	{
		for ( uint32_t x = 0; x <= 32U; x += 8U )
		{
			ASSERT_EQ(coarse.position(x, y), grid.position(x * 32U, y * 32U));
			ASSERT_EQ(coarse.textureCoordinates2D(x, y), grid.textureCoordinates2D(x * 32U, y * 32U));
		}
	}

	/* A step that does not divide the cell count gives an invalid grid, not a wrong one. */
	ASSERT_FALSE(grid.coarsened(48U).isValid());

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Grid"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(VertexFactoryGrid, ASubGridBoundingBoxIsWhereTheWindowIs)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));

	const auto window = grid.subGrid({300.0F, -200.0F}, 256U);
	const auto & box = window.boundingBox();

	/* Centre (300, -200), half-size 128: the box spans [172, 428] × [-328, -72], not [-128, 128]². */
	ASSERT_FLOAT_EQ(box.minimum(Math::X), 172.0F);
	ASSERT_FLOAT_EQ(box.maximum(Math::X), 428.0F);
	ASSERT_FLOAT_EQ(box.minimum(Math::Z), -328.0F);
	ASSERT_FLOAT_EQ(box.maximum(Math::Z), -72.0F);

	/* And the corner points of the window lie on that box. */
	ASSERT_FLOAT_EQ(window.position(0U, 0U)[Math::X], box.minimum(Math::X));
	ASSERT_FLOAT_EQ(window.position(256U, 256U)[Math::Z], box.maximum(Math::Z));
}

TEST(VertexFactoryGrid, AHalvedTentGridIsTheTentMeanOfItsParent)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(512.0F, 256U));
	grid.applyPerlinNoise(16.0F, 40.0F);

	const auto half = grid.halvedTent();

	ASSERT_TRUE(half.isValid());
	ASSERT_EQ(half.squaredQuadCount(), 128U);
	ASSERT_FLOAT_EQ(half.quadSize(), 4.0F);

	/* Every point sits on the parent's point (2x, 2y) and holds the 1-2-1 × 1-2-1 mean around it. */
	for ( uint32_t y = 1; y < 128U; y += 7U )
	{
		for ( uint32_t x = 1; x < 128U; x += 5U )
		{
			ASSERT_EQ(half.position(x, y)[Math::X], grid.position(x * 2U, y * 2U)[Math::X]);
			ASSERT_EQ(half.position(x, y)[Math::Z], grid.position(x * 2U, y * 2U)[Math::Z]);

			float expected = 0.0F;

			/* Tap 1 is the parent point (offset 0), taps 0 and 2 its neighbours (offsets -1 and +1). */
			for ( uint32_t tapY = 0; tapY < 3U; ++tapY )
			{
				for ( uint32_t tapX = 0; tapX < 3U; ++tapX )
				{
					const float weight = (tapX == 1U ? 2.0F : 1.0F) * (tapY == 1U ? 2.0F : 1.0F) / 16.0F;

					expected += weight * grid.getHeightAt((x * 2U) + tapX - 1U, (y * 2U) + tapY - 1U);
				}
			}

			ASSERT_NEAR(half.getHeightAt(x, y), expected, 1.0e-4F);
		}
	}

	/* An odd cell count cannot be halved: invalid, not wrong. */
	Grid< float > odd;
	ASSERT_TRUE(odd.initializeByGridSize(96.0F, 3U));
	ASSERT_FALSE(odd.halvedTent().isValid());

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Grid"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(VertexFactoryGrid, AHalvedTentGridIsSmootherThanAPointSampledOne)
{
	/* Relief at 3 cells per period: finer than what a grid of twice the cell can carry (that period is
	 * 1.5 of its cells, under the 2 of Nyquist). The point
	 * sample (coarsened) folds it back as a false coarse relief; the tent attenuates it. The measure
	 * is the mean absolute second difference, the curvature a lighting normal would see. */
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1024.0F, 1024U));
	grid.applyPerlinNoise(1024.0F / 3.0F, 10.0F); /* size = periods over the WHOLE grid: 3 cells per period. */

	const auto curvature = [] (const Grid< float > & source) {
		const auto last = source.squaredQuadCount();
		double sum = 0.0;
		uint32_t count = 0;

		for ( uint32_t y = 1; y < last; ++y )
		{
			for ( uint32_t x = 1; x < last; ++x )
			{
				const auto h = source.getHeightAt(x, y);

				sum += static_cast< double >(std::abs(source.getHeightAt(x - 1U, y) - (2.0F * h) + source.getHeightAt(x + 1U, y)));
				++count;
			}
		}

		return sum / count;
	};

	const auto pointSampled = curvature(grid.coarsened(2U));
	const auto filtered = curvature(grid.halvedTent());

	ASSERT_GT(pointSampled, 0.0);
	ASSERT_LT(filtered, pointSampled * 0.75);
}

TEST(VertexFactoryGrid, AHeightmapIsASplineThroughItsPixels)
{
	/* A horizontal ramp of 17 pixels over a grid of 64 cells: 4 grid cells per pixel. */
	std::vector< uint8_t > pixels(17 * 3);

	for ( uint32_t y = 0; y < 3; ++y )
	{
		for ( uint32_t x = 0; x < 17; ++x )
		{
			pixels[(y * 17) + x] = static_cast< uint8_t >(x * 15);
		}
	}

	const PixelFactory::Pixmap< uint8_t > ramp{17, 3, PixelFactory::ChannelMode::Grayscale, std::span< const uint8_t >{pixels}};

	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(64.0F, 64U));
	grid.applyDisplacementMapping(ramp, 255.0F);

	/* Every fourth point sits on a pixel and takes its value; between them a Catmull-Rom spline
	 * reproduces a straight line exactly (the former cosine interpolation flattened it at each pixel). */
	for ( uint32_t x = 0; x <= 64U; ++x )
	{
		ASSERT_NEAR(grid.getHeightAt(x, 32U), static_cast< float >(x) * 15.0F / 4.0F, 1.0e-3F);
	}

	/* The box is recomputed, and where the grid is. */
	const auto & box = grid.boundingBox();

	ASSERT_NEAR(box.minimum(Math::Y), 0.0F, 1.0e-3F);
	ASSERT_NEAR(box.maximum(Math::Y), 240.0F, 1.0e-3F);
	ASSERT_FLOAT_EQ(box.minimum(Math::X), -32.0F);
	ASSERT_FLOAT_EQ(box.maximum(Math::Z), 32.0F);
}

TEST(VertexFactoryGrid, An8BitHeightmapLosesItsTerracesButNotItsData)
{
	/* A gentle ramp stored in 8 bits: one level every 4 pixels, i.e. flat terraces 4 pixels wide. */
	constexpr uint32_t Width{64};
	std::vector< uint8_t > pixels(Width * 4);

	for ( uint32_t y = 0; y < 4; ++y )
	{
		for ( uint32_t x = 0; x < Width; ++x )
		{
			pixels[(y * Width) + x] = static_cast< uint8_t >(std::lround(static_cast< float >(x) * 0.25F));
		}
	}

	const PixelFactory::Pixmap< uint8_t > staircase{Width, 4, PixelFactory::ChannelMode::Grayscale, std::span< const uint8_t >{pixels}};

	/* One grid point per pixel, the height in LEVELS (factor 255). */
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(63.0F, Width - 1));
	grid.applyDisplacementMapping(staircase, 255.0F);

	for ( uint32_t x = 0; x < Width; ++x )
	{
		const auto height = grid.getHeightAt(x, 2U);

		/* Never farther than half a level from the stored value... */
		ASSERT_LE(std::abs(height - static_cast< float >(pixels[x])), 0.5F + 1.0e-3F);
	}

	/* ...and the staircase is gone: away from the borders, every point climbs (no flat terrace left). */
	for ( uint32_t x = 4; x + 4 < Width; ++x )
	{
		ASSERT_GT(grid.getHeightAt(x + 1U, 2U), grid.getHeightAt(x, 2U));
	}
}

/* ===== forEachTriangleInRegion(): the rendered triangulation, for the physics (overhaul P2) ===== */

namespace
{
	struct VisitedTriangle
	{
		Math::Vector< 3, float > a;
		Math::Vector< 3, float > b;
		Math::Vector< 3, float > c;
		uint32_t cellX{0};
		uint32_t cellZ{0};
		uint8_t half{0};
	};

	std::vector< VisitedTriangle >
	collectTriangles (const Grid< float > & grid, float minX, float minZ, float maxX, float maxZ)
	{
		std::vector< VisitedTriangle > triangles;

		const auto count = grid.forEachTriangleInRegion(minX, minZ, maxX, maxZ, [&triangles] (const auto & a, const auto & b, const auto & c, auto cellX, auto cellZ, uint8_t half) {
			triangles.push_back({a, b, c, static_cast< uint32_t >(cellX), static_cast< uint32_t >(cellZ), half});
		});

		EXPECT_EQ(count, triangles.size());

		return triangles;
	}

	bool
	samePoint (const Math::Vector< 3, float > & lhs, const Math::Vector< 3, float > & rhs)
	{
		return std::abs(lhs[0] - rhs[0]) < 1.0e-5F && std::abs(lhs[1] - rhs[1]) < 1.0e-5F && std::abs(lhs[2] - rhs[2]) < 1.0e-5F;
	}

	/** Whether two points have the same components: the grid gives a point the same way each time. */
	bool
	sameBits (const Math::Vector< 3, float > & lhs, const Math::Vector< 3, float > & rhs)
	{
		return lhs[0] == rhs[0] && lhs[1] == rhs[1] && lhs[2] == rhs[2];
	}

	/** Whether a triangle holds exactly the three given corners, in any order. */
	bool
	holdsCorners (const VisitedTriangle & triangle, const Math::Vector< 3, float > & p, const Math::Vector< 3, float > & q, const Math::Vector< 3, float > & r)
	{
		const auto holds = [&triangle] (const Math::Vector< 3, float > & corner) {
			return samePoint(triangle.a, corner) || samePoint(triangle.b, corner) || samePoint(triangle.c, corner);
		};

		return holds(p) && holds(q) && holds(r);
	}
}

TEST(VertexFactoryGrid, TrianglesOfAFlatRegionPointUp)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(16.0F, 16U));
	grid.shiftHeight(2.0F);

	/* Cells are 1 m: [0.2, 1.8] × [-1.5, 0.4] overlaps cells x 8..9, z 6..8 (the grid spans -8 … 8). */
	const auto triangles = collectTriangles(grid, 0.2F, -1.5F, 1.8F, 0.4F);

	ASSERT_EQ(triangles.size(), 2U * 2U * 3U);

	for ( const auto & triangle : triangles )
	{
		const auto normal = Math::Vector< 3, float >::crossProduct(triangle.b - triangle.a, triangle.c - triangle.a);

		EXPECT_GT(normal[1], 0.0F);
		EXPECT_FLOAT_EQ(triangle.a[1], 2.0F);
		EXPECT_GE(triangle.cellX, 8U);
		EXPECT_LE(triangle.cellX, 9U);
		EXPECT_GE(triangle.cellZ, 6U);
		EXPECT_LE(triangle.cellZ, 8U);
	}
}

TEST(VertexFactoryGrid, TrianglesFollowTheRenderedDiagonal)
{
	/* A rough grid: every triangle's corners are the grid's own points, cell by cell split along the bottom-left →
	 * top-right diagonal (VertexGridResource's triangle strip), every normal up. */
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(8.0F, 8U));
	grid.applyPerlinNoise(2.0F, 1.5F);

	const auto triangles = collectTriangles(grid, -4.0F, -4.0F, 4.0F, 4.0F);

	ASSERT_EQ(triangles.size(), 8U * 8U * 2U);

	for ( const auto & triangle : triangles )
	{
		const auto cell = grid.quad(triangle.cellX, triangle.cellZ);
		const auto topLeft = grid.position(cell.topLeftIndex());
		const auto bottomLeft = grid.position(cell.bottomLeftIndex());
		const auto topRight = grid.position(cell.topRightIndex());
		const auto bottomRight = grid.position(cell.bottomRightIndex());

		if ( triangle.half == 0 )
		{
			EXPECT_TRUE(holdsCorners(triangle, topLeft, bottomLeft, topRight));
		}
		else
		{
			EXPECT_TRUE(holdsCorners(triangle, bottomLeft, bottomRight, topRight));
		}

		const auto upward = Math::Vector< 3, float >::crossProduct(triangle.b - triangle.a, triangle.c - triangle.a)[1];

		EXPECT_GT(upward, 0.0F);
	}
}

namespace
{
	/** The corner of a visited triangle: 0 for a, 1 for b, anything else for c. */
	const Math::Vector< 3, float > &
	cornerOf (const VisitedTriangle & triangle, uint32_t index)
	{
		switch ( index )
		{
			case 0U :
				return triangle.a;

			case 1U :
				return triangle.b;

			default :
				return triangle.c;
		}
	}

	/**
	 * Whether a triangle gives its corners in the documented order: (TL, BL, TR) for the half 0, (BL, BR, TR) for the
	 * half 1.
	 */
	bool
	hasDocumentedCorners (const Grid< float > & grid, const VisitedTriangle & triangle)
	{
		const auto cell = grid.quad(triangle.cellX, triangle.cellZ);
		const auto first = grid.position(triangle.half == 0 ? cell.topLeftIndex() : cell.bottomLeftIndex());
		const auto second = grid.position(triangle.half == 0 ? cell.bottomLeftIndex() : cell.bottomRightIndex());

		return sameBits(triangle.a, first) && sameBits(triangle.b, second) && sameBits(triangle.c, grid.position(cell.topRightIndex()));
	}

	/** The count of triangles that do not give their corners in the documented order. */
	size_t
	countMisordered (const Grid< float > & grid, const std::vector< VisitedTriangle > & triangles)
	{
		size_t count = 0;

		for ( const auto & triangle : triangles )
		{
			count += hasDocumentedCorners(grid, triangle) ? 0U : 1U;
		}

		return count;
	}

	/** The count of triangles whose winding does not face up. */
	size_t
	countNotFacingUp (const std::vector< VisitedTriangle > & triangles)
	{
		size_t count = 0;

		for ( const auto & triangle : triangles )
		{
			const auto upward = Math::Vector< 3, float >::crossProduct(triangle.b - triangle.a, triangle.c - triangle.a)[1];

			count += upward > 0.0F ? 0U : 1U;
		}

		return count;
	}

	/** Whether the two ends of an edge lie on one side of a square grid centred on the origin. */
	bool
	isOnSide (const Math::Vector< 3, float > & start, const Math::Vector< 3, float > & end, float halfSize)
	{
		const auto alongZ = start[0] == end[0] && std::abs(start[0]) == halfSize;
		const auto alongX = start[2] == end[2] && std::abs(start[2]) == halfSize;

		return alongZ || alongX;
	}

	/** What a search through a list of triangles finds across an edge of one of them. */
	struct SearchedAcross final
	{
		/** The third corner of the last other triangle that holds the edge. */
		const Math::Vector< 3, float > * apex{nullptr};
		/** How many other triangles hold it. */
		size_t holders{0};
	};

	/** Searches the other triangles of a list that hold an edge of one of them, whatever its direction. */
	SearchedAcross
	searchAcross (const std::vector< VisitedTriangle > & triangles, const VisitedTriangle & triangle, uint32_t edge)
	{
		const auto & start = cornerOf(triangle, edge);
		const auto & end = cornerOf(triangle, (edge + 1U) % 3U);
		SearchedAcross across;

		for ( const auto & other : triangles )
		{
			if ( &other == &triangle )
			{
				continue;
			}

			for ( uint32_t corner = 0; corner < 3; ++corner )
			{
				const auto & first = cornerOf(other, corner);
				const auto & second = cornerOf(other, (corner + 1U) % 3U);

				if ( (sameBits(first, start) && sameBits(second, end)) || (sameBits(first, end) && sameBits(second, start)) )
				{
					across.apex = &cornerOf(other, (corner + 2U) % 3U);

					++across.holders;
				}
			}
		}

		return across;
	}

	/** What triangleApexAcross() answers for every edge of every triangle of a grid, against that search. */
	struct ApexCensus final
	{
		/** The edges no other triangle holds: refused, the output left alone, on a side of the grid. */
		size_t borders{0};
		/** The edges one other triangle holds: answered with its far corner. */
		size_t shared{0};
		/** Every other answer. */
		size_t wrong{0};
	};

	/** Counts them, for a square grid centred on the origin. */
	ApexCensus
	apexCensus (const Grid< float > & grid, const std::vector< VisitedTriangle > & triangles, float halfSize)
	{
		ApexCensus census;

		for ( const auto & triangle : triangles )
		{
			for ( uint32_t edge = 0; edge < 3; ++edge )
			{
				const auto expected = searchAcross(triangles, triangle, edge);
				Math::Vector< 3, float > apex{123.0F, 456.0F, 789.0F};
				const auto found = grid.triangleApexAcross(triangle.cellX, triangle.cellZ, triangle.half, edge, apex);

				if ( expected.apex == nullptr )
				{
					/* Only a side of the grid has no triangle across; the output is left alone. */
					if ( !found && apex[0] == 123.0F && isOnSide(cornerOf(triangle, edge), cornerOf(triangle, (edge + 1U) % 3U), halfSize) )
					{
						++census.borders;
					}
					else
					{
						++census.wrong;
					}
				}
				else if ( expected.holders == 1 && found && sameBits(apex, *expected.apex) )
				{
					++census.shared;
				}
				else
				{
					++census.wrong;
				}
			}
		}

		return census;
	}

	using Point = std::array< float, 3 >;

	/** The components of some vectors, sorted: two lists of the same points then compare equal. */
	template< typename range_t >
	std::vector< Point >
	sortedPoints (const range_t & vectors)
	{
		std::vector< Point > points;

		points.reserve(vectors.size());

		for ( const auto & vector : vectors )
		{
			points.push_back({vector[0], vector[1], vector[2]});
		}

		std::ranges::sort(points);

		return points;
	}

	/** Every point an edge of a triangle of a list joins to one of their corners, sorted, each one once. */
	std::vector< Point >
	searchJoined (const std::vector< VisitedTriangle > & triangles, const Math::Vector< 3, float > & point)
	{
		std::vector< Math::Vector< 3, float > > found;

		for ( const auto & other : triangles )
		{
			for ( uint32_t corner = 0; corner < 3; ++corner )
			{
				if ( sameBits(cornerOf(other, corner), point) )
				{
					found.push_back(cornerOf(other, (corner + 1U) % 3U));
					found.push_back(cornerOf(other, (corner + 2U) % 3U));
				}
			}
		}

		auto joined = sortedPoints(found);
		const auto repeated = std::ranges::unique(joined);

		joined.erase(repeated.begin(), repeated.end());

		return joined;
	}

	/** What triangleFanAround() lists around every corner of every triangle of a grid, against that search. */
	struct FanCensus final
	{
		/** The corners listed with exactly the two points an edge joins to them. */
		size_t two{0};
		/** The same, with three points. */
		size_t three{0};
		/** The same, with four points. */
		size_t four{0};
		/** The same, with six points. */
		size_t six{0};
		/** The same, with any other count of points. */
		size_t otherCounts{0};
		/** The corners refused, or listed with other points than those an edge joins to them. */
		size_t wrong{0};
	};

	/** Counts them. */
	FanCensus
	fanCensus (const Grid< float > & grid, const std::vector< VisitedTriangle > & triangles)
	{
		FanCensus census;

		for ( const auto & triangle : triangles )
		{
			for ( uint32_t corner = 0; corner < 3; ++corner )
			{
				const auto expected = searchJoined(triangles, cornerOf(triangle, corner));
				StaticVector< Math::Vector< 3, float >, 8 > fan;

				/* Whatever the output held. */
				fan.push_back(Math::Vector< 3, float >{123.0F, 456.0F, 789.0F});

				if ( !grid.triangleFanAround(triangle.cellX, triangle.cellZ, triangle.half, corner, fan) || sortedPoints(fan) != expected )
				{
					++census.wrong;

					continue;
				}

				switch ( expected.size() )
				{
					case 2U :
						++census.two;
						break;

					case 3U :
						++census.three;
						break;

					case 4U :
						++census.four;
						break;

					case 6U :
						++census.six;
						break;

					default :
						++census.otherCounts;
						break;
				}
			}
		}

		return census;
	}

	/** Whether triangleFanAround() refuses a triangle or a corner, and empties what the output held. */
	bool
	refusesFanAround (const Grid< float > & grid, uint32_t cellX, uint32_t cellZ, uint32_t half, uint32_t corner)
	{
		StaticVector< Math::Vector< 3, float >, 6 > fan;

		fan.push_back(Math::Vector< 3, float >{123.0F, 456.0F, 789.0F});

		return !grid.triangleFanAround(cellX, cellZ, half, corner, fan) && fan.empty();
	}

	/** The count of edges of a triangle of the first cell of a grid that have a triangle across. */
	size_t
	countSharedEdgesInFirstCell (const Grid< float > & grid, uint32_t half)
	{
		Math::Vector< 3, float > apex;
		size_t count = 0;

		for ( uint32_t edge = 0; edge < 3; ++edge )
		{
			count += grid.triangleApexAcross(0U, 0U, half, edge, apex) ? 1U : 0U;
		}

		return count;
	}

	/** The count of points listed around a corner of a triangle of the first cell of a grid, or 0 when it is refused. */
	size_t
	fanSizeInFirstCell (const Grid< float > & grid, uint32_t half, uint32_t corner)
	{
		StaticVector< Math::Vector< 3, float >, 6 > fan;

		return grid.triangleFanAround(0U, 0U, half, corner, fan) ? fan.size() : 0U;
	}
}

TEST(VertexFactoryGrid, TrianglesGiveTheirCornersInTheDocumentedOrder)
{
	/* The corner order is a contract: triangleApexAcross() and triangleFanAround() number the edges and the corners
	 * from it. Half 0 is (TL, BL, TR), half 1 is (BL, BR, TR), whatever the relief. */
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(8.0F, 8U));
	grid.applyPerlinNoise(2.0F, 30.0F);

	const auto triangles = collectTriangles(grid, -4.0F, -4.0F, 4.0F, 4.0F);

	ASSERT_EQ(triangles.size(), 8U * 8U * 2U);
	EXPECT_EQ(countMisordered(grid, triangles), 0U);
	/* Upward whatever the heights: a steep relief (30 for cells of 1) does not turn a triangle over. */
	EXPECT_EQ(countNotFacingUp(triangles), 0U);
}

TEST(VertexFactoryGrid, TheApexAcrossAnEdgeIsTheFarCornerOfTheTriangleThatSharesIt)
{
	constexpr uint32_t Cells{6};

	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(12.0F, Cells));
	grid.applyPerlinNoise(2.0F, 1.5F);

	const auto triangles = collectTriangles(grid, -6.0F, -6.0F, 6.0F, 6.0F);

	ASSERT_EQ(triangles.size(), size_t{Cells} * Cells * 2U);

	/* Each edge against the other triangle of the grid that holds it, and its third corner. */
	const auto census = apexCensus(grid, triangles, 6.0F);

	EXPECT_EQ(census.wrong, 0U);
	/* 6 cells on each of the 4 sides; every other edge is seen once from each of its two triangles. */
	EXPECT_EQ(census.borders, size_t{Cells} * 4U);
	EXPECT_EQ(census.shared, (triangles.size() * 3U) - (size_t{Cells} * 4U));
}

TEST(VertexFactoryGrid, TheFanAroundACornerHoldsEveryPointAnEdgeJoinsToIt)
{
	constexpr uint32_t Cells{6};

	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(12.0F, Cells));
	grid.applyPerlinNoise(2.0F, 1.5F);

	const auto triangles = collectTriangles(grid, -6.0F, -6.0F, 6.0F, 6.0F);

	ASSERT_EQ(triangles.size(), size_t{Cells} * Cells * 2U);

	/* Each corner against every point an edge of a triangle of the grid joins to it. */
	const auto census = fanCensus(grid, triangles);

	EXPECT_EQ(census.wrong, 0U);
	/* Each point is seen once from each triangle that holds it. Inside (5 × 5 points): 6 points joined, 6 triangles.
	 * On a side (4 × 5 points): 4 joined, 3 triangles. The top-left and bottom-right corners of the grid: 2 joined,
	 * 1 triangle; the two others: 3 joined, 2 triangles. */
	EXPECT_EQ(census.six, 25U * 6U);
	EXPECT_EQ(census.four, 20U * 3U);
	EXPECT_EQ(census.two, 2U * 1U);
	EXPECT_EQ(census.three, 2U * 2U);
	EXPECT_EQ(census.otherCounts, 0U);
}

TEST(VertexFactoryGrid, TriangleNeighbourQueriesRefuseWhatIsOutOfRange)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(4.0F, 4U));

	Math::Vector< 3, float > apex{123.0F, 456.0F, 789.0F};

	EXPECT_FALSE(grid.triangleApexAcross(4U, 0U, 0U, 1U, apex));
	EXPECT_FALSE(grid.triangleApexAcross(0U, 4U, 0U, 1U, apex));
	EXPECT_FALSE(grid.triangleApexAcross(0U, 0U, 2U, 1U, apex));
	EXPECT_FALSE(grid.triangleApexAcross(0U, 0U, 0U, 3U, apex));
	EXPECT_FLOAT_EQ(apex[1], 456.0F);
	/* The diagonal of the very same cell is shared. */
	EXPECT_TRUE(grid.triangleApexAcross(0U, 0U, 0U, 1U, apex));
	EXPECT_TRUE(sameBits(apex, grid.position(1U, 1U)));

	/* A fan refused is left empty. */
	EXPECT_TRUE(refusesFanAround(grid, 4U, 0U, 0U, 0U));
	EXPECT_TRUE(refusesFanAround(grid, 0U, 4U, 0U, 0U));
	EXPECT_TRUE(refusesFanAround(grid, 0U, 0U, 2U, 0U));
	EXPECT_TRUE(refusesFanAround(grid, 0U, 0U, 0U, 3U));

	/* An empty grid has no triangle. */
	const Grid< float > empty;

	EXPECT_FALSE(empty.triangleApexAcross(0U, 0U, 0U, 1U, apex));
	EXPECT_TRUE(refusesFanAround(empty, 0U, 0U, 0U, 0U));
}

TEST(VertexFactoryGrid, ASingleCellSharesItsDiagonalOnly)
{
	Grid< float > single;
	ASSERT_TRUE(single.initializeByGridSize(2.0F, 1U));

	/* Of the three edges of each triangle, the diagonal only has a triangle across. */
	EXPECT_EQ(countSharedEdgesInFirstCell(single, 0U), 1U);
	EXPECT_EQ(countSharedEdgesInFirstCell(single, 1U), 1U);
	/* The half 0 is (TL, BL, TR), the half 1 (BL, BR, TR): an end of the diagonal (BL, TR) is joined to the three other
	 * points of the cell, each of the two other corners to those two ends only. */
	EXPECT_EQ(fanSizeInFirstCell(single, 0U, 0U), 2U);
	EXPECT_EQ(fanSizeInFirstCell(single, 0U, 1U), 3U);
	EXPECT_EQ(fanSizeInFirstCell(single, 0U, 2U), 3U);
	EXPECT_EQ(fanSizeInFirstCell(single, 1U, 0U), 3U);
	EXPECT_EQ(fanSizeInFirstCell(single, 1U, 1U), 2U);
	EXPECT_EQ(fanSizeInFirstCell(single, 1U, 2U), 3U);
}

TEST(VertexFactoryGrid, TrianglesOutsideOrInvalidRegionsAreNone)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(16.0F, 16U));

	EXPECT_TRUE(collectTriangles(grid, 20.0F, 20.0F, 30.0F, 30.0F).empty());
	EXPECT_TRUE(collectTriangles(grid, 1.0F, 1.0F, 0.0F, 2.0F).empty());
	EXPECT_TRUE(collectTriangles(grid, std::nanf(""), 0.0F, 1.0F, 1.0F).empty());

	/* Straddling the edge: only the cells inside (x 15, z 0..1). */
	const auto edge = collectTriangles(grid, 7.5F, -8.5F, 9.0F, -6.5F);

	EXPECT_EQ(edge.size(), 1U * 2U * 2U);

	Grid< float > empty;

	EXPECT_EQ(empty.forEachTriangleInRegion(-1.0F, -1.0F, 1.0F, 1.0F, [] (const auto &, const auto &, const auto &, auto, auto, uint8_t) {}), 0U);
}

TEST(VertexFactoryGrid, MemoryOccupiedCountsTheHeights)
{
	Grid< float > grid;

	EXPECT_EQ(grid.memoryOccupied(), sizeof(grid));

	ASSERT_TRUE(grid.initializeByCellSize(16U));
	EXPECT_GE(grid.memoryOccupied(), sizeof(grid) + (grid.pointCount() * sizeof(float)));

	/* clear() keeps the capacity: the heights' memory is still held. */
	const auto before = grid.memoryOccupied();

	grid.clear();

	EXPECT_EQ(grid.memoryOccupied(), before);
}

/* 2026-10-19: updateBoundingBox() (private then) merged a brace list two overloads accept — it had never compiled — and
 * kept no X/Z extent. Public now: the height modifiers keep the box conservative, this makes it tight again.
 * buildPositionVector() left out the world offset that position() applies. */
TEST(VertexFactoryGrid, updateBoundingBoxMakesTheBoxTight)
{
	Grid< float > grid;

	ASSERT_TRUE(grid.initializeByCellSize(4U, 1.0F));

	grid.applyPerlinNoise(1.0F, 10.0F);
	grid.applyPerlinNoise(1.0F, 0.1F);

	const auto & heights = grid.heights();
	const auto [lowest, highest] = std::ranges::minmax_element(heights);

	grid.updateBoundingBox();

	const auto & box = grid.boundingBox();

	EXPECT_FLOAT_EQ(box.minimum()[Math::Y], *lowest);
	EXPECT_FLOAT_EQ(box.maximum()[Math::Y], *highest);
	EXPECT_FLOAT_EQ(box.minimum()[Math::X], -2.0F);
	EXPECT_FLOAT_EQ(box.maximum()[Math::X], 2.0F);
	EXPECT_FLOAT_EQ(box.minimum()[Math::Z], -2.0F);
	EXPECT_FLOAT_EQ(box.maximum()[Math::Z], 2.0F);
}

TEST(VertexFactoryGrid, buildPositionVectorMatchesThePoints)
{
	Grid< float > grid;

	ASSERT_TRUE(grid.initializeByCellSize(2U, 1.0F));

	grid.applyPerlinNoise(1.0F, 1.0F);

	const auto positions = grid.buildPositionVector();

	ASSERT_EQ(positions.size(), static_cast< size_t >(grid.pointCount()) * 3);

	size_t index = 0;

	for ( uint32_t pointY = 0; pointY < 3; ++pointY )
	{
		for ( uint32_t pointX = 0; pointX < 3; ++pointX )
		{
			const auto point = grid.position(pointX, pointY);

			EXPECT_FLOAT_EQ(positions[index++], point[Math::X]);
			EXPECT_FLOAT_EQ(positions[index++], point[Math::Y]);
			EXPECT_FLOAT_EQ(positions[index++], point[Math::Z]);
		}
	}
}

/* The fractal noise (FractalNoiseParams) and the edge falloff (EdgeFalloffParams): an archipelago that sinks into the
 * sea before the map's border (2026-10-26). */

namespace
{
	/* How many points of two grids of the same layout differ in height. */
	size_t
	differentHeights (const Grid< float > & first, const Grid< float > & second)
	{
		size_t count = 0;

		for ( uint32_t index = 0; index < first.squaredPointCount() * first.squaredPointCount(); ++index )
		{
			count += first.position(index)[1] != second.position(index)[1] ? 1U : 0U;
		}

		return count;
	}

	/* How many points of a grid are not at a height. */
	size_t
	pointsNotAt (const Grid< float > & grid, float height)
	{
		size_t count = 0;

		for ( uint32_t index = 0; index < grid.squaredPointCount() * grid.squaredPointCount(); ++index )
		{
			count += grid.position(index)[1] != height ? 1U : 0U;
		}

		return count;
	}

	/* How many points of the four borders are not at a height. */
	size_t
	borderPointsNotAt (const Grid< float > & grid, float height)
	{
		const auto last = grid.squaredQuadCount();
		size_t count = 0;

		for ( uint32_t i = 0; i <= last; ++i )
		{
			count += grid.position(i, 0U)[1] != height ? 1U : 0U;
			count += grid.position(i, last)[1] != height ? 1U : 0U;
			count += grid.position(0U, i)[1] != height ? 1U : 0U;
			count += grid.position(last, i)[1] != height ? 1U : 0U;
		}

		return count;
	}

	/* How many steps RISE from the centre to the east border along the middle row. */
	size_t
	risesTowardTheBorder (const Grid< float > & grid)
	{
		const auto last = grid.squaredQuadCount();
		size_t count = 0;

		for ( uint32_t x = last / 2U; x < last; ++x )
		{
			count += grid.position(x + 1U, last / 2U)[1] > grid.position(x, last / 2U)[1] ? 1U : 0U;
		}

		return count;
	}

	/* The largest height gap between a coarse grid and a finer one at their shared points (`ratio` fine cells per coarse cell). */
	float
	largestGapAtSharedPoints (const Grid< float > & coarse, const Grid< float > & fine, uint32_t ratio)
	{
		float gap = 0.0F;

		for ( uint32_t y = 0; y <= coarse.squaredQuadCount(); ++y )
		{
			for ( uint32_t x = 0; x <= coarse.squaredQuadCount(); ++x )
			{
				gap = std::max(gap, std::abs(coarse.position(x, y)[1] - fine.position(x * ratio, y * ratio)[1]));
			}
		}

		return gap;
	}

	constexpr FractalNoiseParams< float > ValidFractalNoise{.wavelength = 200.0F, .factor = 40.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = 6, .seed = 7};
}

TEST(VertexFactoryGrid, AFractalNoiseIsReproducibleFromItsSeed)
{
	Grid< float > first;
	ASSERT_TRUE(first.initializeByGridSize(512.0F, 128U));
	ASSERT_TRUE(first.applyFractalNoise(ValidFractalNoise));

	Grid< float > second;
	ASSERT_TRUE(second.initializeByGridSize(512.0F, 128U));
	ASSERT_TRUE(second.applyFractalNoise(ValidFractalNoise));

	auto otherSeedParams = ValidFractalNoise;
	otherSeedParams.seed = 8;

	Grid< float > otherSeed;
	ASSERT_TRUE(otherSeed.initializeByGridSize(512.0F, 128U));
	ASSERT_TRUE(otherSeed.applyFractalNoise(otherSeedParams));

	ASSERT_EQ(differentHeights(first, second), 0U);
	/* Another seed is another relief. */
	ASSERT_GT(differentHeights(first, otherSeed), first.squaredPointCount() * first.squaredPointCount() / 2);
}

TEST(VertexFactoryGrid, AFractalNoiseStaysInItsNormalisedRangeAndUsesIt)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(2048.0F, 256U));
	ASSERT_TRUE(grid.applyFractalNoise({.wavelength = 300.0F, .factor = 50.0F, .offset = -10.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = 5, .seed = 3}));

	/* Normalised by the octaves' total amplitude: within ±factor around the offset, and not flat. */
	const auto & box = grid.boundingBox();

	ASSERT_GE(box.minimum()[1], -60.0F);
	ASSERT_LE(box.maximum()[1], 40.0F);
	ASSERT_GT(box.maximum()[1] - box.minimum()[1], 30.0F);
}

TEST(VertexFactoryGrid, AFractalNoiseKeepsItsFeaturesInWorldUnits)
{
	/* The same world point gets the same height whatever the grid's division: the noise is sampled at the position. */
	const FractalNoiseParams< float > params{.wavelength = 100.0F, .factor = 20.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = 4, .seed = 1};

	Grid< float > coarse;
	ASSERT_TRUE(coarse.initializeByGridSize(256.0F, 64U));
	ASSERT_TRUE(coarse.applyFractalNoise(params));

	Grid< float > fine;
	ASSERT_TRUE(fine.initializeByGridSize(256.0F, 256U));
	ASSERT_TRUE(fine.applyFractalNoise(params));

	ASSERT_LT(largestGapAtSharedPoints(coarse, fine, 4U), 1.0e-4F);
}

TEST(VertexFactoryGrid, AnInvalidFractalNoiseIsRefusedAndLeavesTheHeights)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(64.0F, 16U));
	grid.shiftHeight(3.0F);

	const std::array< FractalNoiseParams< float >, 8 > invalid{
		FractalNoiseParams< float >{.wavelength = 0.0F, .factor = 1.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = 6, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = 1.0F, .offset = 0.0F, .lacunarity = 1.0F, .gain = 0.5F, .octaves = 6, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = 1.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 1.0F, .octaves = 6, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = 1.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.0F, .octaves = 6, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = 1.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = 0, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = 1.0F, .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = MaxFractalOctaves + 1, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = std::numeric_limits< float >::quiet_NaN(), .offset = 0.0F, .lacunarity = 2.0F, .gain = 0.5F, .octaves = 6, .seed = 0},
		FractalNoiseParams< float >{.wavelength = 1.0F, .factor = 1.0F, .offset = std::numeric_limits< float >::infinity(), .lacunarity = 2.0F, .gain = 0.5F, .octaves = 6, .seed = 0}
	};

	const auto refused = std::ranges::count_if(invalid, [&grid] (const auto & params) { return !grid.applyFractalNoise(params); });

	ASSERT_EQ(refused, static_cast< std::ptrdiff_t >(invalid.size()));
	ASSERT_EQ(pointsNotAt(grid, 3.0F), 0U);

	Grid< float > empty;
	ASSERT_FALSE(empty.applyFractalNoise(ValidFractalNoise));
}

TEST(VertexFactoryGrid, AnEdgeFalloffSinksTheWholeBorderAndKeepsTheCentre)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(1000.0F, 100U));
	grid.shiftHeight(25.0F);
	ASSERT_TRUE(grid.applyEdgeFalloff({.start = 0.4F, .edgeHeight = -30.0F}));

	const auto last = grid.squaredQuadCount();

	/* Every border point, corners included, is at the edge height exactly; the centre is untouched (square bump 0 <
	 * start), and the height never rises toward the border. */
	ASSERT_EQ(borderPointsNotAt(grid, -30.0F), 0U);
	ASSERT_EQ(grid.position(last / 2U, last / 2U)[1], 25.0F);
	ASSERT_EQ(risesTowardTheBorder(grid), 0U);

	/* The bounding box follows. */
	ASSERT_FLOAT_EQ(grid.boundingBox().minimum()[1], -30.0F);
	ASSERT_FLOAT_EQ(grid.boundingBox().maximum()[1], 25.0F);
}

TEST(VertexFactoryGrid, AnInvalidEdgeFalloffIsRefusedAndLeavesTheHeights)
{
	Grid< float > grid;
	ASSERT_TRUE(grid.initializeByGridSize(64.0F, 16U));
	grid.shiftHeight(3.0F);

	ASSERT_FALSE(grid.applyEdgeFalloff({.start = 1.0F, .edgeHeight = 0.0F}));
	ASSERT_FALSE(grid.applyEdgeFalloff({.start = -0.1F, .edgeHeight = 0.0F}));
	ASSERT_FALSE(grid.applyEdgeFalloff({.start = 0.5F, .edgeHeight = std::numeric_limits< float >::quiet_NaN()}));
	ASSERT_EQ(pointsNotAt(grid, 3.0F), 0U);

	Grid< float > empty;
	ASSERT_FALSE(empty.applyEdgeFalloff({}));
}
