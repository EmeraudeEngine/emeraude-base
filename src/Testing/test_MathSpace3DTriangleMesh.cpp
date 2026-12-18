/*
 * src/Testing/test_MathSpace3DTriangleMesh.cpp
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
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/Contacts/BoxTriangle.hpp"
#include "Math/Space3D/Contacts/CapsuleTriangle.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Contacts/InternalEdge.hpp"
#include "Math/Space3D/Contacts/SphereTriangle.hpp"
#include "Math/Space3D/OrientedBox.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Space3D/TriangleMesh.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

using namespace EmEn::Base::Math;
using namespace EmEn::Base::Math::Space3D;

namespace
{
	using Vec3 = Vector< 3, float >;
	using Mesh = TriangleMesh< float >;

	constexpr float Tolerance{1.0e-5F};
	constexpr float FiveDegrees{0.99619470F};

	/** A 32-bit LCG (Numerical Recipes constants): the same draws on every platform. */
	class Draw final
	{
		public:

			explicit Draw (uint32_t seed) noexcept : m_state{seed} {}

			float
			uniform (float low, float high) noexcept
			{
				m_state = (m_state * 1664525U) + 1013904223U;

				return low + ((high - low) * (static_cast< float >(m_state >> 8U) / 16777216.0F));
			}

			Vec3
			vector (float low, float high) noexcept
			{
				const auto x = this->uniform(low, high);
				const auto y = this->uniform(low, high);
				const auto z = this->uniform(low, high);

				return {x, y, z};
			}

		private:

			uint32_t m_state;
	};

	/** The index of the built triangle equal to (a, b, c) up to a rotation of its corners, or the count. */
	size_t
	findTriangle (const Mesh & mesh, const Vec3 & a, const Vec3 & b, const Vec3 & c)
	{
		for ( size_t index = 0; index < mesh.triangleCount(); ++index )
		{
			const auto & triangle = mesh.triangle(index);
			const auto & first = triangle.pointA();
			const auto & second = triangle.pointB();
			const auto & third = triangle.pointC();

			/* The three rotations of its corners (the winding kept). */
			if ( (first == a && second == b && third == c) || (second == a && third == b && first == c) || (third == a && first == b && second == c) )
			{
				return index;
			}
		}

		return mesh.triangleCount();
	}

	/** The flag of the edge (from, to) of a built triangle, whatever the rotation of its corners. */
	bool
	isEdgeActive (const Mesh & mesh, size_t index, const Vec3 & from, const Vec3 & to)
	{
		const auto & triangle = mesh.triangle(index);
		const auto matches = [&from, &to] (const Vec3 & a, const Vec3 & b) {
			return (a == from && b == to) || (a == to && b == from);
		};

		if ( matches(triangle.pointA(), triangle.pointB()) )
		{
			return (mesh.activeEdges(index) & Mesh::EdgeABActive) != 0;
		}

		if ( matches(triangle.pointB(), triangle.pointC()) )
		{
			return (mesh.activeEdges(index) & Mesh::EdgeBCActive) != 0;
		}

		if ( matches(triangle.pointC(), triangle.pointA()) )
		{
			return (mesh.activeEdges(index) & Mesh::EdgeCAActive) != 0;
		}

		ADD_FAILURE() << "edge not found";

		return false;
	}

	/** A flat 2 × 2 quad on Y = 0 facing +Y, split along the diagonal (−1, 0, −1) → (1, 0, 1). */
	const std::vector< Vec3 > QuadVertices{{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, 1.0F}, {-1.0F, 0.0F, 1.0F}};
	/* Counter-clockwise seen from +Y: (B - A) × (C - A) points up. */
	const std::vector< uint32_t > QuadIndices{0, 2, 1, 0, 3, 2};

	/** A point within 1 mm of an edge is on it; a normal may lean by 1° (its sine) along the surface. */
	constexpr InternalEdge::Tolerances< float > EdgeTolerances{.featureDistance = 0.001F, .leaning = 0.01745241F};

	/** The correction under test, on a triangle of a mesh in its own space. */
	bool
	correct (const Mesh & mesh, size_t index, ContactManifold< float > & manifold)
	{
		return mesh.correctInternalEdgeNormal(index, EdgeTolerances, manifold);
	}

	/** The edge (0 for AB, 1 for BC, 2 for CA) of a built triangle that joins two points, or 3. */
	uint32_t
	edgeOf (const Mesh & mesh, size_t index, const Vec3 & from, const Vec3 & to)
	{
		const auto & triangle = mesh.triangle(index);

		for ( uint32_t edge = 0; edge < 3; ++edge )
		{
			const auto & start = InternalEdge::cornerOf(triangle, edge);
			const auto & end = InternalEdge::cornerOf(triangle, (edge + 1) % 3);

			if ( (start == from && end == to) || (start == to && end == from) )
			{
				return edge;
			}
		}

		return 3;
	}

	/** The corner (0, 1, 2) of a built triangle that stands at a point, or 3. */
	uint32_t
	cornerAt (const Mesh & mesh, size_t index, const Vec3 & point)
	{
		const auto & triangle = mesh.triangle(index);

		for ( uint32_t corner = 0; corner < 3; ++corner )
		{
			if ( InternalEdge::cornerOf(triangle, corner) == point )
			{
				return corner;
			}
		}

		return 3;
	}

	/** A manifold of one point given by its place ON the triangle: the point of a manifold lies half a depth further. */
	ContactManifold< float >
	manifoldOn (const Vec3 & onTriangle, const Vec3 & normal, float depth)
	{
		ContactManifold< float > manifold;

		manifold.setNormal(normal);
		static_cast< void >(manifold.addPoint({onTriangle + (normal * (depth * 0.5F)), depth, 1U}));

		return manifold;
	}

	/** An indexed mesh. */
	struct Soup final
	{
		std::vector< Vec3 > vertices;
		std::vector< uint32_t > indices;
	};

	/** What makeRoof() builds. */
	struct RoofShape final
	{
		/** The angle of each side under the horizontal, in radians. */
		float slope{0.0F};
		/** The count of segments of 4 units along the ridge. */
		uint32_t segments{1};
	};

	/**
	 * A roof: a ridge along Z, centred on the origin, in segments of 4 units, each side going down by its slope under
	 * the horizontal over 2 units. Vertices: the ridge points first (segments + 1), then the left feet, then the right
	 * feet. The faces look up and out: (-sin, cos, 0) on the left, (sin, cos, 0) on the right.
	 */
	Soup
	makeRoof (const RoofShape & shape)
	{
		const auto run = 2.0F * cosine(shape.slope);
		const auto drop = 2.0F * sine(shape.slope);
		const auto points = shape.segments + 1;
		Soup soup;

		for ( const auto side : {0.0F, -1.0F, 1.0F} )
		{
			for ( uint32_t point = 0; point < points; ++point )
			{
				soup.vertices.emplace_back(side * run, side == 0.0F ? 0.0F : -drop, 4.0F * (static_cast< float >(point) - (0.5F * static_cast< float >(shape.segments))));
			}
		}

		for ( uint32_t segment = 0; segment < shape.segments; ++segment )
		{
			const auto ridge = segment;
			const auto left = points + segment;
			const auto right = (2 * points) + segment;

			soup.indices.insert(soup.indices.end(), {ridge, left, left + 1, ridge, left + 1, ridge + 1});
			soup.indices.insert(soup.indices.end(), {ridge, ridge + 1, right + 1, ridge, right + 1, right});
		}

		return soup;
	}

	constexpr float OneDegree{std::numbers::pi_v< float > / 180.0F};

	/** What makeGrid() builds. */
	struct GridShape final
	{
		/** The count of unit cells per side. */
		uint32_t cells{1};
		/** The heights are drawn within this distance of zero; 0 for a flat grid. */
		float relief{0.0F};
		/** The seed of those draws. */
		uint32_t seed{1};
	};

	/** A flat or rough grid of cells × cells unit cells from the origin, triangulated as (TL, BL, TR) + (BL, BR, TR). */
	Soup
	makeGrid (const GridShape & shape)
	{
		Draw draw{shape.seed};
		Soup soup;

		for ( uint32_t z = 0; z <= shape.cells; ++z )
		{
			for ( uint32_t x = 0; x <= shape.cells; ++x )
			{
				soup.vertices.emplace_back(static_cast< float >(x), shape.relief > 0.0F ? draw.uniform(-shape.relief, shape.relief) : 0.0F, static_cast< float >(z));
			}
		}

		const auto points = shape.cells + 1;

		for ( uint32_t z = 0; z < shape.cells; ++z )
		{
			for ( uint32_t x = 0; x < shape.cells; ++x )
			{
				const auto topLeft = (z * points) + x;
				const auto bottomLeft = topLeft + points;

				soup.indices.insert(soup.indices.end(), {topLeft, bottomLeft, topLeft + 1, bottomLeft, bottomLeft + 1, topLeft + 1});
			}
		}

		return soup;
	}
}

/* ===== Refusals ===== */

TEST(MathSpace3DTriangleMesh, RefusesInvalidInput)
{
	Mesh mesh;
	const std::vector< Vec3 > vertices{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};

	EXPECT_FALSE(mesh.build(vertices, std::vector< uint32_t >{}, FiveDegrees));
	EXPECT_FALSE(mesh.build(vertices, std::vector< uint32_t >{0, 1}, FiveDegrees));
	EXPECT_FALSE(mesh.build(vertices, std::vector< uint32_t >{0, 1, 3}, FiveDegrees));
	EXPECT_FALSE(mesh.build(vertices, std::vector< uint32_t >{0, 2, 1}, std::numeric_limits< float >::quiet_NaN()));
	EXPECT_FALSE(mesh.build(vertices, std::vector< uint32_t >{0, 2, 1}, 1.5F));

	const std::vector< Vec3 > notFinite{{0.0F, 0.0F, 0.0F}, {std::numeric_limits< float >::infinity(), 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};

	EXPECT_FALSE(mesh.build(notFinite, std::vector< uint32_t >{0, 2, 1}, FiveDegrees));

	/* Only degenerate triangles (collinear, repeated corner): nothing left. */
	const std::vector< Vec3 > collinear{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}};

	EXPECT_FALSE(mesh.build(collinear, std::vector< uint32_t >{0, 1, 2, 0, 0, 1}, FiveDegrees));
	EXPECT_TRUE(mesh.empty());
	EXPECT_TRUE(mesh.nodes().empty());
}

TEST(MathSpace3DTriangleMesh, SkipsDegenerateTriangles)
{
	Mesh mesh;
	const std::vector< Vec3 > vertices{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}};

	ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 1, 2, 0, 3, 1}, FiveDegrees));
	EXPECT_EQ(mesh.triangleCount(), 1U);

	/* The winding normal: (B - A) × (C - A) of (0,0,0) (0,0,1) (1,0,0) points up. */
	EXPECT_NEAR(mesh.normal(0)[Y], 1.0F, Tolerance);
}

/* ===== Hierarchy ===== */

TEST(MathSpace3DTriangleMesh, VisitMatchesBruteForce)
{
	Draw draw{20261002U};
	std::vector< Vec3 > vertices;
	std::vector< uint32_t > indices;

	for ( uint32_t index = 0; index < 600; ++index )
	{
		const auto center = draw.vector(-50.0F, 50.0F);

		vertices.push_back(center + draw.vector(-1.5F, 1.5F));
		vertices.push_back(center + draw.vector(-1.5F, 1.5F));
		vertices.push_back(center + draw.vector(-1.5F, 1.5F));
		indices.push_back(index * 3);
		indices.push_back((index * 3) + 1);
		indices.push_back((index * 3) + 2);
	}

	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, indices, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), 600U);

	for ( uint32_t query = 0; query < 300; ++query )
	{
		const auto center = draw.vector(-55.0F, 55.0F);
		const auto half = draw.vector(0.0F, 8.0F);
		const Vec3 lowest = center - half;
		const Vec3 highest = center + half;

		std::multiset< uint32_t > visited;

		mesh.visit(lowest, highest, [&visited] (uint32_t triangleIndex) {
			visited.insert(triangleIndex);
		});

		std::multiset< uint32_t > expected;

		for ( uint32_t index = 0; index < mesh.triangleCount(); ++index )
		{
			const auto & triangle = mesh.triangle(index);
			bool overlap = true;

			for ( size_t axis = 0; axis < 3; ++axis )
			{
				const auto low = std::min({triangle.pointA()[axis], triangle.pointB()[axis], triangle.pointC()[axis]});
				const auto high = std::max({triangle.pointA()[axis], triangle.pointB()[axis], triangle.pointC()[axis]});

				overlap = overlap && low <= highest[axis] && high >= lowest[axis];
			}

			if ( overlap )
			{
				expected.insert(index);
			}
		}

		ASSERT_EQ(visited, expected) << "query " << query;
	}
}

TEST(MathSpace3DTriangleMesh, HierarchyInvariants)
{
	Draw draw{7U};
	std::vector< Vec3 > vertices;
	std::vector< uint32_t > indices;

	for ( uint32_t index = 0; index < 1000; ++index )
	{
		const auto center = draw.vector(-20.0F, 20.0F);

		vertices.push_back(center + draw.vector(-0.5F, 0.5F));
		vertices.push_back(center + draw.vector(-0.5F, 0.5F));
		vertices.push_back(center + draw.vector(-0.5F, 0.5F));
		indices.push_back(index * 3);
		indices.push_back((index * 3) + 1);
		indices.push_back((index * 3) + 2);
	}

	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, indices, FiveDegrees));

	const auto & nodes = mesh.nodes();
	std::vector< uint32_t > covered(mesh.triangleCount(), 0);

	for ( size_t index = 0; index < nodes.size(); ++index )
	{
		const auto & node = nodes[index];

		if ( node.count > 0 )
		{
			EXPECT_LE(node.count, Mesh::MaxLeafTriangles);

			for ( uint32_t triangle = node.first; triangle < node.first + node.count; ++triangle )
			{
				++covered[triangle];

				for ( const auto & corner : {mesh.triangle(triangle).pointA(), mesh.triangle(triangle).pointB(), mesh.triangle(triangle).pointC()} )
				{
					for ( size_t axis = 0; axis < 3; ++axis )
					{
						EXPECT_GE(corner[axis], node.minimum[axis]);
						EXPECT_LE(corner[axis], node.maximum[axis]);
					}
				}
			}

			continue;
		}

		/* An inner node: its left child follows it, its right child is after it; both inside it. */
		ASSERT_LT(index + 1, nodes.size());
		ASSERT_GT(node.right, index + 1);
		ASSERT_LT(node.right, nodes.size());

		for ( const auto child : {index + 1, static_cast< size_t >(node.right)} )
		{
			for ( size_t axis = 0; axis < 3; ++axis )
			{
				EXPECT_GE(nodes[child].minimum[axis], node.minimum[axis]);
				EXPECT_LE(nodes[child].maximum[axis], node.maximum[axis]);
			}
		}
	}

	/* Every triangle in exactly one leaf. */
	EXPECT_TRUE(std::ranges::all_of(covered, [] (uint32_t count) { return count == 1; }));
}

TEST(MathSpace3DTriangleMesh, IdenticalTrianglesStayBounded)
{
	/* 200 copies of one triangle: no split separates them; the depth limit and the median keep the build finite. */
	std::vector< Vec3 > vertices{{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 0.0F}};
	std::vector< uint32_t > indices;

	for ( uint32_t index = 0; index < 200; ++index )
	{
		indices.insert(indices.end(), {0U, 1U, 2U});
	}

	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, indices, FiveDegrees));
	EXPECT_EQ(mesh.triangleCount(), 200U);

	uint32_t visited = 0;

	mesh.visit(Vec3{-1.0F, -1.0F, -1.0F}, Vec3{2.0F, 1.0F, 2.0F}, [&visited] (uint32_t) { ++visited; });

	EXPECT_EQ(visited, 200U);
}

/* ===== Active edges ===== */

TEST(MathSpace3DTriangleMesh, FlatDiagonalIsInactiveBordersActive)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), 2U);

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);
	const auto second = findTriangle(mesh, QuadVertices[0], QuadVertices[3], QuadVertices[2]);

	ASSERT_LT(first, 2U);
	ASSERT_LT(second, 2U);

	EXPECT_FALSE(isEdgeActive(mesh, first, QuadVertices[0], QuadVertices[2]));
	EXPECT_FALSE(isEdgeActive(mesh, second, QuadVertices[0], QuadVertices[2]));
	EXPECT_TRUE(isEdgeActive(mesh, first, QuadVertices[2], QuadVertices[1]));
	EXPECT_TRUE(isEdgeActive(mesh, first, QuadVertices[1], QuadVertices[0]));
	EXPECT_TRUE(isEdgeActive(mesh, second, QuadVertices[0], QuadVertices[3]));
	EXPECT_TRUE(isEdgeActive(mesh, second, QuadVertices[3], QuadVertices[2]));
}

TEST(MathSpace3DTriangleMesh, SplitVerticesAreWelded)
{
	/* The same quad, every triangle with its own vertices (as an exporter splits them by normal or UV). */
	const std::vector< Vec3 > vertices{QuadVertices[0], QuadVertices[2], QuadVertices[1], QuadVertices[0], QuadVertices[3], QuadVertices[2]};
	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 1, 2, 3, 4, 5}, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);

	ASSERT_LT(first, 2U);
	EXPECT_FALSE(isEdgeActive(mesh, first, QuadVertices[0], QuadVertices[2]));
}

TEST(MathSpace3DTriangleMesh, ConvexEdgeActiveConcaveInactive)
{
	/* A floor (Y = 0, facing up) meeting a wall. */
	const Vec3 a{0.0F, 0.0F, -1.0F};
	const Vec3 b{0.0F, 0.0F, 1.0F};

	{
		/* CONVEX: the floor x ∈ [-1, 0] and a wall going DOWN from its edge, facing +X (the top of a step). */
		const std::vector< Vec3 > vertices{a, b, {-1.0F, 0.0F, 0.0F}, {0.0F, -1.0F, 0.0F}};
		Mesh mesh;

		/* Floor (a, c, b): (c - a) × (b - a)... order chosen so that it faces +Y; the wall (a, b, d) faces +X. */
		ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 2, 1, 0, 1, 3}, FiveDegrees));
		ASSERT_EQ(mesh.triangleCount(), 2U);
		ASSERT_GT(mesh.normal(findTriangle(mesh, a, vertices[2], b))[Y], 0.9F);
		ASSERT_GT(mesh.normal(findTriangle(mesh, a, b, vertices[3]))[X], 0.9F);

		EXPECT_TRUE(isEdgeActive(mesh, findTriangle(mesh, a, vertices[2], b), a, b));
		EXPECT_TRUE(isEdgeActive(mesh, findTriangle(mesh, a, b, vertices[3]), a, b));
	}

	{
		/* CONCAVE: the floor x ∈ [0, 1] and a wall going UP from its edge, facing +X (the foot of a wall). */
		const std::vector< Vec3 > vertices{a, b, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
		Mesh mesh;

		ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 1, 2, 0, 3, 1}, FiveDegrees));
		ASSERT_EQ(mesh.triangleCount(), 2U);
		ASSERT_GT(mesh.normal(findTriangle(mesh, a, b, vertices[2]))[Y], 0.9F);
		ASSERT_GT(mesh.normal(findTriangle(mesh, a, vertices[3], b))[X], 0.9F);

		EXPECT_FALSE(isEdgeActive(mesh, findTriangle(mesh, a, b, vertices[2]), a, b));
		EXPECT_FALSE(isEdgeActive(mesh, findTriangle(mesh, a, vertices[3], b), a, b));
	}
}

TEST(MathSpace3DTriangleMesh, KnifeEdgeIsActive)
{
	/* Two triangles back to back on the same plane (a two-faced panel): opposite normals. */
	const std::vector< Vec3 > vertices{{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 1, 2, 0, 2, 1}, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), 2U);

	EXPECT_EQ(mesh.activeEdges(0), Mesh::EdgeABActive | Mesh::EdgeBCActive | Mesh::EdgeCAActive);
	EXPECT_EQ(mesh.activeEdges(1), Mesh::EdgeABActive | Mesh::EdgeBCActive | Mesh::EdgeCAActive);
}

/* ===== Internal edge correction ===== */

TEST(MathSpace3DTriangleMesh, InternalEdgeNormalBecomesTheFaceNormal)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);

	ASSERT_LT(first, 2U);

	/* A sphere above the diagonal, its normal leaning (from the body DOWN to the triangle, tilted towards −X). */
	ContactManifold< float > manifold;
	const Vec3 leaning = Vec3{-0.3F, -1.0F, 0.3F}.normalized();

	manifold.setNormal(leaning);
	static_cast< void >(manifold.addPoint({Vec3{0.0F, 0.0F, 0.0F}, 0.02F, 7U}));

	ASSERT_TRUE(correct(mesh, first, manifold));
	EXPECT_NEAR(manifold.normal()[X], 0.0F, Tolerance);
	EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
	EXPECT_NEAR(manifold.normal()[Z], 0.0F, Tolerance);
	ASSERT_EQ(manifold.points().size(), 1U);
	EXPECT_NEAR(manifold.points()[0].depth(), 0.02F * Vec3::dotProduct(leaning, Vec3{0.0F, -1.0F, 0.0F}), Tolerance);
	EXPECT_EQ(manifold.points()[0].featureId(), 7U);
}

TEST(MathSpace3DTriangleMesh, ActiveEdgeNormalIsKept)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);

	/* On the border edge (1, 0, -1) → (1, 0, 1), from a body beyond it: active, the normal that leaves the triangle
	 * stays. */
	ContactManifold< float > manifold;
	const Vec3 leaning = Vec3{-0.6F, -0.8F, 0.0F}.normalized();

	manifold.setNormal(leaning);
	static_cast< void >(manifold.addPoint({Vec3{1.0F, 0.0F, 0.2F}, 0.02F, 4U}));

	EXPECT_FALSE(correct(mesh, first, manifold));
	EXPECT_NEAR(manifold.normal()[X], leaning[X], Tolerance);
	EXPECT_NEAR(manifold.normal()[Y], leaning[Y], Tolerance);
}

TEST(MathSpace3DTriangleMesh, BackSideCorrectionFacesTheBody)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);

	/* A body UNDER the quad (its normal from the body up to the triangle, leaning): corrected to +Y. */
	ContactManifold< float > manifold;

	manifold.setNormal(Vec3{0.3F, 1.0F, 0.0F}.normalized());
	static_cast< void >(manifold.addPoint({Vec3{0.0F, 0.0F, 0.0F}, 0.01F, 1U}));

	ASSERT_TRUE(correct(mesh, first, manifold));
	EXPECT_NEAR(manifold.normal()[Y], 1.0F, Tolerance);
}

TEST(MathSpace3DTriangleMesh, SweepHitNormalOnInternalEdge)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);
	const auto & triangle = mesh.triangle(first);
	const Mesh::Surroundings around{mesh, first};

	/* A sweep's hit on the diagonal with a leaning surface normal (towards the caster, above): the face normal. */
	Vec3 normal = Vec3{0.4F, 1.0F, -0.4F}.normalized();

	ASSERT_TRUE(correctInternalEdgeNormal(triangle, mesh.normal(first), around, EdgeTolerances, Vec3{0.0F, 0.0F, 0.0F}, normal));
	EXPECT_NEAR(normal[Y], 1.0F, Tolerance);

	/* On a border edge, from beyond it: kept. */
	Vec3 border = Vec3{0.6F, 0.8F, 0.0F}.normalized();

	EXPECT_FALSE(correctInternalEdgeNormal(triangle, mesh.normal(first), around, EdgeTolerances, Vec3{1.0F, 0.0F, 0.2F}, border));
	EXPECT_NEAR(border[X], 0.6F, Tolerance);
}

/* ===== The neighbours ===== */

namespace
{
	/** One edge of one triangle of a built mesh. */
	struct MeshEdge final
	{
		size_t triangle{0};
		uint32_t edge{0};
	};

	/** Whether the two ends of an edge lie on one side of a grid of `cells` unit cells from the origin. */
	bool
	isOnGridSide (const Vec3 & start, const Vec3 & end, uint32_t cells)
	{
		const auto last = static_cast< float >(cells);
		const auto alongZ = start[X] == end[X] && (start[X] == 0.0F || start[X] == last);
		const auto alongX = start[Z] == end[Z] && (start[Z] == 0.0F || start[Z] == last);

		return alongZ || alongX;
	}

	/**
	 * Whether the triangle across an edge holds that edge, its apex off it, and names the first triangle back over it
	 * with the first one's own apex.
	 */
	bool
	isNamedBack (const Mesh & mesh, const MeshEdge & at, const Mesh::Neighbour & across)
	{
		if ( across.triangle >= mesh.triangleCount() || across.apexCorner >= 3U || across.triangle == at.triangle )
		{
			return false;
		}

		const auto & triangle = mesh.triangle(at.triangle);
		const auto back = edgeOf(mesh, across.triangle, InternalEdge::cornerOf(triangle, at.edge), InternalEdge::cornerOf(triangle, (at.edge + 1U) % 3U));

		if ( back >= 3U || across.apexCorner != (back + 2U) % 3U )
		{
			return false;
		}

		const auto returned = mesh.neighbourAcross(across.triangle, back);

		return returned.has_value() && returned->triangle == at.triangle && returned->apexCorner == (at.edge + 2U) % 3U;
	}

	/** The edges of the triangles of a built grid, counted by what lies across. */
	struct EdgeCensus final
	{
		/** No triangle across, on a side of the grid. */
		size_t borders{0};
		/** No triangle across, though inside the grid. */
		size_t orphans{0};
		/** A triangle across that does not hold the edge, or does not name the first one back. */
		size_t misjoined{0};
	};

	/** Counts the three edges of every triangle of a built grid of `cells` unit cells from the origin. */
	EdgeCensus
	edgeCensus (const Mesh & mesh, uint32_t cells)
	{
		EdgeCensus census;

		for ( size_t index = 0; index < mesh.triangleCount(); ++index )
		{
			const auto & triangle = mesh.triangle(index);

			for ( uint32_t edge = 0; edge < 3; ++edge )
			{
				const auto across = mesh.neighbourAcross(index, edge);

				if ( across.has_value() )
				{
					census.misjoined += isNamedBack(mesh, {.triangle = index, .edge = edge}, *across) ? 0U : 1U;
				}
				else if ( isOnGridSide(InternalEdge::cornerOf(triangle, edge), InternalEdge::cornerOf(triangle, (edge + 1U) % 3U), cells) )
				{
					++census.borders;
				}
				else
				{
					++census.orphans;
				}
			}
		}

		return census;
	}

	/** A point of a grid of makeGrid(), by its column and its row. */
	struct GridPoint final
	{
		uint32_t x{0};
		uint32_t z{0};
	};

	/** The vertex of a point of a grid of `cells` cells per side. */
	const Vec3 &
	vertexAt (const Soup & grid, uint32_t cells, const GridPoint & at)
	{
		return grid.vertices[(size_t{at.z} * (cells + 1U)) + at.x];
	}

	/** The vertices an edge joins to a point of such a grid: its neighbours on each axis and the ends of its diagonals. */
	std::vector< Vec3 >
	joinedTo (const Soup & grid, uint32_t cells, const GridPoint & at)
	{
		std::vector< Vec3 > joined;

		if ( at.x < cells ) { joined.push_back(vertexAt(grid, cells, {.x = at.x + 1, .z = at.z})); }
		if ( at.x > 0 ) { joined.push_back(vertexAt(grid, cells, {.x = at.x - 1, .z = at.z})); }
		if ( at.z < cells ) { joined.push_back(vertexAt(grid, cells, {.x = at.x, .z = at.z + 1})); }
		if ( at.z > 0 ) { joined.push_back(vertexAt(grid, cells, {.x = at.x, .z = at.z - 1})); }
		if ( at.x < cells && at.z > 0 ) { joined.push_back(vertexAt(grid, cells, {.x = at.x + 1, .z = at.z - 1})); }
		if ( at.x > 0 && at.z < cells ) { joined.push_back(vertexAt(grid, cells, {.x = at.x - 1, .z = at.z + 1})); }

		return joined;
	}

	using Triple = std::array< float, 3 >;

	/** The components of some points, sorted: two lists of the same points then compare equal. */
	template< typename range_t >
	std::vector< Triple >
	sortedTriples (const range_t & points)
	{
		std::vector< Triple > triples;

		triples.reserve(points.size());

		for ( const auto & point : points )
		{
			triples.push_back({point[X], point[Y], point[Z]});
		}

		std::ranges::sort(triples);

		return triples;
	}

	/** The fans a built mesh lists around one of its points, from each triangle that holds it. */
	struct FanCensus final
	{
		/** The triangles that hold the point. */
		size_t holders{0};
		/** Those whose fan is whole and holds exactly the vertices expected. */
		size_t exact{0};
	};

	/** Counts them, against the vertices an edge joins to the point. */
	FanCensus
	fanCensus (const Mesh & mesh, const Vec3 & point, const std::vector< Vec3 > & joined)
	{
		const auto expected = sortedTriples(joined);
		FanCensus census;

		for ( size_t index = 0; index < mesh.triangleCount(); ++index )
		{
			const auto corner = cornerAt(mesh, index, point);

			if ( corner == 3 )
			{
				continue;
			}

			++census.holders;

			InternalEdge::Fan< float > fan;

			if ( mesh.fanAround(index, corner, fan) && sortedTriples(fan) == expected )
			{
				++census.exact;
			}
		}

		return census;
	}

	/** A cone: its tip (the first vertex) joined to `sides` points of a circle. */
	Soup
	makeCone (uint32_t sides)
	{
		Soup soup;

		soup.vertices.emplace_back(0.0F, 1.0F, 0.0F);

		for ( uint32_t side = 0; side < sides; ++side )
		{
			const auto angle = 2.0F * std::numbers::pi_v< float > * static_cast< float >(side) / static_cast< float >(sides);

			soup.vertices.emplace_back(cosine(angle), 0.0F, sine(angle));
		}

		for ( uint32_t side = 0; side < sides; ++side )
		{
			soup.indices.insert(soup.indices.end(), {0U, 1U + ((side + 1) % sides), 1U + side});
		}

		return soup;
	}
}

TEST(MathSpace3DTriangleMesh, TheDiagonalJoinsTheTwoTrianglesOfAQuad)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);
	const auto second = findTriangle(mesh, QuadVertices[0], QuadVertices[3], QuadVertices[2]);

	ASSERT_LT(first, 2U);
	ASSERT_LT(second, 2U);

	const auto diagonal = edgeOf(mesh, first, QuadVertices[0], QuadVertices[2]);

	ASSERT_LT(diagonal, 3U);

	const auto across = mesh.neighbourAcross(first, diagonal);

	ASSERT_TRUE(across.has_value());

	const auto neighbour = across.value_or(Mesh::Neighbour{});

	EXPECT_EQ(neighbour.triangle, second);
	EXPECT_EQ(neighbour.apexCorner, cornerAt(mesh, second, QuadVertices[3]));

	Vec3 apex;

	ASSERT_TRUE(mesh.apexAcross(first, diagonal, apex));
	EXPECT_EQ(apex, QuadVertices[3]);
	ASSERT_TRUE(mesh.apexAcross(second, edgeOf(mesh, second, QuadVertices[0], QuadVertices[2]), apex));
	EXPECT_EQ(apex, QuadVertices[1]);

	/* The borders have no triangle across. */
	EXPECT_FALSE(mesh.neighbourAcross(first, (diagonal + 1) % 3).has_value());
	EXPECT_FALSE(mesh.neighbourAcross(first, (diagonal + 2) % 3).has_value());
	EXPECT_FALSE(mesh.apexAcross(first, (diagonal + 1) % 3, apex));
}

TEST(MathSpace3DTriangleMesh, NeighboursFollowTheHierarchyOrder)
{
	/* 288 triangles: the hierarchy moves them, each neighbour must follow its triangle. */
	constexpr uint32_t Cells{12};
	const auto grid = makeGrid({.cells = Cells, .relief = 0.4F, .seed = 20261218U});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(grid.vertices, grid.indices, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), size_t{Cells} * Cells * 2);

	const auto census = edgeCensus(mesh, Cells);

	/* Only a side of the grid has no triangle across. */
	EXPECT_EQ(census.orphans, 0U);
	EXPECT_EQ(census.borders, size_t{Cells} * 4);
	/* Everywhere else the triangle across holds the edge, its apex is off it, and it names this triangle back over
	 * that edge. */
	EXPECT_EQ(census.misjoined, 0U);
}

TEST(MathSpace3DTriangleMesh, TheFanAroundAGridPointIsWhole)
{
	constexpr uint32_t Cells{6};
	const auto grid = makeGrid({.cells = Cells, .relief = 0.3F, .seed = 7U});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(grid.vertices, grid.indices, FiveDegrees));

	/* Inside (6 vertices, a closed fan), on a side (4, open), on the corners (2 and 3). */
	for ( const auto & [x, z, count] : {std::array< uint32_t, 3 >{3, 3, 6}, std::array< uint32_t, 3 >{0, 2, 4}, std::array< uint32_t, 3 >{4, Cells, 4}, std::array< uint32_t, 3 >{0, 0, 2}, std::array< uint32_t, 3 >{Cells, 0, 3}} )
	{
		const GridPoint at{.x = x, .z = z};
		const auto joined = joinedTo(grid, Cells, at);
		/* From every triangle that holds the point, the fan is whole and holds those vertices. */
		const auto census = fanCensus(mesh, vertexAt(grid, Cells, at), joined);

		EXPECT_EQ(joined.size(), count) << "point " << x << ", " << z;
		EXPECT_GT(census.holders, 0U) << "point " << x << ", " << z;
		EXPECT_EQ(census.exact, census.holders) << "point " << x << ", " << z;
	}
}

TEST(MathSpace3DTriangleMesh, AFanWiderThanItsBoundIsNotWhole)
{
	{
		const auto soup = makeCone(12);
		Mesh mesh;

		ASSERT_TRUE(mesh.build(soup.vertices, soup.indices, FiveDegrees));

		InternalEdge::Fan< float > fan;

		ASSERT_TRUE(mesh.fanAround(0, cornerAt(mesh, 0, soup.vertices[0]), fan));
		EXPECT_EQ(fan.size(), 12U);
	}

	{
		const auto soup = makeCone(static_cast< uint32_t >(InternalEdge::MaxFanVertices) + 8U);
		Mesh mesh;

		ASSERT_TRUE(mesh.build(soup.vertices, soup.indices, FiveDegrees));

		InternalEdge::Fan< float > fan;

		EXPECT_FALSE(mesh.fanAround(0, cornerAt(mesh, 0, soup.vertices[0]), fan));

		/* A contact on that tip is not judged: it takes the face normal. */
		auto manifold = manifoldOn(soup.vertices[0], Vec3{0.0F, -1.0F, 0.0F}, 0.01F);

		EXPECT_TRUE(correct(mesh, 0, manifold));
	}
}

/* ===== The contact normal on an edge or a corner, with the manifolds the narrow phase gives ===== */

namespace
{
	/** The two triangles that hold the ridge of a one-segment roof of makeRoof(): the left one, then the right one. */
	std::array< size_t, 2 >
	ridgeSides (const Mesh & mesh, const Soup & roof)
	{
		return {findTriangle(mesh, roof.vertices[0], roof.vertices[3], roof.vertices[1]), findTriangle(mesh, roof.vertices[0], roof.vertices[1], roof.vertices[5])};
	}

	/**
	 * The contact of a body with one triangle of a built mesh, which must come along `normal` (from the body to the
	 * triangle) and be left as it is by the correction. Empty, and a failure, when there is none.
	 */
	template< typename body_t >
	ContactManifold< float >
	keptContact (const Mesh & mesh, size_t index, const body_t & body, const Vec3 & normal)
	{
		ContactManifold< float > manifold;

		if ( index >= mesh.triangleCount() || !computeContactManifold(body, mesh.triangle(index), manifold) )
		{
			ADD_FAILURE() << "no contact with triangle " << index;

			return {};
		}

		EXPECT_LT(Vec3::distance(manifold.normal(), normal), Tolerance) << "the normal met by triangle " << index;
		EXPECT_FALSE(correct(mesh, index, manifold)) << "triangle " << index;
		EXPECT_LT(Vec3::distance(manifold.normal(), normal), Tolerance) << "the normal kept by triangle " << index;

		return manifold;
	}

	/** A pyramid, its tip at the origin (the first vertex), its four sides at 45°. */
	Soup
	makePyramid ()
	{
		return {
			.vertices = {{0.0F, 0.0F, 0.0F}, {1.0F, -1.0F, 1.0F}, {1.0F, -1.0F, -1.0F}, {-1.0F, -1.0F, -1.0F}, {-1.0F, -1.0F, 1.0F}},
			.indices = {0, 1, 2, 0, 2, 3, 0, 3, 4, 0, 4, 1}
		};
	}
}

TEST(MathSpace3DTriangleMesh, ASphereOnAConvexRidgeKeepsItsNormal)
{
	const auto roof = makeRoof({.slope = 22.5F * OneDegree, .segments = 1});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	/* 1 cm into the ridge, from straight above: the normal lies between the two faces' (45° apart). */
	const Sphere< float > sphere{0.5F, Vec3{0.0F, 0.49F, 0.3F}};

	for ( const auto index : ridgeSides(mesh, roof) )
	{
		const auto manifold = keptContact(mesh, index, sphere, Vec3{0.0F, -1.0F, 0.0F});

		ASSERT_FALSE(manifold.empty());
		EXPECT_NEAR(manifold.points()[0].depth(), 0.01F, Tolerance);
	}
}

TEST(MathSpace3DTriangleMesh, ASphereLeaningOverARidgeStaysInTheConeOfItsFaces)
{
	const auto roof = makeRoof({.slope = 22.5F * OneDegree, .segments = 1});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	/* The centre 10° off the vertical around the ridge (the faces' normals are at ∓22.5°): still the ridge's own. */
	const Vec3 outward{sine(10.0F * OneDegree), cosine(10.0F * OneDegree), 0.0F};
	const Sphere< float > sphere{0.5F, Vec3{0.0F, 0.0F, 0.3F} + (outward * 0.49F)};

	for ( const auto index : ridgeSides(mesh, roof) )
	{
		EXPECT_FALSE(keptContact(mesh, index, sphere, -outward).empty());
	}
}

TEST(MathSpace3DTriangleMesh, AGhostNormalBeforeARidgeBecomesTheFaceNormal)
{
	/* A 10° ridge (active): each side 5° under the horizontal. */
	const auto slope = 5.0F * OneDegree;
	const auto roof = makeRoof({.slope = slope, .segments = 1});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	const auto left = findTriangle(mesh, roof.vertices[0], roof.vertices[3], roof.vertices[1]);
	const auto right = findTriangle(mesh, roof.vertices[0], roof.vertices[1], roof.vertices[5]);

	ASSERT_TRUE(mesh.isEdgeActive(left, edgeOf(mesh, left, roof.vertices[0], roof.vertices[1])));

	/* A ball (radius 0.5, met 2 cm early) rolling on the RIGHT face, 5 cm before the ridge and 3 mm into the face. */
	const Vec3 alongRight{cosine(slope), -sine(slope), 0.0F};
	const Vec3 rightNormal{sine(slope), cosine(slope), 0.0F};
	const Vec3 leftNormal{-sine(slope), cosine(slope), 0.0F};
	const Sphere< float > sphere{0.52F, Vec3{0.0F, 0.0F, 0.3F} + (alongRight * 0.05F) + (rightNormal * 0.517F)};

	/* The left triangle, ahead, answers by its ridge: a normal leaning back over the right face. */
	ContactManifold< float > ahead;

	ASSERT_TRUE(computeContactManifold(sphere, mesh.triangle(left), ahead));
	ASSERT_GT(Vec3::dotProduct(-ahead.normal(), alongRight), 0.05F);

	const auto leaning = ahead.normal();
	const auto depth = ahead.points()[0].depth();

	ASSERT_TRUE(correct(mesh, left, ahead));
	EXPECT_NEAR(Vec3::dotProduct(ahead.normal(), -leftNormal), 1.0F, Tolerance);
	EXPECT_NEAR(ahead.points()[0].depth(), depth * Vec3::dotProduct(leaning, -leftNormal), Tolerance);

	/* The right triangle, under the ball, answers by its face: nothing to correct. */
	ContactManifold< float > under;

	ASSERT_TRUE(computeContactManifold(sphere, mesh.triangle(right), under));
	EXPECT_FALSE(correct(mesh, right, under));
	EXPECT_NEAR(Vec3::dotProduct(under.normal(), -rightNormal), 1.0F, Tolerance);
}

TEST(MathSpace3DTriangleMesh, ABoxFaceOnAConvexRidgeKeepsItsNormal)
{
	const auto roof = makeRoof({.slope = 22.5F * OneDegree, .segments = 1});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	/* A 2 × 1 × 2 box lying on the ridge, 1 cm into it: its lower face meets the edge, not a face of the roof. */
	const OrientedBox< float > box{Vec3{0.0F, 0.49F, 0.0F}, {Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}}, Vec3{1.0F, 0.5F, 1.0F}};

	for ( const auto index : ridgeSides(mesh, roof) )
	{
		const auto manifold = keptContact(mesh, index, box, Vec3{0.0F, -1.0F, 0.0F});

		ASSERT_GE(manifold.points().size(), 2U);
		EXPECT_NEAR(manifold.maximumDepth(), 0.01F, Tolerance);
	}
}

TEST(MathSpace3DTriangleMesh, ACapsuleLyingOnAConvexRidgeKeepsItsNormal)
{
	const auto roof = makeRoof({.slope = 22.5F * OneDegree, .segments = 1});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	const Capsule< float > capsule{Vec3{0.0F, 0.29F, -0.5F}, Vec3{0.0F, 0.29F, 0.5F}, 0.3F};

	for ( const auto index : ridgeSides(mesh, roof) )
	{
		EXPECT_FALSE(keptContact(mesh, index, capsule, Vec3{0.0F, -1.0F, 0.0F}).empty());
	}
}

TEST(MathSpace3DTriangleMesh, ABoxFacePastAFlatEdgeGetsTheFaceNormal)
{
	/* Two cells in a row along X, flat: the body slides from the first one to the second. */
	const std::vector< Vec3 > vertices{{-2.0F, 0.0F, -1.0F}, {0.0F, 0.0F, -1.0F}, {2.0F, 0.0F, -1.0F}, {-2.0F, 0.0F, 1.0F}, {0.0F, 0.0F, 1.0F}, {2.0F, 0.0F, 1.0F}};
	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 3, 1, 3, 4, 1, 1, 4, 2, 4, 5, 2}, FiveDegrees));

	const auto ahead = findTriangle(mesh, vertices[1], vertices[4], vertices[2]);

	ASSERT_LT(ahead, mesh.triangleCount());

	/* A box met 2 cm early (its faces 2 cm out): it rests on the first cell, its leading face 1.5 mm over the second
	 * one. The triangle ahead overlaps it less along X than along Y: it answers with the box's leading face. */
	const OrientedBox< float > box{Vec3{-0.5185F, 0.5F, 0.0F}, {Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}}, Vec3{0.52F, 0.52F, 0.52F}};
	ContactManifold< float > manifold;

	ASSERT_TRUE(computeContactManifold(box, mesh.triangle(ahead), manifold));
	ASSERT_NEAR(manifold.normal()[X], 1.0F, Tolerance);

	ASSERT_TRUE(correct(mesh, ahead, manifold));
	EXPECT_NEAR(manifold.normal()[X], 0.0F, Tolerance);
	EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
	/* A horizontal push projected on the vertical: nothing left of its depth. */
	EXPECT_NEAR(manifold.maximumDepth(), 0.0F, Tolerance);
}

TEST(MathSpace3DTriangleMesh, AGhostNormalAlongARidgeBecomesTheFaceNormal)
{
	/* A roof of two segments: the ridge has a point at the origin. */
	const auto slope = 22.5F * OneDegree;
	const auto roof = makeRoof({.slope = slope, .segments = 2});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	/* The triangle of the second segment that holds the ridge edge (0, 0, 0) → (0, 0, 4), on the left. */
	const auto ahead = findTriangle(mesh, roof.vertices[1], roof.vertices[5], roof.vertices[2]);

	ASSERT_LT(ahead, mesh.triangleCount());

	const Vec3 leftNormal{-sine(slope), cosine(slope), 0.0F};

	{
		/* A ball rolling along the ridge, 5 cm before the second segment: that one answers by its corner, leaning back. */
		const Sphere< float > sphere{0.52F, Vec3{0.0F, 0.517F, -0.05F}};
		ContactManifold< float > manifold;

		ASSERT_TRUE(computeContactManifold(sphere, mesh.triangle(ahead), manifold));
		ASSERT_GT(manifold.normal()[Z], 0.05F);

		ASSERT_TRUE(correct(mesh, ahead, manifold));
		EXPECT_NEAR(Vec3::dotProduct(manifold.normal(), -leftNormal), 1.0F, Tolerance);
	}

	{
		/* Straight above that corner: the normal is the ridge's own. */
		const Sphere< float > sphere{0.52F, Vec3{0.0F, 0.517F, 0.0F}};
		ContactManifold< float > manifold;

		ASSERT_TRUE(computeContactManifold(sphere, mesh.triangle(ahead), manifold));

		EXPECT_FALSE(correct(mesh, ahead, manifold));
		EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
	}
}

TEST(MathSpace3DTriangleMesh, ASphereAboveAPyramidTipKeepsItsNormal)
{
	const auto pyramid = makePyramid();
	Mesh mesh;

	ASSERT_TRUE(mesh.build(pyramid.vertices, pyramid.indices, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), 4U);

	/* Straight above the tip: kept by the four sides. */
	const Sphere< float > sphere{0.5F, Vec3{0.0F, 0.49F, 0.0F}};

	for ( size_t index = 0; index < mesh.triangleCount(); ++index )
	{
		ASSERT_GT(mesh.normal(index)[Y], 0.5F);
		EXPECT_FALSE(keptContact(mesh, index, sphere, Vec3{0.0F, -1.0F, 0.0F}).empty());
	}
}

TEST(MathSpace3DTriangleMesh, ASphereOnAPyramidTipKeepsItsNormalInsideTheConeOnly)
{
	const auto pyramid = makePyramid();
	const auto & vertices = pyramid.vertices;
	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, pyramid.indices, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), 4U);

	/* The side facing -X, and a ball 45° off the vertical towards the edge between the sides facing +X and +Z (the
	 * cone of the tip ends at 35.3° that way): the tip is the closest point of that side, the normal leans over the edge
	 * opposite to it. */
	const auto side = findTriangle(mesh, vertices[0], vertices[3], vertices[4]);

	ASSERT_LT(side, mesh.triangleCount());

	const Vec3 outward{0.5F, std::numbers::sqrt2_v< float > * 0.5F, 0.5F};
	const Sphere< float > sphere{0.5F, outward * 0.49F};
	ContactManifold< float > manifold;

	ASSERT_TRUE(computeContactManifold(sphere, mesh.triangle(side), manifold));
	ASSERT_NEAR(Vec3::dotProduct(manifold.normal(), outward), -1.0F, Tolerance);

	EXPECT_TRUE(correct(mesh, side, manifold));
	EXPECT_NEAR(Vec3::dotProduct(manifold.normal(), -mesh.normal(side)), 1.0F, Tolerance);

	/* 30° off the vertical towards +X: inside the cone (45° that way), kept. */
	const Vec3 inside{sine(30.0F * OneDegree), cosine(30.0F * OneDegree), 0.0F};
	const Sphere< float > kept{0.5F, inside * 0.49F};

	ASSERT_TRUE(computeContactManifold(kept, mesh.triangle(side), manifold));
	ASSERT_NEAR(Vec3::dotProduct(manifold.normal(), inside), -1.0F, Tolerance);

	EXPECT_FALSE(correct(mesh, side, manifold));
}

TEST(MathSpace3DTriangleMesh, ACornerOfAFlatGridGivesTheFaceNormal)
{
	const auto grid = makeGrid({.cells = 2, .relief = 0.0F, .seed = 1U});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(grid.vertices, grid.indices, FiveDegrees));

	/* The middle point (1, 0, 1): six triangles, every edge flat. */
	const Vec3 middle{1.0F, 0.0F, 1.0F};
	size_t holders = 0;

	for ( size_t index = 0; index < mesh.triangleCount(); ++index )
	{
		if ( cornerAt(mesh, index, middle) == 3 )
		{
			continue;
		}

		++holders;

		auto manifold = manifoldOn(middle, Vec3{0.2F, -1.0F, 0.1F}.normalized(), 0.01F);

		EXPECT_TRUE(correct(mesh, index, manifold));
		EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
	}

	EXPECT_EQ(holders, 6U);
}

TEST(MathSpace3DTriangleMesh, ABorderEdgeTakesANormalThatLeavesItsTriangle)
{
	Mesh mesh;

	ASSERT_TRUE(mesh.build(QuadVertices, QuadIndices, FiveDegrees));

	const auto first = findTriangle(mesh, QuadVertices[0], QuadVertices[2], QuadVertices[1]);
	/* The border x = 1: the triangle lies on its -X side. */
	const Vec3 onBorder{1.0F, 0.0F, 0.2F};

	{
		/* A body met edge-on, from outside the quad. */
		auto manifold = manifoldOn(onBorder, Vec3{-1.0F, 0.0F, 0.0F}, 0.01F);

		EXPECT_FALSE(correct(mesh, first, manifold));
	}

	{
		/* A normal leaning over the triangle itself is not the border's. */
		auto manifold = manifoldOn(onBorder, Vec3{0.3F, -1.0F, 0.0F}.normalized(), 0.01F);

		EXPECT_TRUE(correct(mesh, first, manifold));
		EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
	}

	{
		/* Nor one leaning along the border. */
		auto manifold = manifoldOn(onBorder, Vec3{-1.0F, 0.0F, 0.2F}.normalized(), 0.01F);

		EXPECT_TRUE(correct(mesh, first, manifold));
	}
}

TEST(MathSpace3DTriangleMesh, ARidgeMetFromBehindGivesTheFaceNormal)
{
	const auto slope = 22.5F * OneDegree;
	const auto roof = makeRoof({.slope = slope, .segments = 1});
	Mesh mesh;

	ASSERT_TRUE(mesh.build(roof.vertices, roof.indices, FiveDegrees));

	const auto left = findTriangle(mesh, roof.vertices[0], roof.vertices[3], roof.vertices[1]);

	/* A body UNDER the roof, pushed up against the ridge: seen from there the ridge is a hollow. */
	auto manifold = manifoldOn(Vec3{0.0F, 0.0F, 0.3F}, Vec3{0.0F, 1.0F, 0.0F}, 0.01F);

	ASSERT_TRUE(correct(mesh, left, manifold));
	EXPECT_NEAR(manifold.normal()[X], -sine(slope), Tolerance);
	EXPECT_NEAR(manifold.normal()[Y], cosine(slope), Tolerance);
}

namespace
{
	/** What a built mesh says of an edge every one of its triangles holds, summed over them. */
	struct SharedEdgeCensus final
	{
		/** The triangles that hold the edge. */
		size_t holders{0};
		/** Those for which the edge is active. */
		size_t active{0};
		/** The triangles and the apexes found across it. */
		size_t across{0};
		/** The other edges of those triangles that are active. */
		size_t activeOthers{0};
		/** The fans around an end of the edge that were listed whole. */
		size_t wholeEndFans{0};
		/** The fans around the third corner that are whole and hold two vertices. */
		size_t loneFans{0};
	};

	/** Counts them, for the edge that joins two points. */
	SharedEdgeCensus
	sharedEdgeCensus (const Mesh & mesh, const Vec3 & from, const Vec3 & to)
	{
		SharedEdgeCensus census;

		for ( size_t index = 0; index < mesh.triangleCount(); ++index )
		{
			const auto shared = edgeOf(mesh, index, from, to);

			if ( shared >= 3U )
			{
				continue;
			}

			Vec3 apex;
			InternalEdge::Fan< float > fan;

			++census.holders;
			census.active += mesh.isEdgeActive(index, shared) ? 1U : 0U;
			census.across += mesh.neighbourAcross(index, shared).has_value() ? 1U : 0U;
			census.across += mesh.apexAcross(index, shared, apex) ? 1U : 0U;
			census.activeOthers += mesh.isEdgeActive(index, (shared + 1U) % 3U) ? 1U : 0U;
			census.activeOthers += mesh.isEdgeActive(index, (shared + 2U) % 3U) ? 1U : 0U;
			census.wholeEndFans += mesh.fanAround(index, cornerAt(mesh, index, from), fan) ? 1U : 0U;
			census.wholeEndFans += mesh.fanAround(index, cornerAt(mesh, index, to), fan) ? 1U : 0U;
			census.loneFans += mesh.fanAround(index, (shared + 2U) % 3U, fan) && fan.size() == 2U ? 1U : 0U;
		}

		return census;
	}
}

TEST(MathSpace3DTriangleMesh, AnEdgeOfThreeTrianglesIsNeverActive)
{
	/* A floor in two triangles and a fin standing on the edge they share: three triangles on (0, 0, -1) → (0, 0, 1). */
	const std::vector< Vec3 > vertices{{0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}, {-2.0F, 0.0F, 0.0F}, {2.0F, 0.0F, 0.0F}, {0.0F, 2.0F, 0.0F}};
	Mesh mesh;

	ASSERT_TRUE(mesh.build(vertices, std::vector< uint32_t >{0, 2, 1, 0, 1, 3, 0, 1, 4}, FiveDegrees));
	ASSERT_EQ(mesh.triangleCount(), 3U);

	const auto census = sharedEdgeCensus(mesh, vertices[0], vertices[1]);

	ASSERT_EQ(census.holders, 3U);
	/* No pair of faces to judge a normal between: inactive, nothing "across". */
	EXPECT_EQ(census.active, 0U);
	EXPECT_EQ(census.across, 0U);
	/* The two other edges of each triangle are borders. */
	EXPECT_EQ(census.activeOthers, 6U);
	/* The fan around an end of that edge cannot be listed from one triangle to the next. */
	EXPECT_EQ(census.wholeEndFans, 0U);
	/* Around its third corner each triangle is alone: its two other corners. */
	EXPECT_EQ(census.loneFans, 3U);

	/* A body over the right half of the floor, met by the LEFT half on that edge with a normal leaning back over the
	 * right one: a ghost, though the fin makes the edge look like a border from the left triangle alone. */
	const auto left = findTriangle(mesh, vertices[0], vertices[2], vertices[1]);

	ASSERT_LT(left, mesh.triangleCount());

	auto manifold = manifoldOn(Vec3{0.0F, 0.0F, 0.2F}, -Vec3{0.3F, 1.0F, 0.0F}.normalized(), 0.01F);

	ASSERT_TRUE(correct(mesh, left, manifold));
	EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);

	/* And on an end of that edge. */
	manifold = manifoldOn(vertices[0], -Vec3{0.3F, 1.0F, 0.0F}.normalized(), 0.01F);

	ASSERT_TRUE(correct(mesh, left, manifold));
	EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
}
