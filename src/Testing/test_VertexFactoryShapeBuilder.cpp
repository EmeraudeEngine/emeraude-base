/*
 * src/Testing/test_VertexFactoryShapeBuilder.cpp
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

/* Third-party inclusions. */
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
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "VertexFactory/Shape.hpp"
#include "VertexFactory/ShapeAssembler.hpp"
#include "VertexFactory/ShapeBuilder.hpp"
#include "VertexFactory/ShapeBuilderOptions.hpp"
#include "VertexFactory/ShapeEdge.hpp"
#include "VertexFactory/ShapeGenerator.hpp"
#include "VertexFactory/ShapeProcessor.hpp"
#include "VertexFactory/ShapeTriangle.hpp"
#include "VertexFactory/ShapeVertex.hpp"
#include "VertexFactory/Types.hpp"

using namespace EmEn::Base::VertexFactory;

/* Ave robustus! (Axis B — correction marker): confirms the ConstructionMode::TriangleFan vertex
 * shift (the resolved `FIXME: Check this` in ShapeBuilder). A fan of one origin + 4 rim vertices
 * (5 total) must emit N-2 = 3 triangles, all sharing the fan origin. */
TEST(VertexFactoryShapeBuilder, triangleFanProducesNMinus2Triangles)
{
	Shape< float, uint32_t > shape;
	ShapeBuilder< float, uint32_t > builder{shape};

	builder.options().enableGlobalNormal(EmEn::Base::Math::Vector< 3, float >::positiveZ());
	builder.beginConstruction(ConstructionMode::TriangleFan);

	builder.setPosition(0.0F, 0.0F, 0.0F);   builder.newVertex();   /* fan origin */
	builder.setPosition(1.0F, 0.0F, 0.0F);   builder.newVertex();
	builder.setPosition(1.0F, 1.0F, 0.0F);   builder.newVertex();
	builder.setPosition(0.0F, 1.0F, 0.0F);   builder.newVertex();
	builder.setPosition(-1.0F, 1.0F, 0.0F);  builder.newVertex();

	builder.endConstruction();

	EXPECT_EQ(shape.triangles().size(), 3U);
}

/* Ave robustus! (Axis B — correction marker): Shape::addEdge() returned m_edges.size() AFTER the
 * emplace_back, i.e. the index PLUS ONE. Every edge index stored in a triangle, and one half of
 * every shared-edge cross-link, pointed at the next edge; the very last one pointed one past the
 * end, which is what Silhouette.hpp:98-100 dereferences. Measured before the 2026-09-21 fix on a
 * 16x8 sphere: 0 of 768 edge indices correct, 767 mismatched, 1 out of range. */
TEST(VertexFactoryShapeBuilder, triangleEdgeIndexesPointAtTheirOwnEdge)
{
	const auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 16U, 8U);

	const auto & edges = shape.edges();

	ASSERT_FALSE(edges.empty()) << "no edge was built, the check would be vacuous";

	for ( uint32_t triangleIndex = 0; triangleIndex < shape.triangles().size(); ++triangleIndex )
	{
		const auto & triangle = shape.triangles()[triangleIndex];

		for ( uint32_t corner = 0; corner < 3; ++corner )
		{
			const auto edgeIndex = shape.triangleEdgeIndex(triangleIndex, corner);

			ASSERT_LT(edgeIndex, edges.size()) << "edge index " << edgeIndex << " is out of the " << edges.size() << " edges built";

			/* The edge stored for that corner must join that corner to the next one. */
			EXPECT_TRUE(edges[edgeIndex].same(triangle.vertexIndex(corner), triangle.vertexIndex((corner + 1) % 3)))
				<< "the edge at index " << edgeIndex << " does not join the two vertices of corner " << corner;
		}
	}
}

/* Ave robustus! (Axis B — correction marker): the two half-edges of a shared edge must point at
 * each other. The same off-by-one made the older half point one past its mate.
 * NOTE: an unpaired edge is NOT a defect here. A sphere is not watertight in the EDGE sense:
 * the two sides of its UV seam carry u = 0 and u = 1, and its poles fan out, so those vertices
 * are genuinely distinct whatever the merge tolerance. Measured after addVertex() became
 * hash-based on 2026-09-22: still 48 unpaired edges on a 16x8 sphere. Only the edges that DID
 * pair are checked. */
TEST(VertexFactoryShapeBuilder, sharedEdgeCrossLinksAreReciprocal)
{
	const auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 16U, 8U);

	const auto & edges = shape.edges();

	ASSERT_FALSE(edges.empty()) << "no edge was built, the check would be vacuous";

	size_t pairedCount = 0;

	for ( size_t edgeIndex = 0; edgeIndex < edges.size(); ++edgeIndex )
	{
		const auto & edge = edges[edgeIndex];

		if ( !edge.isShared() )
		{
			continue;
		}

		++pairedCount;

		const auto mateIndex = edge.sharedIndex();

		ASSERT_LT(mateIndex, edges.size()) << "edge " << edgeIndex << " points at " << mateIndex << ", past the " << edges.size() << " edges built";

		EXPECT_EQ(edges[mateIndex].sharedIndex(), edgeIndex) << "the cross-link between " << edgeIndex << " and " << mateIndex << " is not reciprocal";

		EXPECT_TRUE(edges[mateIndex].same(edge.vertexIndexA(), edge.vertexIndexB())) << "edge " << edgeIndex << " is paired with an edge joining other vertices";
	}

	/* The vast majority of a sphere's edges are interior ones; if almost nothing paired, the
	 * reciprocity check above ran on nothing and proves nothing. */
	EXPECT_GT(pairedCount, edges.size() / 2) << "only " << pairedCount << " of " << edges.size() << " edges paired, the check is nearly vacuous";
}

/* Ave robustus! (Axis B — correction marker): ShapeProcessor::deduplicateVertices() renumbers the
 * vertices and remaps the triangles, and used to leave the edge list untouched. A ShapeEdge holds
 * VERTEX indices and a triangle holds EDGE indices, so both were stale afterwards. Measured before
 * the 2026-09-22 fix on a 16x8 sphere deduplicated from 768 to 153 vertices: 765 of the 768 edge
 * indices wrong, and 615 edges still naming vertices that no longer existed. It was latent only
 * because nothing in the cascade consumes the edge list yet. */
TEST(VertexFactoryShapeBuilder, deduplicatingVerticesKeepsTheEdgeListValid)
{
	/* Data economy OFF so the build really produces duplicates for the pass to remove. */
	ShapeBuilderOptions< float > options;
	options.enableDataEconomy(false);

	auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 16U, 8U, options);

	ASSERT_FALSE(shape.edges().empty());

	ShapeProcessor< float, uint32_t > processor{shape};

	const auto removed = processor.deduplicateVertices();

	ASSERT_GT(removed, 0U) << "nothing was merged, the check would be vacuous";

	const auto vertexCount = shape.vertices().size();

	/* No edge may name a vertex that the merge removed. */
	for ( const auto & edge : shape.edges() )
	{
		ASSERT_LT(edge.vertexIndexA(), vertexCount) << "an edge still names a vertex the merge removed";
		ASSERT_LT(edge.vertexIndexB(), vertexCount) << "an edge still names a vertex the merge removed";
	}

	/* And every triangle edge index must still point at its own edge. */
	for ( uint32_t triangleIndex = 0; triangleIndex < shape.triangles().size(); ++triangleIndex )
	{
		const auto & triangle = shape.triangles()[triangleIndex];

		for ( uint32_t corner = 0; corner < 3; ++corner )
		{
			const auto edgeIndex = shape.triangleEdgeIndex(triangleIndex, corner);

			ASSERT_LT(edgeIndex, shape.edges().size()) << "edge index out of the rebuilt list";

			EXPECT_TRUE(shape.edges()[edgeIndex].same(triangle.vertexIndex(corner), triangle.vertexIndex((corner + 1) % 3)))
				<< "the edge at index " << edgeIndex << " does not join the two vertices of corner " << corner;
		}
	}
}

/* The secondary texture coordinates (2026-10-03): two vertices differing ONLY in their second set are two vertices
 * (a baked occlusion unwrap has its own seams). Before, the dedupe keyed on position, normal and the primary set,
 * and merged them. */
TEST(VertexFactoryShapeBuilder, deduplicatingVerticesKeepsDistinctSecondaryTextureCoordinates)
{
	ShapeBuilderOptions< float > options;
	options.enableDataEconomy(false);

	auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 16U, 8U, options);
	const auto vertexCount = shape.vertices().size();

	ASSERT_GT(vertexCount, 0U);

	float unique = 0.0F;

	for ( auto & vertex : shape.vertices() )
	{
		vertex.setSecondaryTextureCoordinates(EmEn::Base::Math::Vector< 2, float >{unique, 1.0F - unique});
		unique += 1.0F / static_cast< float >(vertexCount);
	}

	ShapeProcessor< float, uint32_t > processor{shape};

	EXPECT_EQ(processor.deduplicateVertices(), 0U) << "vertices with distinct secondary texture coordinates were merged";
	EXPECT_EQ(shape.vertices().size(), vertexCount);
}

/* The secondary set goes right after the primary one in a vertex buffer (the engine's vertex format order). */
TEST(VertexFactoryShapeBuilder, indexedVertexBufferWritesTheSecondarySetAfterThePrimaryOne)
{
	auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 8U, 4U);

	for ( auto & vertex : shape.vertices() )
	{
		vertex.setSecondaryTextureCoordinates(EmEn::Base::Math::Vector< 2, float >{vertex.position()[EmEn::Base::Math::X] + 10.0F, vertex.position()[EmEn::Base::Math::Y] + 20.0F});
	}

	std::vector< float > vertexBuffer;
	std::vector< uint32_t > indexBuffer;

	const auto elementCount = shape.createIndexedVertexBuffer(vertexBuffer, indexBuffer, NormalType::None, TextureCoordinatesType::UV, VertexColorType::None, SkeletalAnimationType::None, TextureCoordinatesType::UV);

	ASSERT_EQ(elementCount, 7U) << "position (3) + primary UV (2) + secondary UV (2)";
	ASSERT_FALSE(vertexBuffer.empty());
	ASSERT_EQ(vertexBuffer.size() % elementCount, 0U);

	for ( size_t offset = 0; offset < vertexBuffer.size(); offset += elementCount )
	{
		/* Each written vertex carries the secondary set its own position was given. */
		EXPECT_FLOAT_EQ(vertexBuffer[offset + 5], vertexBuffer[offset + 0] + 10.0F);
		EXPECT_FLOAT_EQ(vertexBuffer[offset + 6], vertexBuffer[offset + 1] + 20.0F);
	}
}

namespace
{
	/* A strip of quads along X: 2 triangles per quad, built through the merging calls (addVertex(),
	 * addVertexColor(), addTriangle()), each quad sharing its left edge with the previous one and its
	 * colour with all of them. */
	void
	appendQuads (Shape< float, uint32_t > & shape, uint32_t first, uint32_t count) noexcept
	{
		const EmEn::Base::Math::Vector< 3, float > up{0.0F, 1.0F, 0.0F};

		for ( auto quad = first; quad < first + count; ++quad )
		{
			const auto x = static_cast< float >(quad);
			const auto a = shape.addVertex({x, 0.0F, 0.0F}, up);
			const auto b = shape.addVertex({x + 1.0F, 0.0F, 0.0F}, up);
			const auto c = shape.addVertex({x + 1.0F, 0.0F, 1.0F}, up);
			const auto d = shape.addVertex({x, 0.0F, 1.0F}, up);

			static_cast< void >(shape.addVertexColor({0.75F, 0.5F, 0.25F, 1.0F}));

			ShapeTriangle< float > lower{a, b, c};
			ShapeTriangle< float > upper{a, c, d};

			shape.addTriangle(lower);
			shape.addTriangle(upper);
		}
	}
}

TEST(VertexFactoryShapeBuilder, releasingTheConstructionIndexesFreesTheirMemory)
{
	Shape< float, uint32_t > shape;

	appendQuads(shape, 0, 64);

	const auto before = shape.memoryOccupied();

	shape.releaseConstructionIndexes();

	ASSERT_TRUE(shape.constructionIndexesReleased());
	EXPECT_LT(shape.memoryOccupied(), before);
	EXPECT_EQ(shape.vertices().size(), 65U * 2U);
	EXPECT_EQ(shape.triangles().size(), 128U);
}

/* An edit after the release must behave as if the indexes had never been released: the same merges, the
 * same edge pairing (a new quad pairs with the last edge built before the release). */
TEST(VertexFactoryShapeBuilder, anEditAfterTheReleaseRebuildsTheConstructionIndexes)
{
	Shape< float, uint32_t > kept;
	Shape< float, uint32_t > released;

	appendQuads(kept, 0, 8);
	appendQuads(released, 0, 8);

	released.releaseConstructionIndexes();

	appendQuads(kept, 8, 4);
	appendQuads(released, 8, 4);

	EXPECT_FALSE(released.constructionIndexesReleased());
	ASSERT_EQ(released.vertices().size(), kept.vertices().size());
	ASSERT_EQ(released.vertexColors().size(), 1U);
	ASSERT_EQ(kept.vertexColors().size(), 1U);
	ASSERT_EQ(released.edges().size(), kept.edges().size());
	ASSERT_EQ(released.triangles().size(), kept.triangles().size());

	for ( size_t index = 0; index < kept.edges().size(); ++index )
	{
		EXPECT_EQ(released.edges()[index].sharedIndex(), kept.edges()[index].sharedIndex()) << "edge " << index;
	}

	for ( size_t index = 0; index < kept.triangles().size(); ++index )
	{
		for ( uint32_t corner = 0; corner < 3; ++corner )
		{
			EXPECT_EQ(released.triangles()[index].vertexIndex(corner), kept.triangles()[index].vertexIndex(corner)) << "triangle " << index;
		}
	}
}

/* 2026-10-08 (base item find-boundary-loops-throwing-at): a triangle referring to a vertex past the vertex array (an
 * inconsistent shape, from a loader or built by hand) made findBoundaryLoops() call a throwing .at() — an abort under
 * -fno-exceptions — and createIndexedVertexBuffer() abort the same way (or read the vertex colors out of bounds). Both
 * refuse it now; indicesInRange() tells it. */
TEST(VertexFactoryShape, anInconsistentShapeIsRefusedNotAborted)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 8, 4);

	ASSERT_TRUE(shape.indicesInRange());

	const auto vertexCount = static_cast< uint32_t >(shape.vertices().size());

	shape.triangles().emplace_back(0U, 1U, vertexCount + 5U);

	EXPECT_FALSE(shape.indicesInRange());

	{
		const ShapeProcessor< float, uint32_t > processor{shape};

		EXPECT_TRUE(processor.findBoundaryLoops().empty());
		EXPECT_FALSE(processor.hasBoundaryLoops());
	}

	std::vector< float > vertexBuffer{1.0F};
	std::vector< uint32_t > indexBuffer{1U};

	EXPECT_EQ(shape.createIndexedVertexBuffer(vertexBuffer, indexBuffer, NormalType::Normal), 0U);
	EXPECT_TRUE(vertexBuffer.empty());
	EXPECT_TRUE(indexBuffer.empty());

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::ShapeProcessor"), 2U);
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Shape"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 3U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* Ave robustus! (2026-10-18, found by the engine's fuzz_gltf): a glTF index past its primitive's vertices built a shape
 * whose triangles point outside the vertex array, and the normal / tangent computations indexed the vertices through
 * those triangles without a check — out-of-bounds reads and writes (heap overflow, use after free) on a loading thread.
 * Each of them refuses an inconsistent shape now (false, nothing computed) and still computes a consistent one. */
TEST(VertexFactoryShape, normalsAndTangentsRefuseAnInconsistentShape)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	auto consistent = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 8, 4);

	ASSERT_TRUE(consistent.indicesInRange());
	ASSERT_TRUE(consistent.isTextureCoordinatesAvailable());

	auto shape = consistent;
	const auto vertexCount = static_cast< uint32_t >(shape.vertices().size());

	shape.triangles().emplace_back(0U, vertexCount + 1000U, vertexCount + 5000U);

	ASSERT_FALSE(shape.indicesInRange());

	EXPECT_FALSE(shape.computeTriangleNormal());
	EXPECT_FALSE(shape.computeTriangleTangent());
	EXPECT_FALSE(shape.computeTriangleTangentFromEdge());
	EXPECT_FALSE(shape.computeTriangleTBNSpace());
	EXPECT_FALSE(shape.computeVertexNormal());
	EXPECT_FALSE(shape.computeVertexTangent());
	EXPECT_FALSE(shape.computeVertexTBNSpace());

	EXPECT_TRUE(consistent.computeTriangleNormal());
	EXPECT_TRUE(consistent.computeTriangleTangent());
	EXPECT_TRUE(consistent.computeTriangleTangentFromEdge());
	EXPECT_TRUE(consistent.computeTriangleTBNSpace());
	EXPECT_TRUE(consistent.computeVertexNormal());
	EXPECT_TRUE(consistent.computeVertexTangent());
	EXPECT_TRUE(consistent.computeVertexTBNSpace());

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Shape"), 7U);
	EXPECT_EQ(captured.countWithoutDebug(), 7U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* A vertex color index past the color array is refused when the colors are requested (it was read out of bounds). */
TEST(VertexFactoryShape, aVertexColorIndexOutOfRangeIsRefused)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	auto shape = ShapeGenerator::generateCuboid< float, uint32_t >(1.0F, 1.0F, 1.0F);

	ASSERT_FALSE(shape.vertexColors().empty());
	ASSERT_TRUE(shape.indicesInRange(true));

	shape.setTriangleVertexColorIndexes(0, {static_cast< uint32_t >(shape.vertexColors().size()) + 3U, shape.triangleVertexColorIndex(0, 1), shape.triangleVertexColorIndex(0, 2)});

	EXPECT_TRUE(shape.indicesInRange(false));
	EXPECT_FALSE(shape.indicesInRange(true));

	std::vector< float > vertexBuffer;
	std::vector< uint32_t > indexBuffer;

	EXPECT_EQ(shape.createIndexedVertexBuffer(vertexBuffer, indexBuffer, NormalType::Normal, TextureCoordinatesType::None, VertexColorType::RGBA), 0U);
	EXPECT_GT(shape.createIndexedVertexBuffer(vertexBuffer, indexBuffer, NormalType::Normal), 0U);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "VertexFactory::Shape"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* Ave robustus! (2026-10-16, base item shape-merge-quantization-overflow): the merge grid converted a coordinate
 * divided by the cell side to int64_t without a range check — undefined behaviour beyond about ±9.2e14 (default cell
 * 1e-4), and for a NaN or an infinity (found by fuzz_mdx). On x86-64 every such value became INT64_MIN, so two
 * unrelated vertices far apart, or two NaN vertices, MERGED into one. A value without a representable cell is now
 * never merged. */
TEST(VertexFactoryShapeBuilder, verticesOutsideTheMergeGridAreNeverMerged)
{
	const EmEn::Base::Math::Vector< 3, float > up{0.0F, 1.0F, 0.0F};
	const auto nan = std::numeric_limits< float >::quiet_NaN();
	const auto infinity = std::numeric_limits< float >::infinity();

	Shape< float, uint32_t > shape;

	const auto farA = shape.addVertex({1.0e30F, 0.0F, 0.0F}, up);
	const auto farB = shape.addVertex({-2.0e30F, 0.0F, 0.0F}, up);
	const auto nanA = shape.addVertex({nan, 0.0F, 0.0F}, up);
	const auto nanB = shape.addVertex({nan, 0.0F, 0.0F}, up);
	const auto infA = shape.addVertex({infinity, 0.0F, 0.0F}, up);
	const auto infB = shape.addVertex({infinity, 0.0F, 0.0F}, up);

	EXPECT_NE(farA, farB) << "two vertices 3e30 apart were merged";
	EXPECT_NE(nanA, nanB) << "two NaN vertices were merged";
	EXPECT_NE(infA, infB) << "two infinite vertices were merged";
	EXPECT_EQ(shape.vertices().size(), 6U);

	/* An ordinary vertex still merges. */
	const auto ordinary = shape.addVertex({1.0F, 2.0F, 3.0F}, up);
	EXPECT_EQ(shape.addVertex({1.0F, 2.0F, 3.0F}, up), ordinary);

	/* The colors use the same grid. */
	const auto colorA = shape.addVertexColor({nan, 0.0F, 0.0F, 1.0F});
	EXPECT_NE(shape.addVertexColor({nan, 0.0F, 0.0F, 1.0F}), colorA) << "two NaN colors were merged";
}

/* Same grid in the batch pass: ShapeProcessor::deduplicateVertices() keeps every vertex without a representable cell. */
TEST(VertexFactoryShapeBuilder, deduplicationNeverMergesVerticesOutsideTheGrid)
{
	const EmEn::Base::Math::Vector< 3, float > up{0.0F, 1.0F, 0.0F};
	const auto nan = std::numeric_limits< float >::quiet_NaN();

	Shape< float, uint32_t > shape;

	static_cast< void >(shape.saveVertex({1.0e30F, 0.0F, 0.0F}, up));
	static_cast< void >(shape.saveVertex({-2.0e30F, 0.0F, 0.0F}, up));
	static_cast< void >(shape.saveVertex({nan, 0.0F, 0.0F}, up));
	static_cast< void >(shape.saveVertex({nan, 0.0F, 0.0F}, up));
	/* A real duplicate pair, so the pass is not vacuous. */
	static_cast< void >(shape.saveVertex({1.0F, 2.0F, 3.0F}, up));
	static_cast< void >(shape.saveVertex({1.0F, 2.0F, 3.0F}, up));

	ShapeTriangle< float > first{0, 1, 2};
	ShapeTriangle< float > second{3, 4, 5};
	shape.addTriangle(first);
	shape.addTriangle(second);

	ShapeProcessor< float, uint32_t > processor{shape};

	EXPECT_EQ(processor.deduplicateVertices(), 1U) << "only the real duplicate may go";
	EXPECT_EQ(shape.vertices().size(), 5U);
}

namespace
{
	/**
	 * @brief Returns the three corner angles of a triangle.
	 * @param pointA The first corner.
	 * @param pointB The second corner.
	 * @param pointC The third corner.
	 * @return std::array< float, 3 >
	 */
	std::array< float, 3 >
	cornerAngles (const EmEn::Base::Math::Vector< 3, float > & pointA, const EmEn::Base::Math::Vector< 3, float > & pointB, const EmEn::Base::Math::Vector< 3, float > & pointC) noexcept
	{
		using Vec = EmEn::Base::Math::Vector< 3, float >;

		const auto angle = [] (const Vec & corner, const Vec & first, const Vec & second) {
			const auto toFirst = (first - corner).normalized();
			const auto toSecond = (second - corner).normalized();

			return std::acos(std::clamp(Vec::dotProduct(toFirst, toSecond), -1.0F, 1.0F));
		};

		return {angle(pointA, pointB, pointC), angle(pointB, pointC, pointA), angle(pointC, pointA, pointB)};
	}
}

/* 2026-10-19: generateUVUnwrap() (LSCM) had NEVER compiled — two const maps written to, from a clang-tidy mass fix,
 * invisible because no code instantiated it (base test_TemplateInstantiation.cpp guards that now). A cube's faces are
 * planar charts (90° between them, above the 66° seam threshold): LSCM maps a planar chart conformally, so every UV
 * triangle keeps the angles of its 3D triangle, inside [0, 1]². */
TEST(VertexFactoryShapeProcessor, uvUnwrapMapsPlanarChartsConformallyInsideTheUnitSquare)
{
	auto shape = ShapeGenerator::generateCuboid< float, uint32_t >(1.0F, 2.0F, 3.0F);

	ASSERT_FALSE(shape.empty());

	ShapeProcessor< float, uint32_t > processor{shape};

	ASSERT_TRUE(processor.generateUVUnwrap());

	for ( const auto & vertex : shape.vertices() )
	{
		const auto & uv = vertex.textureCoordinates();

		ASSERT_TRUE(std::isfinite(uv[0]) && std::isfinite(uv[1]));
		EXPECT_GE(uv[0], -1.0e-4F);
		EXPECT_LE(uv[0], 1.0F + 1.0e-4F);
		EXPECT_GE(uv[1], -1.0e-4F);
		EXPECT_LE(uv[1], 1.0F + 1.0e-4F);
	}

	for ( const auto & triangle : shape.triangles() )
	{
		const auto & vertexA = shape.vertex(triangle.vertexIndex(0));
		const auto & vertexB = shape.vertex(triangle.vertexIndex(1));
		const auto & vertexC = shape.vertex(triangle.vertexIndex(2));

		const auto flatten = [] (const auto & vertex) {
			return EmEn::Base::Math::Vector< 3, float >{vertex.textureCoordinates()[0], vertex.textureCoordinates()[1], 0.0F};
		};

		const auto angles3D = cornerAngles(vertexA.position(), vertexB.position(), vertexC.position());
		const auto anglesUV = cornerAngles(flatten(vertexA), flatten(vertexB), flatten(vertexC));

		EXPECT_NEAR(anglesUV[0], angles3D[0], 1.0e-3F);
		EXPECT_NEAR(anglesUV[1], angles3D[1], 1.0e-3F);
		EXPECT_NEAR(anglesUV[2], angles3D[2], 1.0e-3F);
	}
}

/* A smooth closed surface is one chart without a boundary (the pinned pair comes from all its vertices): the result
 * is distorted, but finite and inside the unit square. */
TEST(VertexFactoryShapeProcessor, uvUnwrapOfAClosedSmoothSurfaceStaysFinite)
{
	auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 12U, 6U);

	ShapeProcessor< float, uint32_t > processor{shape};

	ASSERT_TRUE(processor.generateUVUnwrap());

	for ( const auto & vertex : shape.vertices() )
	{
		const auto & uv = vertex.textureCoordinates();

		ASSERT_TRUE(std::isfinite(uv[0]) && std::isfinite(uv[1]));
		EXPECT_GE(uv[0], -1.0e-4F);
		EXPECT_LE(uv[0], 1.0F + 1.0e-4F);
		EXPECT_GE(uv[1], -1.0e-4F);
		EXPECT_LE(uv[1], 1.0F + 1.0e-4F);
	}

	for ( const auto & triangle : shape.triangles() )
	{
		for ( uint32_t corner = 0; corner < 3; ++corner )
		{
			ASSERT_LT(triangle.vertexIndex(corner), shape.vertices().size());
		}
	}
}

namespace
{
	/* 64 copies of one right triangle, apart on X (integer coordinates: every copy flattens to the same bits), so every
	 * packing key ties. 64 is far above the 16 elements under which libstdc++'s std::sort falls back on an insertion
	 * sort, which keeps equal elements in order and would hide the defect. */
	[[nodiscard]]
	Shape< float, uint32_t >
	congruentTriangles ()
	{
		Shape< float, uint32_t > shape;
		const EmEn::Base::Math::Vector< 3, float > normal{0.0F, 0.0F, 1.0F};

		for ( uint32_t copy = 0; copy < 64; ++copy )
		{
			const auto x = static_cast< float >(copy * 3U);
			const auto a = shape.saveVertex({x, 0.0F, 0.0F}, normal);
			const auto b = shape.saveVertex({x + 1.0F, 0.0F, 0.0F}, normal);
			const auto c = shape.saveVertex({x, 1.0F, 0.0F}, normal);
			ShapeTriangle< float > triangle{a, b, c};
			shape.addTriangle(triangle);
		}

		return shape;
	}

	/* True when the triangles were packed in their own order: shelf after shelf, left to right inside a shelf. */
	[[nodiscard]]
	bool
	packedInTriangleOrder (const Shape< float, uint32_t > & shape, std::string & failure)
	{
		const auto corner = [&shape] (const ShapeTriangle< float > & triangle) {
			std::array< float, 2 > lowest{std::numeric_limits< float >::max(), std::numeric_limits< float >::max()};

			for ( uint32_t index = 0; index < 3; ++index )
			{
				const auto & uv = shape.vertex(triangle.vertexIndex(index)).textureCoordinates();
				lowest[0] = std::min(lowest[0], uv[0]);
				lowest[1] = std::min(lowest[1], uv[1]);
			}

			return lowest;
		};

		for ( size_t index = 1; index < shape.triangles().size(); ++index )
		{
			const auto previous = corner(shape.triangles()[index - 1]);
			const auto current = corner(shape.triangles()[index]);
			const bool nextShelf = current[1] > previous[1];
			const bool sameShelfRightward = current[1] == previous[1] && current[0] > previous[0];

			if ( !nextShelf && !sameShelfRightward )
			{
				failure = "triangle " + std::to_string(index) + " packed before triangle " + std::to_string(index - 1);

				return false;
			}
		}

		return true;
	}
}

/* 2026-12-20 (item lightmap-uv-order-depends-on-the-standard-library): the lightmap packing sorted the triangles by
 * height alone with std::sort, which leaves equal elements in an order of the standard library's choosing — libstdc++
 * and MSVC's STL gave the decimator's sphere48-normalmap two different UV layouts. Ties now go to the lower triangle. */
TEST(VertexFactoryShapeProcessor, lightmapPackingBreaksHeightTiesOnTheTriangleIndex)
{
	auto shape = congruentTriangles();

	ShapeProcessor< float, uint32_t > processor{shape};

	ASSERT_TRUE(processor.generateLightmapUV());
	ASSERT_EQ(shape.triangles().size(), 64U);

	std::string failure;

	EXPECT_TRUE(packedInTriangleOrder(shape, failure)) << failure;
}

/* The same defect in the chart packing of the UV unwrap: disjoint triangles are one chart each, all as tall. */
TEST(VertexFactoryShapeProcessor, uvUnwrapPackingBreaksHeightTiesOnTheChartIndex)
{
	auto shape = congruentTriangles();

	ShapeProcessor< float, uint32_t > processor{shape};

	ASSERT_TRUE(processor.generateUVUnwrap());
	ASSERT_EQ(shape.triangles().size(), 64U);

	std::string failure;

	EXPECT_TRUE(packedInTriangleOrder(shape, failure)) << failure;
}

/* 2026-10-19: getDistances() took a vector of vectors and read position() on it — it had never compiled — and
 * getDistancesAggregate() dereferenced end() for fewer than two vertices. */
TEST(VertexFactoryShapeBuilder, distancesBetweenEveryPairOfVertices)
{
	using Vertex = ShapeVertex< float >;

	const std::vector< Vertex > vertices{
		Vertex{{0.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
		Vertex{{3.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}},
		Vertex{{3.0F, 4.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}
	};

	const auto distances = ShapeBuilder< float, uint32_t >::getDistances(vertices);

	ASSERT_EQ(distances.size(), 3U);
	EXPECT_FLOAT_EQ(distances[0], 3.0F);
	EXPECT_FLOAT_EQ(distances[1], 5.0F);
	EXPECT_FLOAT_EQ(distances[2], 4.0F);

	const auto aggregate = ShapeBuilder< float, uint32_t >::getDistancesAggregate(vertices);

	EXPECT_FLOAT_EQ(aggregate[0], 3.0F);
	EXPECT_FLOAT_EQ(aggregate[1], 5.0F);
	EXPECT_FLOAT_EQ(aggregate[2], 4.0F);

	const std::vector< Vertex > single{vertices.front()};

	EXPECT_TRUE((ShapeBuilder< float, uint32_t >::getDistances(single).empty()));
	EXPECT_EQ((ShapeBuilder< float, uint32_t >::getDistancesAggregate(single)), (std::array< float, 3 >{0.0F, 0.0F, 0.0F}));
	EXPECT_EQ((ShapeBuilder< float, uint32_t >::getDistancesAggregate({})), (std::array< float, 3 >{0.0F, 0.0F, 0.0F}));
}

/* 2026-10-19: merge(shape, frame) called a CartesianFrame::modelMatrix() that does not exist, and mergeList() merged
 * the whole list into itself — neither had ever compiled. */
TEST(VertexFactoryShapeAssembler, mergeAtAFrameAndMergeAList)
{
	const auto cube = ShapeGenerator::generateCuboid< float, uint32_t >(1.0F, 1.0F, 1.0F);

	ASSERT_FALSE(cube.empty());

	Shape< float, uint32_t > placed;
	ShapeAssembler< float, uint32_t > assembler{placed};

	ASSERT_TRUE(assembler.merge(cube, EmEn::Base::Math::CartesianFrame< float >{10.0F, 0.0F, 0.0F}));
	ASSERT_EQ(placed.vertices().size(), cube.vertices().size());

	for ( size_t index = 0; index < cube.vertices().size(); ++index )
	{
		EXPECT_NEAR(placed.vertices()[index].position()[0], cube.vertices()[index].position()[0] + 10.0F, 1.0e-5F);
		EXPECT_NEAR(placed.vertices()[index].position()[1], cube.vertices()[index].position()[1], 1.0e-5F);
		EXPECT_NEAR(placed.vertices()[index].position()[2], cube.vertices()[index].position()[2], 1.0e-5F);
	}

	/* Three sizes: the builder merges identical vertices, three equal cubes would share theirs. */
	const std::vector< Shape< float, uint32_t > > shapes{
		cube,
		ShapeGenerator::generateCuboid< float, uint32_t >(2.0F, 2.0F, 2.0F),
		ShapeGenerator::generateCuboid< float, uint32_t >(3.0F, 3.0F, 3.0F)
	};
	const auto merged = ShapeAssembler< float, uint32_t >::mergeList(shapes);

	EXPECT_EQ(merged.vertices().size(), cube.vertices().size() * 3);
	EXPECT_EQ(merged.triangles().size(), cube.triangles().size() * 3);
	const auto none = ShapeAssembler< float, uint32_t >::mergeList({});

	EXPECT_TRUE(none.empty());
}

namespace
{
	/* One skeletal layout of a vertex buffer: its influence slots, and whether their weights follow. */
	struct SkeletalLayout final
	{
		SkeletalAnimationType type;
		size_t slotCount;
		bool weighted;
	};

	/* A sphere whose vertices use two of their four influence slots (matrices 3 and 5): the two others keep the -1
	 * of an unused slot, and its zero weight. */
	[[nodiscard]]
	Shape< float, uint32_t >
	twoInfluencesShape () noexcept
	{
		auto shape = ShapeGenerator::generateSphere< float, uint32_t >(1.0F, 8U, 4U);

		for ( uint32_t vertexIndex = 0; vertexIndex < shape.vertices().size(); ++vertexIndex )
		{
			shape.setVertexSkinning(vertexIndex, {3, 5, -1, -1}, {0.75F, 0.25F, 0.0F, 0.0F});
		}

		return shape;
	}

	/* Whether one vertex of a buffer made from twoInfluencesShape() (position, the influence slots, their weights)
	 * holds its two used slots as they are, matrix 0 in every unused slot and a zero weight on it. */
	[[nodiscard]]
	bool
	unusedSlotsNameMatrixZero (std::span< const float > vertex, const SkeletalLayout & layout) noexcept
	{
		const auto influences = vertex.subspan(3, layout.slotCount);

		if ( std::lround(influences[0]) != 3 || std::lround(influences[1]) != 5 )
		{
			return false;
		}

		if ( !std::ranges::all_of(influences.subspan(2), [] (float influence) { return std::lround(influence) == 0; }) )
		{
			return false;
		}

		if ( !layout.weighted )
		{
			return true;
		}

		const auto unusedWeights = vertex.subspan(3 + layout.slotCount + 2, layout.slotCount - 2);

		return std::ranges::all_of(unusedWeights, [] (float weight) { return std::fpclassify(weight) == FP_ZERO; });
	}

	/* The number of vertices of the buffer the shape writes for a layout that break unusedSlotsNameMatrixZero(); every
	 * vertex is counted when the buffer does not have the layout's size at all. */
	[[nodiscard]]
	size_t
	wrongSkeletalVertexCount (const Shape< float, uint32_t > & shape, const SkeletalLayout & layout, bool indexed) noexcept
	{
		std::vector< float > vertexBuffer;
		std::vector< uint32_t > indexBuffer;

		const size_t elementCount = indexed ?
			shape.createIndexedVertexBuffer(vertexBuffer, indexBuffer, NormalType::None, TextureCoordinatesType::None, VertexColorType::None, layout.type) :
			shape.createVertexBuffer(vertexBuffer, NormalType::None, TextureCoordinatesType::None, VertexColorType::None, layout.type);

		/* Position (3), the influence slots, then their weights. */
		const size_t expectedElementCount = 3U + (layout.slotCount * (layout.weighted ? 2U : 1U));

		if ( elementCount != expectedElementCount || vertexBuffer.empty() || vertexBuffer.size() % elementCount != 0U )
		{
			return shape.vertices().size();
		}

		const std::span< const float > buffer{vertexBuffer};
		size_t wrong = 0;

		for ( size_t offset = 0; offset < buffer.size(); offset += elementCount )
		{
			if ( !unusedSlotsNameMatrixZero(buffer.subspan(offset, elementCount), layout) )
			{
				++wrong;
			}
		}

		return wrong;
	}
}

/* An unused influence slot is -1 in a ShapeVertex (the convention of the CPU side). A vertex buffer is read by shaders,
 * which index the skinning matrices with EVERY slot, used or not: a negative index there is a read outside the matrices
 * (reported on a hardware device by the GPU-assisted validation, 2026-11-16). So the buffer names matrix 0 in an unused
 * slot, and the slot's zero weight keeps that matrix out of the blend. */
TEST(VertexFactoryShape, anUnusedInfluenceSlotIsWrittenAsMatrixZero)
{
	const auto shape = twoInfluencesShape();

	const std::array< SkeletalLayout, 4 > layouts{{
		{.type = SkeletalAnimationType::Weighted4, .slotCount = 4, .weighted = true},
		{.type = SkeletalAnimationType::Weighted3, .slotCount = 3, .weighted = true},
		{.type = SkeletalAnimationType::Average4, .slotCount = 4, .weighted = false},
		{.type = SkeletalAnimationType::Average3, .slotCount = 3, .weighted = false}
	}};

	for ( const auto & layout : layouts )
	{
		EXPECT_EQ(wrongSkeletalVertexCount(shape, layout, false), 0U) << "vertices with something else than matrix 0 in an unused slot (" << layout.slotCount << " slots, weighted: " << layout.weighted << ')';
		EXPECT_EQ(wrongSkeletalVertexCount(shape, layout, true), 0U) << "the same, in an indexed vertex buffer (" << layout.slotCount << " slots, weighted: " << layout.weighted << ')';
	}

	/* The -1 stays the convention of the CPU side: writing a buffer changes nothing in the shape. */
	EXPECT_EQ(shape.vertexInfluences(0)[EmEn::Base::Math::Z], -1);
	EXPECT_EQ(shape.vertexInfluences(0)[EmEn::Base::Math::W], -1);
}

/* 2026-12-20, MSVC AddressSanitizer: ShapeProcessor copied a vertex with Shape::saveVertex(), then read the source vertex's
 * tangent through a reference into the vector saveVertex() had just reallocated — a heap-use-after-free, in
 * generateLightmapUV() (found by lightmapPackingBreaksHeightTiesOnTheTriangleIndex) and in generateUVUnwrap(), which no
 * test called. Two triangles folded at 90 degrees share an edge: two charts, two shared vertices to copy. The vertex
 * vector is shrunk to its size first, so the first copy reallocates with every standard library. */
TEST(VertexFactoryShapeProcessor, uvUnwrapCopiesASharedVertexWithoutReadingAFreedOne)
{
	Shape< float, uint32_t > shape;
	const EmEn::Base::Math::Vector< 3, float > up{0.0F, 0.0F, 1.0F};
	const EmEn::Base::Math::Vector< 3, float > side{0.0F, -1.0F, 0.0F};
	const auto a = shape.saveVertex({0.0F, 0.0F, 0.0F}, up);
	const auto b = shape.saveVertex({1.0F, 0.0F, 0.0F}, up);
	const auto c = shape.saveVertex({0.0F, 1.0F, 0.0F}, up);
	const auto d = shape.saveVertex({0.0F, 0.0F, 1.0F}, side);
	ShapeTriangle< float > flat{a, b, c};
	ShapeTriangle< float > folded{b, a, d};
	shape.addTriangle(flat);
	shape.addTriangle(folded);
	ASSERT_TRUE(shape.computeTriangleNormal());
	shape.vertices().shrink_to_fit();

	ShapeProcessor< float, uint32_t > processor{shape};

	ASSERT_TRUE(processor.generateUVUnwrap());

	/* a and b copied once each, for the second chart. */
	EXPECT_EQ(shape.vertices().size(), 6U);

	for ( const auto & triangle : shape.triangles() )
	{
		for ( uint32_t corner = 0; corner < 3; ++corner )
		{
			ASSERT_LT(triangle.vertexIndex(corner), shape.vertices().size());
		}
	}
}
