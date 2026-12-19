/*
 * src/Testing/test_MathSpace3DManifoldMerge.cpp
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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/Space3D/Contacts/BoxTriangle.hpp"
#include "Math/Space3D/Contacts/CapsuleTriangle.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Contacts/ManifoldMerge.hpp"
#include "Math/Space3D/Contacts/SphereTriangle.hpp"
#include "Math/Space3D/OrientedBox.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

using namespace EmEn::Base::Math;
using namespace EmEn::Base::Math::Space3D;

namespace
{
	using Vec3 = Vector< 3, float >;
	using GroundPositions = std::vector< std::array< float, 2 > >;

	constexpr float Tolerance{1.0e-5F};
	constexpr float OneDegree{std::numbers::pi_v< float > / 180.0F};

	/** The merge angle of the engine (owner, 2026-12-18): 5°. */
	const float MergeCosine{cosine(5.0F * OneDegree)};

	/** The triangles of a flat 1 m grid on Y = 0, the cells [firstX, lastX) × [firstZ, lastZ): each cell split along its
	 * (x, z) → (x + 1, z + 1) diagonal, both halves wound upward; a triangle's index is its place in the list. */
	template< int firstX = -2, int lastX = 2, int firstZ = -2, int lastZ = 2 >
	std::vector< Triangle< float > >
	flatGrid ()
	{
		std::vector< Triangle< float > > triangles;

		for ( int cellZ = firstZ; cellZ < lastZ; ++cellZ )
		{
			for ( int cellX = firstX; cellX < lastX; ++cellX )
			{
				const auto x = static_cast< float >(cellX);
				const auto z = static_cast< float >(cellZ);
				const Vec3 p00{x, 0.0F, z};
				const Vec3 p10{x + 1.0F, 0.0F, z};
				const Vec3 p01{x, 0.0F, z + 1.0F};
				const Vec3 p11{x + 1.0F, 0.0F, z + 1.0F};

				triangles.emplace_back(p00, p01, p11);
				triangles.emplace_back(p00, p11, p10);
			}
		}

		return triangles;
	}

	/** An axis-aligned box. */
	OrientedBox< float >
	alignedBox (const Vec3 & center, float halfExtent)
	{
		return OrientedBox< float >{center, {Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}}, Vec3{halfExtent, halfExtent, halfExtent}};
	}

	/** The contacts of a shape (A) with every triangle of a surface it touches, one manifold per triangle. */
	template< typename shape_t >
	std::vector< SurfaceContact< float > >
	contactsWith (const shape_t & shape, const std::vector< Triangle< float > > & triangles)
	{
		std::vector< SurfaceContact< float > > contacts;
		ContactManifold< float > manifold;

		for ( size_t index = 0; index < triangles.size(); ++index )
		{
			if ( computeContactManifold(shape, triangles[index], manifold) )
			{
				contacts.emplace_back(manifold, static_cast< uint32_t >(index));
			}
		}

		return contacts;
	}

	/** A manifold of one normal and its points. */
	ContactManifold< float >
	manifoldOf (const Vec3 & normal, std::initializer_list< ContactPoint< float > > points)
	{
		ContactManifold< float > manifold;

		manifold.setNormal(normal);

		for ( const auto & point : points )
		{
			static_cast< void >(manifold.addPoint(point));
		}

		return manifold;
	}

	/** A downward normal tilted by an angle about Z. */
	Vec3
	tiltedDown (float angle)
	{
		return Vec3{sine(angle), -cosine(angle), 0.0F};
	}

	/** Runs the merge and keeps what it gives, in its order. */
	template< typename shape_feature_t >
	std::vector< MergedManifold< float > >
	merged (std::vector< SurfaceContact< float > > contacts, const shape_feature_t & shapeFeature)
	{
		std::vector< MergedManifold< float > > result;

		mergeSurfaceContacts(std::span{contacts}, MergeCosine, shapeFeature, [&result] (const MergedManifold< float > & manifold) {
			result.push_back(manifold);
		});

		return result;
	}

	/** A test classifier: the ids under 16 name a feature of the shape alone. */
	std::optional< uint32_t >
	underSixteen (uint32_t featureId) noexcept
	{
		if ( featureId < 16U )
		{
			return featureId;
		}

		return std::nullopt;
	}

	size_t
	pointCount (const std::vector< SurfaceContact< float > > & contacts)
	{
		size_t count = 0;

		for ( const auto & contact : contacts )
		{
			count += contact.manifold().points().size();
		}

		return count;
	}

	/** The positions (x, z) of the points of a triangle's manifold whose id names a corner of the box alone. */
	GroundPositions
	boxCornersOf (const ContactManifold< float > & manifold)
	{
		GroundPositions corners;

		for ( const auto & point : manifold.points() )
		{
			if ( boxTriangleShapeFeature(point.featureId()).has_value() )
			{
				corners.push_back({point.position()[X], point.position()[Z]});
			}
		}

		return corners;
	}

	/** What a merged manifold holds — a census, so that a test asserts on counts (static analysis ledger, § How
	 * clang-tidy counts a GoogleTest assertion). */
	struct MergedCensus
	{
		/** The positions (x, z) of every point, sorted. */
		GroundPositions positions;
		/** The range of the depths. */
		float shallowest{std::numeric_limits< float >::infinity()};
		float deepest{-std::numeric_limits< float >::infinity()};
		/** How many ids name a feature of the shape alone: no triangle in their high word, the classifier's. */
		size_t shapeFeatures{0};
	};

	template< typename shape_feature_t >
	MergedCensus
	censusOf (const MergedManifold< float > & manifold, const shape_feature_t & shapeFeature)
	{
		MergedCensus census;

		for ( const auto & point : manifold.points() )
		{
			census.positions.push_back({point.position()[X], point.position()[Z]});
			census.shallowest = std::min(census.shallowest, point.depth());
			census.deepest = std::max(census.deepest, point.depth());

			if ( (point.featureId() >> 32U) == 0U && shapeFeature(static_cast< uint32_t >(point.featureId())).has_value() )
			{
				++census.shapeFeatures;
			}
		}

		std::ranges::sort(census.positions);

		return census;
	}

	/** The largest gap, on either axis, between sorted positions and the expected ones; infinity when their counts
	 * differ. */
	float
	largestGap (const GroundPositions & positions, const GroundPositions & expected)
	{
		if ( positions.size() != expected.size() )
		{
			return std::numeric_limits< float >::infinity();
		}

		float gap = 0.0F;

		for ( size_t index = 0; index < positions.size(); ++index )
		{
			gap = std::max({gap, std::abs(positions[index][0] - expected[index][0]), std::abs(positions[index][1] - expected[index][1])});
		}

		return gap;
	}

	/** How many merged manifolds, from the second on, are one point at no depth along a direction of the ground (no Y). */
	size_t
	grazingGroupsAfterTheFirst (const std::vector< MergedManifold< float > > & result)
	{
		size_t count = 0;

		for ( size_t index = 1; index < result.size(); ++index )
		{
			const auto & manifold = result[index];

			if ( std::abs(manifold.normal()[Y]) < Tolerance && manifold.points().size() == 1U && std::abs(manifold.points().front().depth()) < Tolerance )
			{
				++count;
			}
		}

		return count;
	}

	/** Replaces each contact whose normal leans beyond the merge angle from the vertical by the contact along its
	 * triangle's face, upward (what the engine does across an internal edge). The count replaced, nothing when one gave
	 * no contact. */
	std::optional< size_t >
	sideContactsAlongTheFace (const OrientedBox< float > & box, const std::vector< Triangle< float > > & triangles, std::vector< SurfaceContact< float > > & contacts)
	{
		size_t replaced = 0;

		for ( auto & contact : contacts )
		{
			if ( std::abs(contact.manifold().normal()[Y]) >= MergeCosine )
			{
				continue;
			}

			ContactManifold< float > alongFace;

			if ( !computeContactManifoldAlongFace(box, triangles[contact.triangle()], Vec3{0.0F, 1.0F, 0.0F}, alongFace) )
			{
				return std::nullopt;
			}

			contact = SurfaceContact< float >{alongFace, contact.triangle()};

			++replaced;
		}

		return replaced;
	}

	/** The point of a merged manifold with an id, if any. */
	std::optional< MergedContactPoint< float > >
	pointWithId (const MergedManifold< float > & manifold, uint64_t featureId)
	{
		for ( const auto & point : manifold.points() )
		{
			if ( point.featureId() == featureId )
			{
				return point;
			}
		}

		return std::nullopt;
	}

	/** Whether two vectors hold the same bits (Vector's own == allows an epsilon). */
	bool
	sameBits (const Vec3 & lhs, const Vec3 & rhs)
	{
		return lhs[X] == rhs[X] && lhs[Y] == rhs[Y] && lhs[Z] == rhs[Z];
	}

	/** Whether two merges gave the same manifolds, to the bit, in the same order. */
	bool
	sameMerge (const std::vector< MergedManifold< float > > & lhs, const std::vector< MergedManifold< float > > & rhs)
	{
		const auto samePoint = [] (const MergedContactPoint< float > & a, const MergedContactPoint< float > & b) {
			return a.featureId() == b.featureId() && a.depth() == b.depth() && sameBits(a.position(), b.position());
		};

		return std::ranges::equal(lhs, rhs, [&samePoint] (const MergedManifold< float > & a, const MergedManifold< float > & b) {
			return a.triangle() == b.triangle() && a.memberCount() == b.memberCount() && a.grouped() == b.grouped() && sameBits(a.normal(), b.normal()) && std::ranges::equal(a.points(), b.points(), samePoint);
		});
	}

	/** The merge of a set of contacts given in every order: the first order's result, and how many others differ. */
	struct OrderCensus
	{
		std::vector< MergedManifold< float > > reference;
		size_t orders{0};
		size_t differing{0};
	};

	OrderCensus
	everyOrderOf (const std::vector< SurfaceContact< float > > & contacts)
	{
		OrderCensus census;
		std::vector< size_t > order(contacts.size());

		std::iota(order.begin(), order.end(), size_t{0});

		for ( bool more = true; more; more = std::ranges::next_permutation(order).found )
		{
			std::vector< SurfaceContact< float > > shuffled;

			shuffled.reserve(order.size());

			for ( const auto index : order )
			{
				shuffled.push_back(contacts[index]);
			}

			auto result = merged(std::move(shuffled), underSixteen);

			if ( census.orders == 0 )
			{
				census.reference = std::move(result);
			}
			else if ( !sameMerge(result, census.reference) )
			{
				++census.differing;
			}

			++census.orders;
		}

		return census;
	}

	/** Nine directions 10° apart, the deeper the less tilted, each on its own triangle (its index). */
	std::vector< SurfaceContact< float > >
	nineDirections ()
	{
		std::vector< SurfaceContact< float > > contacts;

		for ( uint32_t index = 0; index < MaxMergedGroups + 1; ++index )
		{
			const float depth = 0.1F - (0.01F * static_cast< float >(index));

			contacts.emplace_back(manifoldOf(tiltedDown(10.0F * OneDegree * static_cast< float >(index)), {ContactPoint< float >{Vec3{static_cast< float >(index), 0.0F, 0.0F}, depth, 0x40U}}), index);
		}

		return contacts;
	}

	/** How many merged manifolds, from the second on, are groups named by the triangle before their place. */
	size_t
	groupsInTheOrderStarted (const std::vector< MergedManifold< float > > & result)
	{
		size_t count = 0;

		for ( size_t index = 1; index < result.size(); ++index )
		{
			if ( result[index].grouped() && result[index].triangle() == index - 1 )
			{
				++count;
			}
		}

		return count;
	}
}

TEST(MathSpace3DManifoldMerge, mergedFeatureIdCarriesTheTriangleUnlessTheShapeOwnsTheFeature)
{
	EXPECT_EQ(mergedFeatureId(5U, 7U, std::nullopt), (uint64_t{7} << 32U) | 5U);
	EXPECT_EQ(mergedFeatureId(5U, 0U, std::nullopt), uint64_t{5});
	EXPECT_EQ(mergedFeatureId(5U, 7U, 9U), uint64_t{9});
	EXPECT_EQ(mergedFeatureId(0xFFFFFFFFU, 0xFFFFFFFFU, std::nullopt), 0xFFFFFFFFFFFFFFFFULL);
}

TEST(MathSpace3DManifoldMerge, theClassifiersNameTheFeaturesOfTheShapeAlone)
{
	/* A box: a corner of the incident face kept by the triangle's clip (0x10000000 | face << 16 | key under 4). */
	EXPECT_EQ(boxTriangleShapeFeature(0x10030002U), std::optional< uint32_t >{0x10030002U});
	EXPECT_EQ(boxTriangleShapeFeature(0x10000000U), std::optional< uint32_t >{0x10000000U});
	EXPECT_FALSE(boxTriangleShapeFeature(0x10030104U).has_value());
	EXPECT_FALSE(boxTriangleShapeFeature(0x20030001U).has_value());
	EXPECT_FALSE(boxTriangleShapeFeature(0x80000102U).has_value());

	/* A sphere: always its one surface point. A capsule: never. */
	EXPECT_EQ(sphereTriangleShapeFeature(0x107U), std::optional< uint32_t >{SphereShapeFeature});
	EXPECT_EQ(sphereTriangleShapeFeature(3U), std::optional< uint32_t >{SphereShapeFeature});
	EXPECT_FALSE(capsuleTriangleShapeFeature(0x1000U).has_value());
	EXPECT_FALSE(capsuleTriangleShapeFeature(0x4001U).has_value());
}

TEST(MathSpace3DManifoldMerge, aTriangleThatHoldsACornerOfTheBoxNamesThatCornerAlone)
{
	/* A real box on a triangle that holds one of its corners: that corner is the box's, the clip's crossings are not.
	 * Cell (0, 0), its half under the (x, z) → (x + 1, z + 1) diagonal: it holds the corner (0.8, 0.6). */
	const auto triangles = flatGrid();
	ContactManifold< float > manifold;

	ASSERT_TRUE(computeContactManifold(alignedBox({0.3F, 0.49F, 0.1F}, 0.5F), triangles[21], manifold));
	EXPECT_GT(manifold.points().size(), 1U);
	EXPECT_LT(largestGap(boxCornersOf(manifold), {{0.8F, 0.6F}}), Tolerance);
}

TEST(MathSpace3DManifoldMerge, aBoxFlatOnAGridIsOneManifoldOfItsFourCorners)
{
	/* A 1 m box resting 1 cm into a 1 m grid: one manifold per triangle it overlaps, before the merge. */
	const auto contacts = contactsWith(alignedBox({0.3F, 0.49F, 0.1F}, 0.5F), flatGrid());

	ASSERT_GE(contacts.size(), 5U);
	ASSERT_GT(pointCount(contacts), 8U);

	const auto result = merged(contacts, boxTriangleShapeFeature);

	ASSERT_EQ(result.size(), 1U);
	EXPECT_TRUE(result.front().grouped());
	EXPECT_EQ(result.front().memberCount(), contacts.size());
	EXPECT_NEAR(result.front().normal()[Y], -1.0F, Tolerance);

	/* Its four corners, each named by the box alone whatever triangle reported it. */
	const auto census = censusOf(result.front(), boxTriangleShapeFeature);

	EXPECT_EQ(census.shapeFeatures, 4U);
	EXPECT_NEAR(census.shallowest, 0.01F, Tolerance);
	EXPECT_NEAR(census.deepest, 0.01F, Tolerance);
	EXPECT_LT(largestGap(census.positions, {{-0.2F, -0.4F}, {-0.2F, 0.6F}, {0.8F, -0.4F}, {0.8F, 0.6F}}), Tolerance);
}

TEST(MathSpace3DManifoldMerge, aBoxCentredOverAGridVertexKeepsItsFourCorners)
{
	/* The bench's drop: the box's centre over a vertex, its corners on the cells' diagonals (two triangles each). */
	const auto contacts = contactsWith(alignedBox({0.0F, 0.49F, 0.0F}, 0.5F), flatGrid());

	ASSERT_GE(contacts.size(), 6U);

	const auto result = merged(contacts, boxTriangleShapeFeature);

	/* The face, the deepest group, first: one manifold of the four corners. Then the two triangles that only touch a
	 * corner (on their diagonal): they answer an EDGE axis along the ground, untouched by the merge. The engine's cone
	 * rule turns them to the face before the merge (it knows the neighbours, the generator does not). */
	ASSERT_EQ(result.size(), 3U);
	EXPECT_NEAR(result.front().normal()[Y], -1.0F, Tolerance);

	const auto census = censusOf(result.front(), boxTriangleShapeFeature);

	EXPECT_NEAR(census.shallowest, 0.01F, Tolerance);
	EXPECT_NEAR(census.deepest, 0.01F, Tolerance);
	EXPECT_LT(largestGap(census.positions, {{-0.5F, -0.5F}, {-0.5F, 0.5F}, {0.5F, -0.5F}, {0.5F, 0.5F}}), Tolerance);
	EXPECT_EQ(grazingGroupsAfterTheFirst(result), 2U);
}

TEST(MathSpace3DManifoldMerge, anInflatedBoxOverhangingACellKeepsItsFourCornersWhenItsSideContactsGoAlongTheFace)
{
	/* A 1 m box inflated by a 2 cm speculative margin, 2.2 cm into the grid, its -X face 2 cm over the cells beside: their
	 * triangles answer the box's SIDE face (2 cm sideways is cheaper than 2.2 cm up). A surface that knows those edges
	 * are internal replaces such a contact by the one along the triangle's face (computeContactManifoldAlongFace()): the
	 * box's bottom over it, at its true depth. Then the contacts are one manifold, of the inflated box's four corners. */
	const auto box = alignedBox({-3.5F, 0.498F, -30.0F}, 0.52F);
	const auto triangles = flatGrid< -6, 0, -32, -28 >();
	auto contacts = contactsWith(box, triangles);

	const auto replaced = sideContactsAlongTheFace(box, triangles, contacts);

	ASSERT_TRUE(replaced.has_value());
	EXPECT_GT(replaced.value_or(0U), 0U);

	const auto result = merged(contacts, boxTriangleShapeFeature);

	ASSERT_EQ(result.size(), 1U);

	const auto census = censusOf(result.front(), boxTriangleShapeFeature);

	EXPECT_EQ(census.shapeFeatures, 4U);
	EXPECT_NEAR(census.shallowest, 0.022F, Tolerance);
	EXPECT_NEAR(census.deepest, 0.022F, Tolerance);
	EXPECT_LT(largestGap(census.positions, {{-4.02F, -30.52F}, {-4.02F, -29.48F}, {-2.98F, -30.52F}, {-2.98F, -29.48F}}), Tolerance);
}

TEST(MathSpace3DManifoldMerge, aSphereOverAGridVertexIsOnePoint)
{
	/* Six triangles meet at the vertex under the ball: six manifolds of one point each, at the same place. */
	const auto contacts = contactsWith(Sphere< float >{0.5F, Vec3{0.0F, 0.49F, 0.0F}}, flatGrid());

	ASSERT_EQ(contacts.size(), 6U);

	const auto result = merged(contacts, sphereTriangleShapeFeature);

	ASSERT_EQ(result.size(), 1U);
	EXPECT_EQ(result.front().memberCount(), 6U);
	ASSERT_EQ(result.front().points().size(), 1U);

	const auto & point = result.front().points().front();

	EXPECT_EQ(point.featureId(), uint64_t{SphereShapeFeature});
	EXPECT_NEAR(point.depth(), 0.01F, Tolerance);
	EXPECT_NEAR(point.position()[X], 0.0F, Tolerance);
	EXPECT_NEAR(point.position()[Y], -0.005F, Tolerance);
	EXPECT_NEAR(point.position()[Z], 0.0F, Tolerance);
}

TEST(MathSpace3DManifoldMerge, theMergeAngleSeparatesTheGroups)
{
	const ContactPoint< float > deep{Vec3{0.0F, 0.0F, 0.0F}, 0.02F, 32U};
	const ContactPoint< float > shallow{Vec3{1.0F, 0.0F, 0.0F}, 0.01F, 33U};

	/* 4.9° apart: one contact, the normal of the deeper. */
	const auto within = merged({SurfaceContact< float >{manifoldOf(tiltedDown(4.9F * OneDegree), {shallow}), 1U}, SurfaceContact< float >{manifoldOf(tiltedDown(0.0F), {deep}), 2U}}, underSixteen);

	ASSERT_EQ(within.size(), 1U);
	EXPECT_EQ(within.front().triangle(), 2U);
	EXPECT_EQ(within.front().normal()[X], 0.0F);
	EXPECT_EQ(within.front().points().size(), 2U);

	/* 5.1° apart: a real ridge, one manifold per side, the deeper first. */
	const auto beyond = merged({SurfaceContact< float >{manifoldOf(tiltedDown(5.1F * OneDegree), {shallow}), 1U}, SurfaceContact< float >{manifoldOf(tiltedDown(0.0F), {deep}), 2U}}, underSixteen);

	ASSERT_EQ(beyond.size(), 2U);
	EXPECT_EQ(beyond[0].triangle(), 2U);
	EXPECT_EQ(beyond[1].triangle(), 1U);
	EXPECT_TRUE(beyond[0].grouped());
	EXPECT_TRUE(beyond[1].grouped());
}

TEST(MathSpace3DManifoldMerge, aFeatureOfTheShapeIsOnePointTheDeeperKept)
{
	const Vec3 down{0.0F, -1.0F, 0.0F};

	const auto result = merged({
		SurfaceContact< float >{manifoldOf(down, {ContactPoint< float >{Vec3{0.0F, 0.0F, 0.0F}, 0.02F, 3U}, ContactPoint< float >{Vec3{1.0F, 0.0F, 0.0F}, 0.02F, 0x20U}}), 5U},
		SurfaceContact< float >{manifoldOf(down, {ContactPoint< float >{Vec3{0.0F, 0.0F, 0.1F}, 0.03F, 3U}, ContactPoint< float >{Vec3{2.0F, 0.0F, 0.0F}, 0.01F, 0x20U}}), 7U}
	}, underSixteen);

	ASSERT_EQ(result.size(), 1U);
	EXPECT_EQ(result.front().triangle(), 7U);
	ASSERT_EQ(result.front().points().size(), 3U);

	/* The shape's feature once: the one of triangle 7, the deeper. */
	const auto shapePoint = pointWithId(result.front(), 3U);

	ASSERT_TRUE(shapePoint.has_value());
	EXPECT_EQ(shapePoint.value_or(MergedContactPoint< float >{}).depth(), 0.03F);
	EXPECT_EQ(shapePoint.value_or(MergedContactPoint< float >{}).position()[Z], 0.1F);

	/* A point of a triangle keeps it: the same id from two triangles is two points. */
	EXPECT_TRUE(pointWithId(result.front(), (uint64_t{5} << 32U) | 0x20U).has_value());
	EXPECT_TRUE(pointWithId(result.front(), (uint64_t{7} << 32U) | 0x20U).has_value());
}

TEST(MathSpace3DManifoldMerge, theResultDoesNotDependOnTheOrderOfTheContacts)
{
	const std::vector< SurfaceContact< float > > contacts{
		{manifoldOf(tiltedDown(0.0F), {ContactPoint< float >{Vec3{0.0F, 0.0F, 0.0F}, 0.02F, 1U}, ContactPoint< float >{Vec3{1.0F, 0.0F, 0.0F}, 0.02F, 0x21U}}), 4U},
		{manifoldOf(tiltedDown(2.0F * OneDegree), {ContactPoint< float >{Vec3{0.0F, 0.0F, 1.0F}, 0.02F, 2U}, ContactPoint< float >{Vec3{1.0F, 0.0F, 1.0F}, 0.015F, 0x22U}}), 9U},
		{manifoldOf(tiltedDown(30.0F * OneDegree), {ContactPoint< float >{Vec3{3.0F, 0.0F, 0.0F}, 0.01F, 0x23U}}), 2U},
		{manifoldOf(tiltedDown(1.0F * OneDegree), {ContactPoint< float >{Vec3{0.5F, 0.0F, 2.0F}, 0.03F, 0x24U}, ContactPoint< float >{Vec3{2.0F, 0.0F, 2.0F}, 0.005F, 1U}}), 6U}
	};

	const auto census = everyOrderOf(contacts);

	/* The 24 orders give the same manifolds, to the bit. */
	EXPECT_EQ(census.orders, 24U);
	EXPECT_EQ(census.differing, 0U);

	/* Two directions: the three within 2° of each other (the deepest, triangle 6, names it), the one at 30°. */
	ASSERT_EQ(census.reference.size(), 2U);
	EXPECT_EQ(census.reference[0].triangle(), 6U);
	EXPECT_EQ(census.reference[0].memberCount(), 3U);
	EXPECT_EQ(census.reference[1].triangle(), 2U);
}

TEST(MathSpace3DManifoldMerge, beyondTheGroupsAManifoldPassesAlone)
{
	/* Nine directions 10° apart, the deeper the less tilted: eight groups, the ninth (the shallowest) alone. */
	const auto result = merged(nineDirections(), underSixteen);

	ASSERT_EQ(result.size(), MaxMergedGroups + 1);

	/* The one that passed alone is given at once, the groups at the end, in the order they were started. */
	EXPECT_FALSE(result[0].grouped());
	EXPECT_EQ(result[0].triangle(), MaxMergedGroups);
	EXPECT_EQ(result[0].memberCount(), 1U);
	ASSERT_EQ(result[0].points().size(), 1U);
	EXPECT_EQ(result[0].points().front().featureId(), (uint64_t{MaxMergedGroups} << 32U) | 0x40U);
	EXPECT_EQ(groupsInTheOrderStarted(result), MaxMergedGroups);
}

TEST(MathSpace3DManifoldMerge, nothingInNothingOut)
{
	size_t calls = 0;
	std::vector< SurfaceContact< float > > none;

	mergeSurfaceContacts(std::span{none}, MergeCosine, underSixteen, [&calls] (const MergedManifold< float > &) {
		++calls;
	});

	EXPECT_EQ(calls, 0U);

	/* An empty manifold is no contact. */
	std::vector< SurfaceContact< float > > empty{SurfaceContact< float >{ContactManifold< float >{}, 3U}};

	mergeSurfaceContacts(std::span{empty}, MergeCosine, underSixteen, [&calls] (const MergedManifold< float > &) {
		++calls;
	});

	EXPECT_EQ(calls, 0U);
}
