/*
 * src/Testing/test_MathSpace3DInternalEdge.cpp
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
#include <numbers>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/Contacts/CapsuleTriangle.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Contacts/InternalEdge.hpp"
#include "Math/Space3D/Contacts/InternalEdgeFilter.hpp"
#include "Math/Space3D/Contacts/SphereTriangle.hpp"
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
	using TriangleDetail::Region;

	constexpr float Tolerance{1.0e-5F};
	constexpr float OneDegree{std::numbers::pi_v< float > / 180.0F};

	/** A point within 1 mm of an edge is on it; a normal may lean by 1° (its sine) along the surface. */
	constexpr InternalEdge::Tolerances< float > EdgeTolerances{.featureDistance = 0.001F, .leaning = 0.01745241F};

	/**
	 * The element of an index (0, 1 or 2) by explicit elements: the index comes from the code under test, and one out
	 * of range is a failure of the test (the last element is then answered).
	 */
	template< typename array_t >
	[[nodiscard]]
	auto &
	elementOf (array_t & elements, uint32_t index) noexcept
	{
		switch ( index )
		{
			case 0U :
				return elements[0];

			case 1U :
				return elements[1];

			default :
				EXPECT_EQ(index, 2U) << "an edge or a corner out of range";

				return elements[2];
		}
	}

	/** The surroundings of one triangle, written by hand. */
	struct Around final
	{
		std::array< bool, 3 > active{true, true, true};
		std::array< bool, 3 > shared{false, false, false};
		std::array< Vec3, 3 > apexes{};
		std::array< std::vector< Vec3 >, 3 > fans{};
		bool wholeFans{true};

		[[nodiscard]]
		bool
		isEdgeActive (uint32_t edge) const noexcept
		{
			return elementOf(active, edge);
		}

		[[nodiscard]]
		bool
		apexAcross (uint32_t edge, Vec3 & apex) const noexcept
		{
			if ( !elementOf(shared, edge) )
			{
				return false;
			}

			apex = elementOf(apexes, edge);

			return true;
		}

		[[nodiscard]]
		bool
		fanAround (uint32_t corner, InternalEdge::Fan< float > & fan) const noexcept
		{
			fan.clear();

			for ( const auto & vertex : elementOf(fans, corner) )
			{
				fan.push_back(vertex);
			}

			return wholeFans;
		}
	};

	static_assert(TriangleSurroundings< Around, float >);
	static_assert(TriangleSurroundings< TriangleMesh< float >::Surroundings, float >);
	static_assert(TriangleSurroundings< TriangleMesh< double >::Surroundings, double >);
	static_assert(!TriangleSurroundings< int, float >);

	/**
	 * The left side of a roof: its edge AB is the ridge, along Z through the origin; C is its foot, 2 to the left and
	 * 1 down. The right side mirrors it: its foot is the apex across AB.
	 */
	const Triangle< float > LeftSide{Vec3{0.0F, 0.0F, -2.0F}, Vec3{0.0F, 0.0F, 2.0F}, Vec3{-2.0F, -1.0F, 0.0F}};
	const Vec3 RightFoot{2.0F, -1.0F, 0.0F};

	/** The roof around its left side: the ridge shared and active, the two other edges on a border. */
	Around
	roofAround ()
	{
		Around around;

		around.shared[0] = true;
		around.apexes[0] = RightFoot;
		/* The corners A and B: the other end of the ridge and the two feet. */
		around.fans[0] = {LeftSide.pointB(), LeftSide.pointC(), RightFoot};
		around.fans[1] = {LeftSide.pointA(), LeftSide.pointC(), RightFoot};
		around.fans[2] = {LeftSide.pointA(), LeftSide.pointB()};

		return around;
	}

	/** A manifold of one point given by its place ON the triangle: the point of a manifold lies half a depth further. */
	ContactManifold< float >
	manifoldOn (const Vec3 & onTriangle, const Vec3 & normal, float depth, uint32_t featureId = 1U)
	{
		ContactManifold< float > manifold;

		manifold.setNormal(normal);
		static_cast< void >(manifold.addPoint({onTriangle + (normal * (depth * 0.5F)), depth, featureId}));

		return manifold;
	}
}

/* ===== The feature a point lies on ===== */

TEST(MathSpace3DInternalEdge, APointIsMatchedToItsFeatureWithinADistance)
{
	/* A sliver, 4 long and 0.1 wide: a weight-based match would leave 10 µm around its long edges. */
	const Triangle< float > sliver{Vec3{0.0F, 0.0F, 0.0F}, Vec3{4.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.1F}};

	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.0F, 0.0F}, 0.001F), Region::EdgeAB);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.0F, 0.0005F}, 0.001F), Region::EdgeAB);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.0F, 0.05F}, 0.001F), Region::EdgeBC);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{0.0F, 0.0F, 0.05F}, 0.001F), Region::EdgeAC);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.0F, 0.02F}, 0.001F), Region::Face);

	/* The corners come first. */
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{0.0005F, 0.0F, 0.0005F}, 0.001F), Region::VertexA);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{3.9995F, 0.0F, 0.0F}, 0.001F), Region::VertexB);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{0.0F, 0.0F, 0.0995F}, 0.001F), Region::VertexC);

	/* Beyond an edge's line, and off the plane: the point is projected. */
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.0F, -0.3F}, 0.001F), Region::EdgeAB);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.5F, 0.0002F}, 0.001F), Region::EdgeAB);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.5F, 0.02F}, 0.001F), Region::Face);

	/* A distance of zero only takes what is exactly on the feature or beyond it. */
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{2.0F, 0.0F, 0.0005F}, 0.0F), Region::Face);
	EXPECT_EQ(InternalEdge::featureAt(sliver, Vec3{0.0F, 0.0F, 0.0F}, 0.0F), Region::VertexA);
}

TEST(MathSpace3DInternalEdge, ADegenerateTriangleHasOnlyItsCornersAndItsFace)
{
	const Triangle< float > line{Vec3{0.0F, 0.0F, 0.0F}, Vec3{1.0F, 0.0F, 0.0F}, Vec3{2.0F, 0.0F, 0.0F}};

	EXPECT_EQ(InternalEdge::featureAt(line, Vec3{0.5F, 0.0F, 0.0F}, 0.001F), Region::Face);
	EXPECT_EQ(InternalEdge::featureAt(line, Vec3{1.0F, 0.0F, 0.0F}, 0.001F), Region::VertexB);
}

/* ===== The activity of a shared edge ===== */

namespace
{
	constexpr float FiveDegrees{0.99619470F};

	/**
	 * Whether the edge of a triangle facing +Y is active when the triangle across leaves it towards +X, turned by
	 * `angle` under the first one's plane (negative: over it).
	 */
	bool
	isEdgeActiveAt (float angle)
	{
		const Vec3 normal{sine(angle), cosine(angle), 0.0F};
		const Vec3 apex{cosine(angle), -sine(angle), 0.0F};

		return InternalEdge::isSharedEdgeActive({.normal = Vec3{0.0F, 1.0F, 0.0F}, .normalAcross = normal, .onEdge = Vec3{}, .apexAcross = apex}, FiveDegrees);
	}
}

TEST(MathSpace3DInternalEdge, ASharedEdgeIsActiveWhenConvexBeyondTheThreshold)
{
	const Vec3 up{0.0F, 1.0F, 0.0F};

	EXPECT_FALSE(isEdgeActiveAt(0.0F));
	EXPECT_FALSE(isEdgeActiveAt(3.0F * OneDegree));
	EXPECT_TRUE(isEdgeActiveAt(10.0F * OneDegree));
	EXPECT_TRUE(isEdgeActiveAt(90.0F * OneDegree));
	/* A hollow. */
	EXPECT_FALSE(isEdgeActiveAt(-3.0F * OneDegree));
	EXPECT_FALSE(isEdgeActiveAt(-10.0F * OneDegree));
	EXPECT_FALSE(isEdgeActiveAt(-90.0F * OneDegree));
	/* Back to back. */
	EXPECT_TRUE(InternalEdge::isSharedEdgeActive({.normal = up, .normalAcross = -up, .onEdge = Vec3{}, .apexAcross = Vec3{1.0F, 0.0F, 0.0F}}, FiveDegrees));
}

/* ===== The normal on an edge ===== */

TEST(MathSpace3DInternalEdge, ANormalLeansAlongADirectionBeyondItsTolerance)
{
	const Vec3 up{0.0F, 1.0F, 0.0F};

	EXPECT_FALSE(InternalEdge::leansAlong(up, Vec3{1.0F, 0.0F, 0.0F}, 0.01745241F));
	EXPECT_FALSE(InternalEdge::leansAlong(up, Vec3{1.0F, 0.01F, 0.0F}, 0.01745241F));
	EXPECT_TRUE(InternalEdge::leansAlong(up, Vec3{1.0F, 0.05F, 0.0F}, 0.01745241F));
	EXPECT_FALSE(InternalEdge::leansAlong(up, Vec3{1.0F, -1.0F, 0.0F}, 0.01745241F));
	/* Whatever the length of the direction. */
	EXPECT_TRUE(InternalEdge::leansAlong(up, Vec3{100.0F, 5.0F, 0.0F}, 0.01745241F));
	EXPECT_FALSE(InternalEdge::leansAlong(up, Vec3{0.001F, 0.00001F, 0.0F}, 0.01745241F));
	EXPECT_FALSE(InternalEdge::leansAlong(up, Vec3{}, 0.01745241F));
}

TEST(MathSpace3DInternalEdge, AnEdgeSupportsTheNormalsBetweenItsTwoFaces)
{
	const auto around = roofAround();
	const Vec3 onRidge{0.0F, 0.0F, 0.5F};
	/* The outward normals of the two sides. */
	const Vec3 leftNormal = Vec3{-1.0F, 2.0F, 0.0F}.normalized();
	const Vec3 rightNormal = Vec3{1.0F, 2.0F, 0.0F}.normalized();

	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{0.0F, 1.0F, 0.0F}}, EdgeTolerances));
	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = leftNormal}, EdgeTolerances));
	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = rightNormal}, EdgeTolerances));

	/* Past a face's normal: 5° over the right side, 5° over the left one. */
	const Vec3 overRight{sine(31.565F * OneDegree), cosine(31.565F * OneDegree), 0.0F};
	const Vec3 overLeft{-sine(31.565F * OneDegree), cosine(31.565F * OneDegree), 0.0F};

	EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = overRight}, EdgeTolerances));
	EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = overLeft}, EdgeTolerances));

	/* Half a degree past: within the tolerance. */
	const Vec3 justOverRight{sine(27.065F * OneDegree), cosine(27.065F * OneDegree), 0.0F};

	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = justOverRight}, EdgeTolerances));

	/* Along the ridge: half a degree is taken, three are not. */
	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{0.0F, cosine(0.5F * OneDegree), sine(0.5F * OneDegree)}}, EdgeTolerances));
	EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{0.0F, cosine(3.0F * OneDegree), sine(3.0F * OneDegree)}}, EdgeTolerances));
	EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{0.0F, cosine(3.0F * OneDegree), -sine(3.0F * OneDegree)}}, EdgeTolerances));
}

TEST(MathSpace3DInternalEdge, AnInactiveEdgeSupportsNothingAndABorderHalfTheTurn)
{
	const Vec3 onRidge{0.0F, 0.0F, 0.5F};
	const Vec3 up{0.0F, 1.0F, 0.0F};

	{
		auto around = roofAround();

		around.active[0] = false;

		EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = up}, EdgeTolerances));
	}

	{
		/* No triangle across the ridge: every normal that leaves the left side, from its front to its back. */
		auto around = roofAround();

		around.shared[0] = false;

		EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = up}, EdgeTolerances));
		EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{1.0F, 0.0F, 0.0F}}, EdgeTolerances));
		EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{2.0F, 1.0F, 0.0F}.normalized()}, EdgeTolerances));
		EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{1.0F, -2.0F, 0.0F}.normalized()}, EdgeTolerances));
		EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{-1.0F, 1.0F, 0.0F}.normalized()}, EdgeTolerances));
		EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onRidge, .outward = Vec3{-1.0F, 0.0F, 0.0F}}, EdgeTolerances));
	}
}

TEST(MathSpace3DInternalEdge, TheFaceSupportsNoLeaningNormal)
{
	const auto around = roofAround();

	/* The middle of the left side. */
	const Vec3 onFace = (LeftSide.pointA() + LeftSide.pointB() + LeftSide.pointC()) * (1.0F / 3.0F);

	EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = onFace, .outward = Vec3{0.0F, 1.0F, 0.0F}}, EdgeTolerances));
}

/* ===== The normal on a corner ===== */

TEST(MathSpace3DInternalEdge, ACornerSupportsTheNormalsThatLeanOverNoEdgeOfItsFan)
{
	const auto around = roofAround();
	const auto & corner = LeftSide.pointA();

	/* Straight up, and leaning AWAY from the ridge's other end (off the end of the roof). */
	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = corner, .outward = Vec3{0.0F, 1.0F, 0.0F}}, EdgeTolerances));
	EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, around, {.point = corner, .outward = Vec3{0.0F, 1.0F, -1.0F}.normalized()}, EdgeTolerances));
	/* Leaning along the ridge: over the roof. */
	EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, around, {.point = corner, .outward = Vec3{0.0F, 1.0F, 0.1F}.normalized()}, EdgeTolerances));

	{
		/* A fan that could not be given whole is not judged. */
		auto partial = roofAround();

		partial.wholeFans = false;

		EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, partial, {.point = corner, .outward = Vec3{0.0F, 1.0F, 0.0F}}, EdgeTolerances));
	}

	{
		/* Neither of the two edges of the triangle that meet at A (AB and CA) is active. */
		auto flat = roofAround();

		flat.active[0] = false;
		flat.active[2] = false;

		EXPECT_FALSE(InternalEdge::isNormalSupported(LeftSide, flat, {.point = corner, .outward = Vec3{0.0F, 1.0F, 0.0F}}, EdgeTolerances));

		/* One is enough. */
		flat.active[2] = true;

		EXPECT_TRUE(InternalEdge::isNormalSupported(LeftSide, flat, {.point = corner, .outward = Vec3{0.0F, 1.0F, 0.0F}}, EdgeTolerances));
	}
}

/* ===== The two corrections ===== */

TEST(MathSpace3DInternalEdge, AManifoldKeepsItsNormalWhenOneOfItsPointsSupportsIt)
{
	const auto around = roofAround();
	const Vec3 leftNormal = Vec3{-1.0F, 2.0F, 0.0F}.normalized();
	const Vec3 down{0.0F, -1.0F, 0.0F};

	{
		ContactManifold< float > empty;

		EXPECT_FALSE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, empty));
	}

	{
		/* Already the face normal: left as it is, wherever its point. */
		auto manifold = manifoldOn(Vec3{0.0F, 0.0F, 0.5F}, -leftNormal, 0.01F);

		EXPECT_FALSE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, manifold));
	}

	{
		/* One point on the ridge, one in the face. */
		auto manifold = manifoldOn(Vec3{-1.0F, -0.5F, 0.0F}, down, 0.02F, 5U);

		static_cast< void >(manifold.addPoint({Vec3{0.0F, 0.0F, 0.5F} + (down * 0.005F), 0.01F, 6U}));

		EXPECT_FALSE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, manifold));
		EXPECT_NEAR(manifold.normal()[Y], -1.0F, Tolerance);
		ASSERT_EQ(manifold.points().size(), 2U);
		EXPECT_NEAR(manifold.points()[0].depth(), 0.02F, Tolerance);
	}

	{
		/* The two points in the face: the face normal, the depths projected, the points and their ids kept. */
		auto manifold = manifoldOn(Vec3{-1.0F, -0.5F, 0.0F}, down, 0.02F, 5U);

		static_cast< void >(manifold.addPoint({Vec3{-0.5F, -0.25F, 0.5F} + (down * 0.005F), 0.01F, 6U}));

		const auto first = manifold.points()[0].position();
		const auto cosine = Vec3::dotProduct(down, -leftNormal);

		ASSERT_TRUE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, manifold));
		EXPECT_NEAR(Vec3::dotProduct(manifold.normal(), -leftNormal), 1.0F, Tolerance);
		ASSERT_EQ(manifold.points().size(), 2U);
		EXPECT_NEAR(manifold.points()[0].depth(), 0.02F * cosine, Tolerance);
		EXPECT_NEAR(manifold.points()[1].depth(), 0.01F * cosine, Tolerance);
		EXPECT_EQ(manifold.points()[0].position(), first);
		EXPECT_EQ(manifold.points()[0].featureId(), 5U);
		EXPECT_EQ(manifold.points()[1].featureId(), 6U);
	}

	{
		/* A normal ACROSS the face normal (a push along the face): nothing is left of its depth. */
		const Vec3 along = Vec3{-2.0F, -1.0F, 0.0F}.normalized();
		auto manifold = manifoldOn(Vec3{-1.0F, -0.5F, 0.0F}, along, 0.02F);

		ASSERT_TRUE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, manifold));
		EXPECT_NEAR(manifold.points()[0].depth(), 0.0F, Tolerance);
	}

	{
		/* A body BEHIND the face: the face normal on its side. */
		auto manifold = manifoldOn(Vec3{-1.0F, -0.5F, 0.0F}, -down, 0.02F);

		ASSERT_TRUE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, manifold));
		EXPECT_NEAR(Vec3::dotProduct(manifold.normal(), leftNormal), 1.0F, Tolerance);
	}
}

TEST(MathSpace3DInternalEdge, AHitKeepsItsNormalWhenItsPointSupportsIt)
{
	const auto around = roofAround();
	const Vec3 leftNormal = Vec3{-1.0F, 2.0F, 0.0F}.normalized();
	const Vec3 onRidge{0.0F, 0.0F, 0.5F};
	const Vec3 onFace{-1.0F, -0.5F, 0.0F};

	{
		Vec3 normal{0.0F, 1.0F, 0.0F};

		EXPECT_FALSE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, onRidge, normal));
		EXPECT_NEAR(normal[Y], 1.0F, Tolerance);
	}

	{
		Vec3 normal = leftNormal;

		EXPECT_FALSE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, onFace, normal));
	}

	{
		Vec3 normal{0.0F, 1.0F, 0.0F};

		ASSERT_TRUE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, onFace, normal));
		EXPECT_NEAR(Vec3::dotProduct(normal, leftNormal), 1.0F, Tolerance);
	}

	{
		/* From behind. */
		Vec3 normal{0.0F, -1.0F, 0.0F};

		ASSERT_TRUE(correctInternalEdgeNormal(LeftSide, leftNormal, around, EdgeTolerances, onFace, normal));
		EXPECT_NEAR(Vec3::dotProduct(normal, -leftNormal), 1.0F, Tolerance);
	}
}

/* ===== The contacts of one body with one surface, judged together (InternalEdge::Filter) ===== */

namespace
{
	/**
	 * Two coplanar triangles, the halves of the unit cell of a flat ground (y = 0, facing +Y). They share the diagonal
	 * (0, 0, 1) - (1, 0, 0): the edge BC of the near half, the edge CA of the far one.
	 */
	const Triangle< float > NearHalf{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}, Vec3{1.0F, 0.0F, 0.0F}};
	const Triangle< float > FarHalf{Vec3{0.0F, 0.0F, 1.0F}, Vec3{1.0F, 0.0F, 1.0F}, Vec3{1.0F, 0.0F, 0.0F}};
	/** A third triangle of the same ground, which only shares the vertex (1, 0, 1) with the far half. */
	const Triangle< float > Beyond{Vec3{1.0F, 0.0F, 1.0F}, Vec3{2.0F, 0.0F, 1.0F}, Vec3{2.0F, 0.0F, 0.0F}};
	const Vec3 GroundUp{0.0F, 1.0F, 0.0F};
	const Vec3 GroundDown{0.0F, -1.0F, 0.0F};
	/** The middle of the shared diagonal, and the horizontal direction that crosses it from the near half to the far. */
	const Vec3 OnDiagonal{0.5F, 0.0F, 0.5F};
	const Vec3 AcrossDiagonal = Vec3{1.0F, 0.0F, 1.0F}.normalized();

	/** A flat ground around one of its triangles: the edge given is shared and flat (inactive), the others borders. */
	Around
	flatAround (uint32_t sharedEdge, const Vec3 & apex)
	{
		Around around;

		elementOf(around.shared, sharedEdge) = true;
		elementOf(around.active, sharedEdge) = false;
		elementOf(around.apexes, sharedEdge) = apex;

		return around;
	}

	/** A triangle in the middle of a flat surface: its three edges are shared and flat (inactive). */
	Around
	flatInside ()
	{
		Around around;

		around.shared = {true, true, true};
		around.active = {false, false, false};

		return around;
	}

	using Filter = InternalEdge::Filter< float, uint32_t >;

	/** What one triangle answered to a ball, and what a filter made of it. */
	struct Answer final
	{
		/** The rank of the triangle (the payload its contact was handed with). */
		uint32_t index{0};
		/** The Y of the normal the narrow phase gave. */
		float met{0.0F};
		/** The Y of the normal once the filter has judged the contact. */
		float judged{0.0F};
		/** Whether the filter took the contact at once. */
		bool atOnce{false};
	};

	/** Meets a ball with each triangle of a flat ground in turn, and hands every contact to a filter with its rank. */
	template< size_t count_t >
	std::vector< Answer >
	meet (Filter & filter, const Sphere< float > & ball, const std::array< Triangle< float >, count_t > & triangles, const Around & around)
	{
		std::vector< Answer > answers;
		uint32_t index = 0;

		for ( const auto & triangle : triangles )
		{
			ContactManifold< float > manifold;

			if ( computeContactManifold(ball, triangle, manifold) )
			{
				const auto met = manifold.normal()[Y];
				const auto atOnce = filter.add(triangle, GroundUp, around, manifold, index);

				answers.push_back({.index = index, .met = met, .judged = manifold.normal()[Y], .atOnce = atOnce});
			}

			++index;
		}

		return answers;
	}

	/** The answer of the triangle of a rank, or nullptr when it gave none. */
	const Answer *
	answerOf (const std::vector< Answer > & answers, uint32_t index)
	{
		for ( const auto & answer : answers )
		{
			if ( answer.index == index )
			{
				return &answer;
			}
		}

		return nullptr;
	}

	/** What a filter handed out. */
	struct Taken final
	{
		ContactManifold< float > manifold;
		uint32_t payload{0};
	};

	template< typename filter_t >
	std::vector< Taken >
	flushed (filter_t & filter)
	{
		std::vector< Taken > taken;

		filter.flush([&taken] (const ContactManifold< float > & manifold, const uint32_t & payload) {
			taken.push_back({manifold, payload});
		});

		return taken;
	}
}

TEST(MathSpace3DInternalEdge, TheFilterDropsTheEdgeContactBesideAFaceContact)
{
	/* A ball of 0.5 m resting on the near half, 5 cm from the diagonal, met with a 2 cm margin. */
	constexpr float Radius{0.5F};
	constexpr float Margin{0.02F};
	const Vec3 under = OnDiagonal - (AcrossDiagonal * 0.05F);
	const Sphere< float > ball{Radius + Margin, under + (GroundUp * Radius)};
	const auto nearAround = flatAround(1U, FarHalf.pointB());
	const auto farAround = flatAround(2U, NearHalf.pointA());

	ContactManifold< float > onNear;
	ContactManifold< float > onFar;

	ASSERT_TRUE(computeContactManifold(ball, NearHalf, onNear));
	ASSERT_TRUE(computeContactManifold(ball, FarHalf, onFar));
	ASSERT_NEAR(onNear.normal()[Y], -1.0F, Tolerance);
	/* The far half answers its edge, with a normal that leans back by atan(0.05 / 0.5). */
	ASSERT_LT(onFar.normal()[Y], -0.99F);
	ASSERT_GT(onFar.normal()[Y], -0.999F);

	{
		/* Judged ALONE, the far half's contact gets the face normal but stays where it was: 5 cm ahead of the point the
		 * ball rests on. This duplicate is what kicks a rolling ball. */
		auto alone = onFar;

		ASSERT_TRUE(correctInternalEdgeNormal(FarHalf, GroundUp, farAround, EdgeTolerances, alone));
		EXPECT_NEAR(alone.normal()[Y], -1.0F, Tolerance);
		ASSERT_EQ(alone.points().size(), 1U);

		const auto ahead = alone.points()[0].position() - under;

		EXPECT_GT(Vec3::dotProduct(ahead, AcrossDiagonal), 0.04F);
	}

	{
		/* Judged together: the face contact is taken, the far half's contact dropped. */
		Filter filter{EdgeTolerances};
		auto first = onNear;
		auto second = onFar;

		EXPECT_TRUE(filter.add(NearHalf, GroundUp, nearAround, first, 1U));
		EXPECT_NEAR(first.normal()[Y], -1.0F, Tolerance);
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, second, 2U));
		EXPECT_EQ(filter.pending(), 1U);
		EXPECT_TRUE(flushed(filter).empty());
	}

	{
		/* Whatever the order the triangles are met in. */
		Filter filter{EdgeTolerances};
		auto first = onFar;
		auto second = onNear;

		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, first, 2U));
		EXPECT_TRUE(filter.add(NearHalf, GroundUp, nearAround, second, 1U));
		EXPECT_TRUE(flushed(filter).empty());
	}
}

TEST(MathSpace3DInternalEdge, TheFilterKeepsAContactNoFaceContactCovers)
{
	/* A box resting on its edge exactly along the diagonal: each half answers the box's own face axis, at 45 degrees,
	 * and none answers its face normal. One contact must remain, or the box falls through. */
	const Vec3 leaningBack = (GroundDown - AcrossDiagonal).normalized();
	const Vec3 leaningAhead = (GroundDown + AcrossDiagonal).normalized();
	const auto nearAround = flatAround(1U, FarHalf.pointB());
	const auto farAround = flatAround(2U, NearHalf.pointA());

	{
		Filter filter{EdgeTolerances};
		auto onNear = manifoldOn(OnDiagonal, leaningAhead, 0.03F, 7U);
		auto onFar = manifoldOn(OnDiagonal, leaningBack, 0.02F, 8U);

		EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, onNear, 1U));
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onFar, 2U));
		EXPECT_EQ(filter.pending(), 2U);
		EXPECT_EQ(filter.coveredCount(), 0U);

		const auto taken = flushed(filter);

		/* The deepest is kept, with the face normal a flat edge leaves it and its depth projected; the other one lies
		 * on the edge the first now covers. */
		ASSERT_EQ(taken.size(), 1U);
		EXPECT_EQ(taken[0].payload, 1U);
		EXPECT_NEAR(taken[0].manifold.normal()[Y], -1.0F, Tolerance);
		ASSERT_EQ(taken[0].manifold.points().size(), 1U);
		EXPECT_NEAR(taken[0].manifold.points()[0].depth(), 0.03F * std::numbers::sqrt2_v< float > * 0.5F, Tolerance);
		EXPECT_EQ(taken[0].manifold.points()[0].featureId(), 7U);
	}

	{
		/* The deepest wins whatever the order met... */
		Filter filter{EdgeTolerances};
		auto onNear = manifoldOn(OnDiagonal, leaningAhead, 0.02F);
		auto onFar = manifoldOn(OnDiagonal, leaningBack, 0.03F);

		EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, onNear, 1U));
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onFar, 2U));

		const auto taken = flushed(filter);

		ASSERT_EQ(taken.size(), 1U);
		EXPECT_EQ(taken[0].payload, 2U);
	}

	{
		/* ... and of two as deep, the first met. */
		Filter filter{EdgeTolerances};
		auto onNear = manifoldOn(OnDiagonal, leaningAhead, 0.02F);
		auto onFar = manifoldOn(OnDiagonal, leaningBack, 0.02F);

		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onFar, 2U));
		EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, onNear, 1U));

		const auto taken = flushed(filter);

		ASSERT_EQ(taken.size(), 1U);
		EXPECT_EQ(taken[0].payload, 2U);
	}
}

TEST(MathSpace3DInternalEdge, TheFilterKeepsASupportedEdgeContactOnce)
{
	/* A ball on the ridge of the roof: its two sides answer the same contact, on the ridge, with the same normal — the
	 * ridge's own, which both keep. One is enough. */
	const Triangle< float > rightSide{Vec3{0.0F, 0.0F, -2.0F}, Vec3{0.0F, 0.0F, 2.0F}, RightFoot};
	const Vec3 leftNormal = Vec3{-1.0F, 2.0F, 0.0F}.normalized();
	const Vec3 rightNormal = Vec3{1.0F, 2.0F, 0.0F}.normalized();
	const auto leftAround = roofAround();
	auto rightAround = roofAround();

	rightAround.apexes[0] = LeftSide.pointC();
	rightAround.fans[0] = {rightSide.pointB(), rightSide.pointC(), LeftSide.pointC()};
	rightAround.fans[1] = {rightSide.pointA(), rightSide.pointC(), LeftSide.pointC()};
	rightAround.fans[2] = {rightSide.pointA(), rightSide.pointB()};

	Filter filter{EdgeTolerances};
	auto onLeft = manifoldOn(Vec3{0.0F, 0.0F, 0.5F}, GroundDown, 0.01F);
	auto onRight = manifoldOn(Vec3{0.0F, 0.0F, 0.5F}, GroundDown, 0.01F);

	EXPECT_FALSE(filter.add(LeftSide, leftNormal, leftAround, onLeft, 1U));
	EXPECT_FALSE(filter.add(rightSide, rightNormal, rightAround, onRight, 2U));

	const auto taken = flushed(filter);

	ASSERT_EQ(taken.size(), 1U);
	EXPECT_EQ(taken[0].payload, 1U);
	/* The ridge's own normal, untouched. */
	EXPECT_NEAR(taken[0].manifold.normal()[Y], -1.0F, Tolerance);
	EXPECT_NEAR(taken[0].manifold.points()[0].depth(), 0.01F, Tolerance);
}

TEST(MathSpace3DInternalEdge, TheFilterOnlyDropsWhatLiesWhollyOnCoveredFeatures)
{
	const Vec3 leaning = (GroundDown - (AcrossDiagonal * 0.2F)).normalized();
	const auto nearAround = flatAround(1U, FarHalf.pointB());
	const auto farAround = flatAround(2U, NearHalf.pointA());

	{
		/* A point in the face beside a point on the covered diagonal: the manifold stays (with the face normal). */
		Filter filter{EdgeTolerances};
		auto onNear = manifoldOn(Vec3{0.2F, 0.0F, 0.2F}, GroundDown, 0.02F);
		auto onFar = manifoldOn(OnDiagonal, leaning, 0.02F, 5U);

		static_cast< void >(onFar.addPoint({Vec3{0.8F, 0.0F, 0.8F} + (leaning * 0.005F), 0.01F, 6U}));

		EXPECT_TRUE(filter.add(NearHalf, GroundUp, nearAround, onNear, 1U));
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onFar, 2U));

		const auto taken = flushed(filter);

		ASSERT_EQ(taken.size(), 1U);
		EXPECT_EQ(taken[0].payload, 2U);
		EXPECT_NEAR(taken[0].manifold.normal()[Y], -1.0F, Tolerance);
		EXPECT_EQ(taken[0].manifold.points().size(), 2U);
	}

	{
		/* An edge is covered by its TWO ends: a face contact on a triangle that shares one vertex of the far half's
		 * border edge AB leaves a contact on that edge, and drops a contact on the shared corner. */
		const Vec3 onBorder{0.5F, 0.0F, 1.0F};
		Filter filter{EdgeTolerances};
		auto onBeyond = manifoldOn(Vec3{1.7F, 0.0F, 0.6F}, GroundDown, 0.02F);
		auto onBorderEdge = manifoldOn(onBorder, leaning, 0.02F);
		auto onSharedCorner = manifoldOn(FarHalf.pointB(), leaning, 0.02F);
		const Around beyondAround;

		EXPECT_TRUE(filter.add(Beyond, GroundUp, beyondAround, onBeyond, 1U));
		EXPECT_EQ(filter.coveredCount(), 3U);
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onBorderEdge, 2U));
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onSharedCorner, 3U));

		const auto taken = flushed(filter);

		/* The contact on the edge stays (one of its two ends only is covered); the one on the shared corner goes. */
		ASSERT_EQ(taken.size(), 1U);
		EXPECT_EQ(taken[0].payload, 2U);
	}

	{
		/* The corner alone, on a vertex a face contact covers: dropped. */
		Filter filter{EdgeTolerances};
		auto onBeyond = manifoldOn(Vec3{1.7F, 0.0F, 0.6F}, GroundDown, 0.02F);
		auto onSharedCorner = manifoldOn(FarHalf.pointB(), leaning, 0.02F);
		const Around beyondAround;

		EXPECT_TRUE(filter.add(Beyond, GroundUp, beyondAround, onBeyond, 1U));
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onSharedCorner, 3U));
		EXPECT_TRUE(flushed(filter).empty());
	}

	{
		/* A vertex is covered within the feature distance (two unwelded copies of a vertex are one). */
		const Triangle< float > unwelded{Vec3{0.0F, 0.0F, 1.0004F}, Vec3{1.0F, 0.0F, 1.0F}, Vec3{1.0004F, 0.0F, 0.0F}};
		Filter filter{EdgeTolerances};
		auto onNear = manifoldOn(Vec3{0.2F, 0.0F, 0.2F}, GroundDown, 0.02F);
		auto onFar = manifoldOn(OnDiagonal + (AcrossDiagonal * 0.0002F), leaning, 0.02F);

		EXPECT_TRUE(filter.add(NearHalf, GroundUp, nearAround, onNear, 1U));
		EXPECT_FALSE(filter.add(unwelded, GroundUp, farAround, onFar, 2U));
		EXPECT_TRUE(flushed(filter).empty());
	}
}

TEST(MathSpace3DInternalEdge, TheFilterHandsOutInTheOrderMetAndStartsAgainEmpty)
{
	/* Three contacts on three triangles far from each other, the shallowest first: none covers another. */
	const Vec3 leaning = (GroundDown - (AcrossDiagonal * 0.2F)).normalized();
	const auto nearAround = flatAround(1U, FarHalf.pointB());
	const Vec3 far{10.0F, 0.0F, 0.0F};
	const Vec3 farther{20.0F, 0.0F, 0.0F};
	const Triangle< float > second{NearHalf.pointA() + far, NearHalf.pointB() + far, NearHalf.pointC() + far};
	const Triangle< float > third{NearHalf.pointA() + farther, NearHalf.pointB() + farther, NearHalf.pointC() + farther};
	const auto secondAround = flatAround(1U, FarHalf.pointB() + far);
	const auto thirdAround = flatAround(1U, FarHalf.pointB() + farther);

	Filter filter{EdgeTolerances};
	auto one = manifoldOn(OnDiagonal, leaning, 0.01F);
	auto two = manifoldOn(OnDiagonal + far, leaning, 0.03F);
	auto three = manifoldOn(OnDiagonal + farther, leaning, 0.02F);

	EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, one, 11U));
	EXPECT_FALSE(filter.add(second, GroundUp, secondAround, two, 22U));
	EXPECT_FALSE(filter.add(third, GroundUp, thirdAround, three, 33U));

	const auto taken = flushed(filter);

	ASSERT_EQ(taken.size(), 3U);
	EXPECT_EQ(taken[0].payload, 11U);
	EXPECT_EQ(taken[1].payload, 22U);
	EXPECT_EQ(taken[2].payload, 33U);

	/* Flushed: nothing kept aside, nothing covered. The contact a face contact covered before the flush is no longer. */
	EXPECT_EQ(filter.pending(), 0U);
	EXPECT_EQ(filter.coveredCount(), 0U);

	auto again = manifoldOn(OnDiagonal, leaning, 0.01F);

	EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, again, 44U));

	const auto next = flushed(filter);

	ASSERT_EQ(next.size(), 1U);
	EXPECT_EQ(next[0].payload, 44U);

	/* An empty manifold is nothing to take, nor to keep. */
	ContactManifold< float > empty;

	EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, empty, 55U));
	EXPECT_EQ(filter.pending(), 0U);

	/* clear() drops what was kept aside, unseen. */
	auto dropped = manifoldOn(OnDiagonal, leaning, 0.01F);

	EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, dropped, 66U));

	filter.clear();

	EXPECT_TRUE(flushed(filter).empty());
}

TEST(MathSpace3DInternalEdge, AFullFilterJudgesATriangleAlone)
{
	const Vec3 leaning = (GroundDown - (AcrossDiagonal * 0.2F)).normalized();
	const auto nearAround = flatAround(1U, FarHalf.pointB());
	const auto farAround = flatAround(2U, NearHalf.pointA());

	{
		/* Room for one contact aside: the second is judged by the rule of one triangle and taken at once. */
		InternalEdge::Filter< float, uint32_t, 1, 3 > filter{EdgeTolerances};
		auto first = manifoldOn(Vec3{0.3F, 0.0F, 0.3F}, leaning, 0.02F);
		auto second = manifoldOn(Vec3{0.7F, 0.0F, 0.7F}, leaning, 0.02F);

		EXPECT_FALSE(filter.add(NearHalf, GroundUp, nearAround, first, 1U));
		EXPECT_TRUE(filter.add(FarHalf, GroundUp, farAround, second, 2U));
		EXPECT_NEAR(second.normal()[Y], -1.0F, Tolerance);
		EXPECT_EQ(filter.pending(), 1U);
		EXPECT_EQ(flushed(filter).size(), 1U);
	}

	{
		/* Room for three covered vertices: a second face contact covers nothing more, and a contact on its edge stays. */
		InternalEdge::Filter< float, uint32_t, 4, 3 > filter{EdgeTolerances};
		auto onBeyond = manifoldOn(Vec3{1.7F, 0.0F, 0.6F}, GroundDown, 0.02F);
		auto onNear = manifoldOn(Vec3{0.2F, 0.0F, 0.2F}, GroundDown, 0.02F);
		auto onFar = manifoldOn(OnDiagonal, leaning, 0.02F);
		const Around beyondAround;

		EXPECT_TRUE(filter.add(Beyond, GroundUp, beyondAround, onBeyond, 1U));
		EXPECT_TRUE(filter.add(NearHalf, GroundUp, nearAround, onNear, 2U));
		EXPECT_EQ(filter.coveredCount(), 3U);
		EXPECT_FALSE(filter.add(FarHalf, GroundUp, farAround, onFar, 3U));

		const auto taken = flushed(filter);

		ASSERT_EQ(taken.size(), 1U);
		EXPECT_EQ(taken[0].payload, 3U);
	}
}

TEST(MathSpace3DInternalEdge, TheFilterLeavesOneContactToABallBesideAGridPoint)
{
	/* The six triangles around the point (1, 0, 1) of a flat ground of unit cells, each cell split along the diagonal
	 * from its (x, z + 1) corner to its (x + 1, z) one. */
	const Vec3 hub{1.0F, 0.0F, 1.0F};
	const std::array< Triangle< float >, 6 > around{
		Triangle< float >{Vec3{0.0F, 0.0F, 1.0F}, hub, Vec3{1.0F, 0.0F, 0.0F}},
		Triangle< float >{Vec3{1.0F, 0.0F, 0.0F}, hub, Vec3{2.0F, 0.0F, 0.0F}},
		Triangle< float >{hub, Vec3{2.0F, 0.0F, 1.0F}, Vec3{2.0F, 0.0F, 0.0F}},
		Triangle< float >{Vec3{0.0F, 0.0F, 1.0F}, Vec3{0.0F, 0.0F, 2.0F}, hub},
		Triangle< float >{Vec3{0.0F, 0.0F, 2.0F}, Vec3{1.0F, 0.0F, 2.0F}, hub},
		Triangle< float >{hub, Vec3{1.0F, 0.0F, 2.0F}, Vec3{2.0F, 0.0F, 1.0F}}
	};
	const auto inside = flatInside();

	/* A ball of 0.5 m, met with a 2 cm margin, resting on the first triangle 5 cm from the point and 4 mm from the edge
	 * z = 1. Three triangles answer: the one it rests on (by its face), the one across that edge (on the edge, leaning
	 * by half a degree), and one that only shares the point with the first (on the diagonal of the next cell, 4 cm
	 * away, leaning by 4 degrees). */
	const Sphere< float > ball{0.52F, Vec3{0.95F, 0.5F, 0.996F}};

	Filter filter{EdgeTolerances};
	const auto answers = meet(filter, ball, around, inside);

	EXPECT_GE(answers.size(), 3U);

	/* The one that only touches the carrying triangle by the point: neither of its edge's ends but the point is a
	 * vertex of the first triangle. */
	const auto * furtherAway = answerOf(answers, 4U);

	ASSERT_NE(furtherAway, nullptr);
	EXPECT_LT(furtherAway->met, -0.99F);
	EXPECT_GT(furtherAway->met, -0.9985F);

	/* One contact only is taken at once: that of the triangle the ball rests on, by its face. */
	const auto * carrying = answerOf(answers, 0U);

	ASSERT_NE(carrying, nullptr);
	EXPECT_EQ(std::ranges::count(answers, true, &Answer::atOnce), 1);
	EXPECT_TRUE(carrying->atOnce);
	EXPECT_NEAR(carrying->judged, -1.0F, Tolerance);
	/* None of the others remains: the one across the edge is dropped under the face contact and covers its own
	 * triangle, hence the far end of the edge the third one lies on. */
	EXPECT_TRUE(flushed(filter).empty());
}

TEST(MathSpace3DInternalEdge, TheFilterTakesALyingCapsuleByItsFaceContacts)
{
	/* A capsule of 0.3 m lying on the unit cell across its diagonal, met with a 2 cm margin: each half carries its
	 * part of the axis by its face, with two points. Nothing waits, nothing is dropped. */
	const Capsule< float > capsule{Vec3{0.2F, 0.3F, 0.3F}, Vec3{0.8F, 0.3F, 0.75F}, 0.32F};
	const auto inside = flatInside();

	Filter filter{EdgeTolerances};
	ContactManifold< float > onNear;
	ContactManifold< float > onFar;

	ASSERT_TRUE(computeContactManifold(capsule, NearHalf, onNear));
	ASSERT_TRUE(computeContactManifold(capsule, FarHalf, onFar));
	EXPECT_TRUE(filter.add(NearHalf, GroundUp, inside, onNear, 1U));
	EXPECT_TRUE(filter.add(FarHalf, GroundUp, inside, onFar, 2U));
	EXPECT_NEAR(onNear.normal()[Y], -1.0F, Tolerance);
	EXPECT_NEAR(onFar.normal()[Y], -1.0F, Tolerance);
	EXPECT_EQ(onNear.points().size(), 2U);
	EXPECT_EQ(onFar.points().size(), 2U);
	EXPECT_EQ(filter.pending(), 0U);
	EXPECT_TRUE(flushed(filter).empty());
}
