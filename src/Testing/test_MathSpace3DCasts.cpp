/*
 * src/Testing/test_MathSpace3DCasts.cpp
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
#include <optional>
#include <string>
#include <vector>

/* Local inclusions. */
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/Casts/ShapeCast.hpp"
#include "Math/Space3D/Contacts/CapsuleTriangle.hpp"
#include "Math/Space3D/Contacts/SphereTriangle.hpp"
#include "Math/Space3D/OrientedBox.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"

using namespace EmEn::Base::Math;
using namespace EmEn::Base::Math::Space3D;

namespace
{
	using Vec3 = Vector< 3, float >;

	constexpr float Tolerance{1.0e-3F};

	OrientedBox< float >
	axisBox (const Vec3 & center, const Vec3 & halfExtents)
	{
		return OrientedBox< float >{center, {Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}}, halfExtents};
	}

	/** The ground: a 20 × 1 × 20 slab whose top face is the plane Y = 0. */
	OrientedBox< float >
	ground ()
	{
		return axisBox({0.0F, -0.5F, 0.0F}, {10.0F, 0.5F, 10.0F});
	}

	/** A triangle of the same plane, around the origin. */
	Triangle< float >
	floorTriangle ()
	{
		return {Vec3{-5.0F, 0.0F, -5.0F}, Vec3{0.0F, 0.0F, 5.0F}, Vec3{5.0F, 0.0F, -5.0F}};
	}

	/** Whether a ray meets the ground, or the triangle of its plane. */
	bool
	meetsAnything (const Vec3 & origin, const Vec3 & motion)
	{
		CastHit< float > hit;

		return castRay(origin, motion, ground(), hit) || castRay(origin, motion, floorTriangle(), hit);
	}

	void
	expectVector (const Vec3 & actual, const Vec3 & expected, float tolerance = Tolerance)
	{
		EXPECT_NEAR(actual[X], expected[X], tolerance);
		EXPECT_NEAR(actual[Y], expected[Y], tolerance);
		EXPECT_NEAR(actual[Z], expected[Z], tolerance);
	}

	/** A 32-bit LCG (Numerical Recipes constants): the same draws on every platform, as long as an expression draws ONCE. The operands of
	 * an operator are evaluated in the order the compiler chooses: until 2026-12-26, GCC drew other rays than clang and MSVC, and only
	 * these two met the one that failed. */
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
				return {this->uniform(low, high), this->uniform(low, high), this->uniform(low, high)};
			}

		private:

			uint32_t m_state;
	};

	/** A box turned at random, far from the origin; nothing when the axes drawn are too close to parallel. */
	std::optional< OrientedBox< float > >
	turnedBox (Draw & draw)
	{
		const auto first = draw.vector(-1.0F, 1.0F).normalized();
		const auto across = Vec3::crossProduct(first, draw.vector(-1.0F, 1.0F));

		if ( across.length() < 0.2F )
		{
			return std::nullopt;
		}

		const auto second = across.normalized();
		const auto center = draw.vector(-200.0F, 200.0F);

		return OrientedBox< float >{center, {first, second, Vec3::crossProduct(first, second)}, draw.vector(0.5F, 6.0F)};
	}

	struct SlabEntry
	{
		Vec3 point;
		Vec3 normal;
	};

	/** Where a ray enters a box by the method of the slabs: the one it enters last. Nothing for a miss, or near an edge, where two faces
	 * are as good. */
	std::optional< SlabEntry >
	slabEntered (const OrientedBox< float > & box, const Vec3 & origin, const Vec3 & motion)
	{
		constexpr float EdgeMargin{0.05F};

		auto entry = 0.0F;
		auto leave = 1.0F;
		size_t face = 0;

		for ( size_t axis = 0; axis < 3; ++axis )
		{
			const auto from = Vec3::dotProduct(origin - box.center(), box.axis(axis));
			const auto along = Vec3::dotProduct(motion, box.axis(axis));
			const auto one = (-box.halfExtent(axis) - from) / along;
			const auto two = (box.halfExtent(axis) - from) / along;

			if ( std::min(one, two) > entry )
			{
				entry = std::min(one, two);
				face = axis;
			}

			leave = std::min(leave, std::max(one, two));
		}

		if ( entry >= leave )
		{
			return std::nullopt;
		}

		const auto point = origin + (motion * entry);

		for ( size_t axis = 0; axis < 3; ++axis )
		{
			if ( axis != face && std::abs(Vec3::dotProduct(point - box.center(), box.axis(axis))) > box.halfExtent(axis) - EdgeMargin )
			{
				return std::nullopt;
			}
		}

		return SlabEntry{.point = point, .normal = Vec3::dotProduct(motion, box.axis(face)) > 0.0F ? -box.axis(face) : box.axis(face)};
	}

	struct RayOnBox
	{
		OrientedBox< float > box;
		Vec3 origin;
		Vec3 motion;
		SlabEntry entry;
	};

	/** A ray drawn at random toward a turned box; nothing when it enters by no clear face. */
	std::optional< RayOnBox >
	rayOnTurnedBox (Draw & draw)
	{
		const auto box = turnedBox(draw);

		if ( !box.has_value() )
		{
			return std::nullopt;
		}

		const auto away = draw.vector(-1.0F, 1.0F).normalized();
		const auto origin = box->center() + (away * draw.uniform(12.0F, 30.0F));
		const auto motion = (box->center() + (draw.vector(-1.0F, 1.0F) * 4.0F) - origin) * 1.5F;
		const auto entry = slabEntered(*box, origin, motion);

		if ( !entry.has_value() )
		{
			return std::nullopt;
		}

		return RayOnBox{.box = *box, .origin = origin, .motion = motion, .entry = *entry};
	}

	using Exact = Vector< 3, double >;

	Exact
	exact (const Vec3 & vector)
	{
		return {static_cast< double >(vector[X]), static_cast< double >(vector[Y]), static_cast< double >(vector[Z])};
	}

	/** A triangle far from the origin, and a ray of 32 m toward its plane, most of them at a few degrees from it. */
	struct FarRay
	{
		Triangle< float > triangle;
		Vec3 origin;
		Vec3 motion;
	};

	FarRay
	farRay (Draw & draw, float away)
	{
		const auto first = draw.vector(-1.0F, 1.0F).normalized();
		const auto normal = Vec3::crossProduct(first, draw.vector(-1.0F, 1.0F)).normalized();
		const auto second = Vec3::crossProduct(normal, first);
		const auto center = draw.vector(-1.0F, 1.0F).normalized() * away;
		const auto width = draw.uniform(1.0F, 10.0F);
		const auto depth = draw.uniform(1.0F, 10.0F);
		const auto across = first * draw.uniform(-1.0F, 1.0F);
		const auto along = second * draw.uniform(-1.0F, 1.0F);
		const auto direction = (across + along + (normal * draw.uniform(-0.1F, 0.1F))).normalized();
		const auto aimAcross = first * (width * draw.uniform(-1.2F, 1.2F));
		const auto aim = center + aimAcross + (second * (depth * draw.uniform(-1.2F, 1.2F)));

		return {
			.triangle = Triangle< float >{center - (first * width) - (second * depth), center + (first * width) - (second * depth), center + (second * depth)},
			.origin = aim - (direction * draw.uniform(1.0F, 31.0F)),
			.motion = direction * 32.0F
		};
	}

	/** What a ray and a triangle do, computed in double precision from the same floats. */
	struct FarTruth
	{
		Exact point;
		Exact normal;
		/** How far the point of the plane stands from the nearest edge: positive inside. */
		double inside{0.0};
		double fraction{0.0};
		/** How much nearer to the plane the whole motion comes, metres. */
		double descent{0.0};

		/** Whether single precision, and a contact tolerance of 0.1 mm, may answer otherwise: near an edge, near an end of the ray, or
		 * lying on the plane over metres (less than 0.02 degree). */
		[[nodiscard]]
		bool
		isUnclear () const noexcept
		{
			constexpr double Margin{0.01};
			constexpr double EndMargin{0.001};

			return std::abs(inside) < Margin || descent < Margin || std::abs(fraction) < EndMargin || std::abs(fraction - 1.0) < EndMargin;
		}

		[[nodiscard]]
		bool
		isMet () const noexcept
		{
			return inside > 0.0 && fraction > 0.0 && fraction < 1.0;
		}
	};

	FarTruth
	truthOf (const FarRay & ray)
	{
		const std::array< Exact, 3 > corners{exact(ray.triangle.pointA()), exact(ray.triangle.pointB()), exact(ray.triangle.pointC())};
		const auto origin = exact(ray.origin);
		const auto motion = exact(ray.motion);
		const auto normal = Exact::crossProduct(corners[1] - corners[0], corners[2] - corners[0]).normalized();
		const auto along = Exact::dotProduct(motion, normal);

		FarTruth truth;
		truth.fraction = Exact::dotProduct(corners[0] - origin, normal) / along;
		truth.descent = std::abs(along);
		truth.point = origin + (motion * truth.fraction);
		truth.normal = along > 0.0 ? -normal : normal;

		const auto edgeSide = [&] (const Exact & from, const Exact & to) {
			return Exact::dotProduct(Exact::crossProduct((to - from).normalized(), truth.point - from), normal);
		};

		truth.inside = std::min({edgeSide(corners[0], corners[1]), edgeSide(corners[1], corners[2]), edgeSide(corners[2], corners[0])});

		return truth;
	}

	/** How many rays are cast at each distance. */
	constexpr uint32_t FarDraws{20000};

	/** Casts rays at this distance from the origin; a line for each one that answers wrong. */
	std::vector< std::string >
	wrongAnswersAt (float away, uint32_t & met)
	{
		/* Eight steps of a float at that distance, and never less than the width of a hair. */
		const auto precision = std::max(1.0e-4, static_cast< double >(away) * 8.0 * static_cast< double >(std::numeric_limits< float >::epsilon()));

		std::vector< std::string > wrong;
		Draw draw{20271228U};

		for ( uint32_t index = 0; index < FarDraws; ++index )
		{
			const auto ray = farRay(draw, away);
			const auto truth = truthOf(ray);
			if ( truth.isUnclear() )
			{
				continue;
			}

			CastHit< float > hit;

			if ( castRay(ray.origin, ray.motion, ray.triangle, hit) != truth.isMet() )
			{
				wrong.push_back((truth.isMet() ? "missed, draw " : "met beside it, draw ") + std::to_string(index));
			}
			else if ( truth.isMet() )
			{
				++met;

				const auto off = std::abs(Exact::dotProduct(exact(hit.point()) - truth.point, truth.normal));

				if ( off > precision || Exact::dotProduct(exact(hit.normal()), truth.normal) < 0.9999 )
				{
					wrong.push_back("off by " + std::to_string(off) + " m, draw " + std::to_string(index));
				}
			}
		}

		return wrong;
	}
}

TEST(MathSpace3DCasts, rayDownOntoTheGround)
{
	CastHit< float > hit;

	ASSERT_TRUE(castRay(Vec3{1.0F, 5.0F, 2.0F}, Vec3{0.0F, -10.0F, 0.0F}, ground(), hit));
	EXPECT_NEAR(hit.fraction(), 0.5F, Tolerance);
	expectVector(hit.point(), {1.0F, 0.0F, 2.0F});
	expectVector(hit.normal(), {0.0F, 1.0F, 0.0F});
	EXPECT_FALSE(hit.startedInside());
}

TEST(MathSpace3DCasts, rayMissesOrFallsShort)
{
	CastHit< float > hit;

	/* Above the ground, parallel to it. */
	EXPECT_FALSE(castRay(Vec3{0.0F, 1.0F, 0.0F}, Vec3{10.0F, 0.0F, 0.0F}, ground(), hit));
	/* Pointing down but too short to reach it. */
	EXPECT_FALSE(castRay(Vec3{0.0F, 5.0F, 0.0F}, Vec3{0.0F, -4.0F, 0.0F}, ground(), hit));
	/* Pointing away. */
	EXPECT_FALSE(castRay(Vec3{0.0F, 5.0F, 0.0F}, Vec3{0.0F, 4.0F, 0.0F}, ground(), hit));
}

TEST(MathSpace3DCasts, rayStartingInsideIsReported)
{
	CastHit< float > hit;

	ASSERT_TRUE(castRay(Vec3{0.0F, -0.2F, 0.0F}, Vec3{0.0F, -1.0F, 0.0F}, ground(), hit));
	EXPECT_EQ(hit.fraction(), 0.0F);
	EXPECT_TRUE(hit.startedInside());
}

TEST(MathSpace3DCasts, rayAnswersTheNormalOfTheFaceItMeets)
{
	/* A point has no radius: at the contact nothing is left between it and the face to read a direction from. Until 2026-12-26 the
	 * normal was that rounding noise, or the way back along the ray: a tower's wall answered "down". */
	const auto tower = axisBox({0.0F, -21.55348F, 60.0F}, {6.0F, 50.0F, 6.0F});
	const Vec3 wall{0.0F, 0.0F, -1.0F};
	CastHit< float > hit;

	for ( const auto & motion : {Vec3{0.0F, 0.0F, 4.0F}, Vec3{0.0F, -4.0F, 4.0F}, Vec3{0.0F, 4.0F, 4.0F}, Vec3{4.0F, -4.0F, 4.0F}, Vec3{-4.0F, 1.0F, 4.0F}} )
	{
		ASSERT_TRUE(castRay(Vec3{0.0F, 15.0F, 53.5F}, motion, tower, hit));
		EXPECT_NEAR(hit.point()[Z], 54.0F, Tolerance);
		expectVector(hit.normal(), wall);
	}

	/* A triangle, by both of its sides. */
	const Triangle< float > triangle{Vec3{-5.0F, 0.0F, -5.0F}, Vec3{0.0F, 0.0F, 5.0F}, Vec3{5.0F, 0.0F, -5.0F}};

	ASSERT_TRUE(castRay(Vec3{0.3F, 1.7F, 0.1F}, Vec3{1.1F, -3.3F, -0.7F}, triangle, hit));
	expectVector(hit.normal(), {0.0F, 1.0F, 0.0F});
	ASSERT_TRUE(castRay(Vec3{0.3F, -1.7F, 0.1F}, Vec3{1.1F, 3.3F, -0.7F}, triangle, hit));
	expectVector(hit.normal(), {0.0F, -1.0F, 0.0F});
}

TEST(MathSpace3DCasts, rayAgainstTurnedBoxesAnswersTheFaceOfTheSlabs)
{
	constexpr uint32_t Draws{20000};

	Draw draw{20271226U};
	uint32_t compared = 0;

	for ( uint32_t index = 0; index < Draws; ++index )
	{
		const auto ray = rayOnTurnedBox(draw);

		if ( !ray.has_value() )
		{
			continue;
		}

		CastHit< float > hit;

		ASSERT_TRUE(castRay(ray->origin, ray->motion, ray->box, hit)) << "draw " << index;
		ASSERT_GT(Vec3::dotProduct(hit.normal(), ray->entry.normal), 0.9999F) << "draw " << index;
		/* On the face's plane, to the rounding of a point 300 m from the origin. */
		ASSERT_NEAR(Vec3::dotProduct(hit.point() - ray->entry.point, ray->entry.normal), 0.0F, 0.1F * Tolerance) << "draw " << index;
		++compared;
	}

	EXPECT_GT(compared, Draws / 4);
}

TEST(MathSpace3DCasts, rayFarFromTheOriginMeetsTheTriangle)
{
	/* Until 2026-12-26 a ray advanced step by step, along the direction between the point and the surface: near it, that direction was
	 * rounding, and the ray was told it left. At less than five degrees, one ray of three went through a triangle 300 m from the origin. */
	for ( const auto away : {1.0F, 100.0F, 1000.0F, 3000.0F} )
	{
		uint32_t met = 0;
		const auto wrong = wrongAnswersAt(away, met);

		EXPECT_TRUE(wrong.empty()) << wrong.size() << " wrong answers, " << away << " m from the origin; the first one: " << wrong.front();
		EXPECT_GT(met, FarDraws / 5);
	}
}

TEST(MathSpace3DCasts, rayThroughASharedEdgeIsNotLost)
{
	/* Two triangles of a square, far from the origin, and rays aimed at their diagonal. */
	constexpr uint32_t Draws{20000};

	Draw draw{20271229U};
	uint32_t lost = 0;

	for ( uint32_t index = 0; index < Draws; ++index )
	{
		const auto first = draw.vector(-1.0F, 1.0F).normalized();
		const auto normal = Vec3::crossProduct(first, draw.vector(-1.0F, 1.0F)).normalized();
		const auto second = Vec3::crossProduct(normal, first);
		const auto corner = draw.vector(-1000.0F, 1000.0F);
		const auto opposite = corner + ((first + second) * 2.0F);
		const Triangle< float > left{corner, corner + (first * 2.0F), opposite};
		const Triangle< float > right{corner, opposite, corner + (second * 2.0F)};
		const auto aim = corner + ((opposite - corner) * draw.uniform(0.05F, 0.95F));
		const auto slope = first * draw.uniform(-1.0F, 1.0F);
		const auto direction = (slope - (normal * draw.uniform(0.05F, 1.0F))).normalized();
		const auto origin = aim - (direction * 16.0F);

		CastHit< float > hit;

		if ( !castRay(origin, direction * 32.0F, left, hit) && !castRay(origin, direction * 32.0F, right, hit) )
		{
			++lost;
		}
	}

	EXPECT_EQ(lost, 0U);
}

TEST(MathSpace3DCasts, rayEndingOrStartingOnASurface)
{
	/* Less than the contact tolerance (0.1 mm) before the surface, the ray touches it; more, it falls short. */
	const auto floor = floorTriangle();
	const Vec3 down{0.0F, -1.0F, 0.0F};
	CastHit< float > hit;

	ASSERT_TRUE(castRay(Vec3{0.0F, 1.00005F, 0.0F}, down, floor, hit));
	EXPECT_EQ(hit.fraction(), 1.0F);
	EXPECT_FALSE(castRay(Vec3{0.0F, 1.0005F, 0.0F}, down, floor, hit));
	ASSERT_TRUE(castRay(Vec3{0.0F, 1.00005F, 0.0F}, down, ground(), hit));
	EXPECT_EQ(hit.fraction(), 1.0F);
	EXPECT_FALSE(castRay(Vec3{0.0F, 1.0005F, 0.0F}, down, ground(), hit));

	/* From just above it: a contact at once toward it or along it, none away from it. */
	ASSERT_TRUE(castRay(Vec3{0.0F, 0.00005F, 0.0F}, down, floor, hit));
	EXPECT_EQ(hit.fraction(), 0.0F);
	EXPECT_FALSE(hit.startedInside());
	expectVector(hit.normal(), {0.0F, 1.0F, 0.0F});
	ASSERT_TRUE(castRay(Vec3{0.0F, 0.00005F, 0.0F}, Vec3{1.0F, 0.0F, 0.0F}, floor, hit));
	expectVector(hit.normal(), {0.0F, 1.0F, 0.0F});
	EXPECT_FALSE(castRay(Vec3{0.0F, 0.00005F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, floor, hit));

	/* From its very plane: reported, whatever the motion. Edge-on, from outside: a triangle has no thickness. */
	ASSERT_TRUE(castRay(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, floor, hit));
	EXPECT_TRUE(hit.startedInside());
	EXPECT_FALSE(castRay(Vec3{-20.0F, 0.0F, 0.0F}, Vec3{40.0F, 0.0F, 0.0F}, floor, hit));
}

TEST(MathSpace3DCasts, rayOfValuesThatAreNotFiniteMeetsNothing)
{
	constexpr auto NotANumber = std::numeric_limits< float >::quiet_NaN();
	constexpr auto Infinite = std::numeric_limits< float >::infinity();

	const Vec3 above{0.0F, 5.0F, 0.0F};
	const Vec3 down{0.0F, -10.0F, 0.0F};

	ASSERT_TRUE(meetsAnything(above, down));

	for ( const auto value : {NotANumber, Infinite, -Infinite} )
	{
		for ( const auto & bad : {Vec3{value, 0.0F, 0.0F}, Vec3{0.0F, value, 0.0F}, Vec3{0.0F, 0.0F, value}} )
		{
			EXPECT_FALSE(meetsAnything(above + bad, down)) << bad;
			EXPECT_FALSE(meetsAnything(above, down + bad)) << bad;
		}
	}
}

TEST(MathSpace3DCasts, rayStartingInsideALargeBoxIsReported)
{
	/* Until 2026-12-26, the rounding between the centre of the box and the point hid it: the ray answered a contact at once, its normal at
	 * random. The point is drawn on its own: built from the centre, its rounding would cancel out. */
	constexpr uint32_t Draws{5000};

	Draw draw{20271227U};

	for ( uint32_t index = 0; index < Draws; ++index )
	{
		const auto center = draw.vector(-100.0F, 100.0F);
		const auto inside = draw.vector(-100.0F, 100.0F);
		const auto halfExtents = Vec3{std::abs(inside[X] - center[X]), std::abs(inside[Y] - center[Y]), std::abs(inside[Z] - center[Z])} + draw.vector(0.5F, 5.0F);
		const auto motion = draw.vector(-1.0F, 1.0F).normalized() * 200.0F;

		CastHit< float > hit;

		ASSERT_TRUE(castRay(inside, motion, axisBox(center, halfExtents), hit)) << "draw " << index;
		ASSERT_TRUE(hit.startedInside()) << "draw " << index;
	}
}

TEST(MathSpace3DCasts, rayTouchingAWallAtItsStart)
{
	/* Less than the contact tolerance (0.1 mm) in front of a wall. */
	const auto wall = axisBox({0.0F, 0.0F, 60.0F}, {6.0F, 50.0F, 6.0F});
	const Vec3 start{0.0F, 15.0F, 53.99995F};
	CastHit< float > hit;

	/* Toward it: a contact at once, on that face. */
	ASSERT_TRUE(castRay(start, Vec3{0.0F, -4.0F, 0.5F}, wall, hit));
	EXPECT_FALSE(hit.startedInside());
	EXPECT_EQ(hit.fraction(), 0.0F);
	expectVector(hit.normal(), {0.0F, 0.0F, -1.0F});

	/* Away from it: nothing. */
	EXPECT_FALSE(castRay(start, Vec3{0.0F, -4.0F, -0.5F}, wall, hit));
}

TEST(MathSpace3DCasts, sphereDownOntoTheGround)
{
	CastHit< float > hit;

	ASSERT_TRUE(castSphere(Sphere< float >{0.5F, Vec3{1.0F, 5.0F, 2.0F}}, Vec3{0.0F, -10.0F, 0.0F}, ground(), hit));
	EXPECT_NEAR(hit.fraction(), 0.45F, Tolerance);
	expectVector(hit.point(), {1.0F, 0.0F, 2.0F});
	expectVector(hit.normal(), {0.0F, 1.0F, 0.0F});
}

TEST(MathSpace3DCasts, touchingAndLeavingIsNoContact)
{
	/* A sphere resting on the ground (touching) cast upwards: it leaves, nothing blocks it. Cast down: blocked at 0. */
	CastHit< float > hit;
	const Sphere< float > resting{0.5F, Vec3{0.0F, 0.5F, 0.0F}};

	EXPECT_FALSE(castSphere(resting, Vec3{0.0F, 1.0F, 0.0F}, ground(), hit));
	ASSERT_TRUE(castSphere(resting, Vec3{0.0F, -1.0F, 0.0F}, ground(), hit));
	EXPECT_NEAR(hit.fraction(), 0.0F, Tolerance);
	EXPECT_FALSE(hit.startedInside());
}

TEST(MathSpace3DCasts, capsuleDownOntoTheGround)
{
	/* A standing capsule, feet sphere centre at y = 1 (bottom at 0.5). */
	CastHit< float > hit;

	ASSERT_TRUE(castCapsule(Capsule< float >{Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 2.0F, 0.0F}, 0.5F}, Vec3{0.0F, -10.0F, 0.0F}, ground(), hit));
	EXPECT_NEAR(hit.fraction(), 0.05F, Tolerance);
	expectVector(hit.normal(), {0.0F, 1.0F, 0.0F});
}

TEST(MathSpace3DCasts, capsuleWalkingIntoAStepHitsItsTopEdge)
{
	/* A citadel step (0.29 m high, its face at x = 1.5) and a walking capsule whose lowest point is at y = 0.2: the
	 * lower hemisphere (centre y = 0.6, radius 0.4) meets the step's TOP EDGE (y = 0.29), where its horizontal radius is
	 * √(0.4² − 0.31²). The normal points from that edge to the hemisphere centre. */
	const auto step = axisBox({2.0F, 0.145F, 0.0F}, {0.5F, 0.145F, 1.0F});
	const Capsule< float > capsule{Vec3{0.0F, 0.6F, 0.0F}, Vec3{0.0F, 1.6F, 0.0F}, 0.4F};
	const float reachAtEdge = std::sqrt((0.4F * 0.4F) - (0.31F * 0.31F));
	const float expectedX = 1.5F - reachAtEdge;

	CastHit< float > hit;

	ASSERT_TRUE(castCapsule(capsule, Vec3{3.0F, 0.0F, 0.0F}, step, hit));
	EXPECT_NEAR(hit.fraction(), expectedX / 3.0F, Tolerance);
	expectVector(hit.point(), {1.5F, 0.29F, 0.0F});
	expectVector(hit.normal(), Vec3{-reachAtEdge, 0.31F, 0.0F}.normalized());
}

TEST(MathSpace3DCasts, sphereOntoASlopedTriangle)
{
	/* A 30° slope through the origin (rising towards +X), and a sphere dropped onto it. */
	const float angle = std::numbers::pi_v< float > / 6.0F;
	const Vec3 up{-std::sin(angle), std::cos(angle), 0.0F};
	const Triangle< float > slope{
		Vec3{-3.0F * std::cos(angle), -3.0F * std::sin(angle), 3.0F},
		Vec3{3.0F * std::cos(angle), 3.0F * std::sin(angle), 3.0F},
		Vec3{0.0F, 0.0F, -3.0F}
	};
	const Sphere< float > sphere{0.5F, Vec3{0.0F, 3.0F, 0.0F}};

	CastHit< float > hit;

	ASSERT_TRUE(castSphere(sphere, Vec3{0.0F, -10.0F, 0.0F}, slope, hit));
	/* Touching when the centre is one radius from the plane: height above the plane along Y = radius / cos 30°. */
	const float travel = 3.0F - (0.5F / std::cos(angle));

	EXPECT_NEAR(hit.fraction(), travel / 10.0F, Tolerance);
	/* The triangle's winding normal is −up here: the normal must point back towards the sphere, i.e. up. */
	expectVector(hit.normal(), up);
}

TEST(MathSpace3DCasts, sphereAgainstSphereAndCapsule)
{
	CastHit< float > hit;

	ASSERT_TRUE(castSphere(Sphere< float >{0.5F, Vec3{0.0F, 0.0F, 0.0F}}, Vec3{10.0F, 0.0F, 0.0F}, Sphere< float >{0.5F, Vec3{5.0F, 0.0F, 0.0F}}, hit));
	EXPECT_NEAR(hit.fraction(), 0.4F, Tolerance);
	expectVector(hit.point(), {4.5F, 0.0F, 0.0F});
	expectVector(hit.normal(), {-1.0F, 0.0F, 0.0F});

	ASSERT_TRUE(castSphere(Sphere< float >{0.5F, Vec3{0.0F, 0.0F, 0.0F}}, Vec3{10.0F, 0.0F, 0.0F}, Capsule< float >{Vec3{5.0F, -1.0F, 0.0F}, Vec3{5.0F, 1.0F, 0.0F}, 0.5F}, hit));
	EXPECT_NEAR(hit.fraction(), 0.4F, Tolerance);
	expectVector(hit.normal(), {-1.0F, 0.0F, 0.0F});
}

TEST(MathSpace3DCasts, capsuleAgainstCapsule)
{
	/* Two standing capsules, one moving at the other. */
	CastHit< float > hit;

	ASSERT_TRUE(castCapsule(Capsule< float >{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, 0.3F}, Vec3{0.0F, 0.0F, -4.0F}, Capsule< float >{Vec3{0.0F, 0.5F, -3.0F}, Vec3{0.0F, 2.0F, -3.0F}, 0.3F}, hit));
	EXPECT_NEAR(hit.fraction(), (3.0F - 0.6F) / 4.0F, Tolerance);
	expectVector(hit.normal(), {0.0F, 0.0F, 1.0F});
}

TEST(MathSpace3DCasts, degenerateTriangleIsNeverHit)
{
	const Triangle< float > collinear{Vec3{-1.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}, Vec3{1.0F, 0.0F, 0.0F}};

	CastHit< float > hit;

	EXPECT_FALSE(castSphere(Sphere< float >{0.5F, Vec3{0.0F, 3.0F, 0.0F}}, Vec3{0.0F, -10.0F, 0.0F}, collinear, hit));
}

TEST(MathSpace3DCasts, randomSphereCastsAreConservativeAndExactAgainstBoxes)
{
	/* For every cast: no contact anywhere before the reported fraction, and contact AT it (within 1 mm); a reported
	 * miss means no contact on the whole motion. Checked by sampling the motion against the exact point-box distance. */
	Draw draw{0x5CA7U};
	size_t hits = 0;

	for ( int trial = 0; trial < 1000; ++trial )
	{
		const auto box = OrientedBox< float >{draw.vector(-1.0F, 1.0F), {
			Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}
		}, Vec3{draw.uniform(0.2F, 1.0F), draw.uniform(0.2F, 1.0F), draw.uniform(0.2F, 1.0F)}};
		const Sphere< float > sphere{draw.uniform(0.1F, 0.5F), draw.vector(-4.0F, 4.0F)};
		const Vec3 toward = (box.center() - sphere.position()) * draw.uniform(0.5F, 2.0F);
		const Vec3 motion = toward + draw.vector(-1.0F, 1.0F);

		const auto gapAt = [&] (float fraction) {
			const Vec3 center = sphere.position() + (motion * fraction);
			Vec3 clamped = box.center();

			for ( size_t index = 0; index < 3; ++index )
			{
				const float local = Vec3::dotProduct(center - box.center(), box.axis(index));

				clamped += box.axis(index) * std::clamp(local, -box.halfExtent(index), box.halfExtent(index));
			}

			return (center - clamped).length() - sphere.radius();
		};

		if ( gapAt(0.0F) <= 0.0F )
		{
			continue;
		}

		CastHit< float > hit;
		const bool contact = castSphere(sphere, motion, box, hit);
		const float stop = contact ? hit.fraction() : 1.0F;

		for ( int step = 0; step < 400; ++step )
		{
			const float fraction = stop * (static_cast< float >(step) / 400.0F);

			EXPECT_GT(gapAt(fraction), -1.0e-4F) << "trial " << trial << " fraction " << fraction;
		}

		if ( contact )
		{
			++hits;

			EXPECT_LT(std::abs(gapAt(hit.fraction())), 1.0e-3F) << "trial " << trial;
			EXPECT_NEAR(hit.normal().length(), 1.0F, 1.0e-3F);
		}
	}

	EXPECT_GT(hits, 300U);
}

TEST(MathSpace3DCasts, randomCapsuleCastsAreConservativeAndExactAgainstTriangles)
{
	Draw draw{0x5CA8U};
	size_t hits = 0;

	for ( int trial = 0; trial < 1000; ++trial )
	{
		const Triangle< float > triangle{draw.vector(-1.0F, 1.0F), draw.vector(-1.0F, 1.0F), draw.vector(-1.0F, 1.0F)};
		Vec3 faceNormal;

		if ( !TriangleDetail::unitNormal(triangle, faceNormal) )
		{
			continue;
		}

		const Vec3 start = draw.vector(-3.0F, 3.0F);
		const Vec3 end = start + (draw.vector(-1.0F, 1.0F) * 0.7F);
		const Capsule< float > capsule{start, end, draw.uniform(0.1F, 0.5F)};
		const Vec3 aim = (triangle.pointA() + triangle.pointB() + triangle.pointC()) * (1.0F / 3.0F);
		const Vec3 toward = (aim - ((start + end) * 0.5F)) * draw.uniform(0.5F, 2.0F);
		const Vec3 motion = toward + draw.vector(-0.5F, 0.5F);

		const auto gapAt = [&] (float fraction) {
			const Vec3 offset = motion * fraction;
			const auto closest = CapsuleTriangleDetail::closestOfSegmentAndTriangle(start + offset, end + offset, triangle, faceNormal);

			return std::sqrt(closest.distanceSquared) - capsule.radius();
		};

		if ( gapAt(0.0F) <= 0.0F )
		{
			continue;
		}

		CastHit< float > hit;
		const bool contact = castCapsule(capsule, motion, triangle, hit);
		const float stop = contact ? hit.fraction() : 1.0F;

		for ( int step = 0; step < 400; ++step )
		{
			const float fraction = stop * (static_cast< float >(step) / 400.0F);

			EXPECT_GT(gapAt(fraction), -1.0e-4F) << "trial " << trial << " fraction " << fraction;
		}

		if ( contact )
		{
			++hits;

			EXPECT_LT(std::abs(gapAt(hit.fraction())), 1.0e-3F) << "trial " << trial;
		}
	}

	EXPECT_GT(hits, 300U);
}
