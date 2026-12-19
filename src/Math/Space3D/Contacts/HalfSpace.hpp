/*
 * src/Math/Space3D/Contacts/HalfSpace.hpp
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

#pragma once

/* STL inclusions. */
#include <algorithm>
#include <cstdint>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/OrientedBox.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"
#include "ContactManifold.hpp"

/*
 * Shape ↔ half-space contact generation. A half-space is a SOLID bounded by a plane: the points p with
 * dot(normal, p) < offset, where `normal` is the plane's unit normal pointing OUT of the solid (into the free side).
 * Unlike a triangle, a half-space has no edge and no back side: a shape whose centre crossed the plane is still pushed
 * back to the free side, along `normal`. Used for the world box of a scene (its six walls).
 * Contact points sit halfway between the shape's deepest point and its projection on the plane (the convention of the
 * other generators); the depth is the penetration. The manifold normal points FROM the shape (A) TO the half-space (B),
 * i.e. -normal. No third-party code.
 */

namespace EmEn::Base::Math::Space3D
{
	namespace HalfSpaceDetail
	{
		/**
		 * @brief The signed distance of a point to the plane, positive on the free side.
		 * @param point A reference to the point.
		 * @param normal A reference to the plane's unit normal (out of the solid).
		 * @param offset The plane's offset (dot(normal, p) on the plane).
		 * @return precision_t
		 */
		template< typename precision_t >
		[[nodiscard]]
		precision_t
		signedDistance (const Vector< 3, precision_t > & point, const Vector< 3, precision_t > & normal, precision_t offset) noexcept
		{
			return Vector< 3, precision_t >::dotProduct(normal, point) - offset;
		}

		/**
		 * @brief Adds the contact of a round end (a sphere centre and radius) with the plane, when they touch.
		 * @param center A reference to the centre.
		 * @param radius The radius, >= 0.
		 * @param normal A reference to the plane's unit normal (out of the solid).
		 * @param offset The plane's offset.
		 * @param featureId The point's feature id.
		 * @param manifold A reference to the manifold the point is added to.
		 * @return bool True when a point was added.
		 */
		template< typename precision_t >
		bool
		addRoundContact (const Vector< 3, precision_t > & center, precision_t radius, const Vector< 3, precision_t > & normal, precision_t offset, uint32_t featureId, ContactManifold< precision_t > & manifold) noexcept
		{
			const precision_t distance = signedDistance(center, normal, offset);

			if ( distance > radius )
			{
				return false;
			}

			/* Halfway between the deepest point (centre - normal × radius) and the centre's projection (centre - normal × distance). */
			const Vector< 3, precision_t > position = center - (normal * ((radius + distance) * static_cast< precision_t >(0.5)));

			return manifold.addPoint({position, radius - distance, featureId});
		}
	}

	/**
	 * @brief Generates the contact manifold of a sphere (A) and a half-space (B): one point.
	 * @note The normal points FROM the sphere TO the half-space (-normal). Feature id 0.
	 * @param sphere A reference to the sphere (A). @pre sphere.isValid().
	 * @param normal A reference to the plane's unit normal, pointing out of the solid. @pre unit length.
	 * @param offset The plane's offset: dot(normal, p) for any point p of the plane.
	 * @param manifold A reference to the manifold, cleared first and filled when they overlap.
	 * @return bool True when they overlap (or touch).
	 */
	template< typename precision_t = float >
	[[nodiscard]]
	bool
	computeHalfSpaceContactManifold (const Sphere< precision_t > & sphere, const Vector< 3, precision_t > & normal, precision_t offset, ContactManifold< precision_t > & manifold) noexcept requires (std::is_floating_point_v< precision_t >)
	{
		manifold.clear();

		if ( !HalfSpaceDetail::addRoundContact(sphere.position(), sphere.radius(), normal, offset, 0U, manifold) )
		{
			return false;
		}

		manifold.setNormal(-normal);

		return true;
	}

	/**
	 * @brief Generates the contact manifold of a capsule (A) and a half-space (B): one point per end that touches.
	 * @note The normal points FROM the capsule TO the half-space (-normal). Feature ids: 0 for the start point's end,
	 * 1 for the end point's. A capsule whose two ends coincide gives one point (id 0).
	 * @param capsule A reference to the capsule (A). @pre capsule.isValid().
	 * @param normal A reference to the plane's unit normal, pointing out of the solid. @pre unit length.
	 * @param offset The plane's offset: dot(normal, p) for any point p of the plane.
	 * @param manifold A reference to the manifold, cleared first and filled when they overlap.
	 * @return bool True when they overlap (or touch).
	 */
	template< typename precision_t = float >
	[[nodiscard]]
	bool
	computeHalfSpaceContactManifold (const Capsule< precision_t > & capsule, const Vector< 3, precision_t > & normal, precision_t offset, ContactManifold< precision_t > & manifold) noexcept requires (std::is_floating_point_v< precision_t >)
	{
		constexpr auto SameEnd = static_cast< precision_t >(1.0e-12);

		manifold.clear();

		const Vector< 3, precision_t > start = capsule.startPoint();
		const Vector< 3, precision_t > end = capsule.endPoint();
		const precision_t radius = capsule.radius();

		static_cast< void >(HalfSpaceDetail::addRoundContact(start, radius, normal, offset, 0U, manifold));

		if ( (end - start).lengthSquared() > SameEnd )
		{
			static_cast< void >(HalfSpaceDetail::addRoundContact(end, radius, normal, offset, 1U, manifold));
		}

		if ( manifold.empty() )
		{
			return false;
		}

		manifold.setNormal(-normal);

		return true;
	}

	/**
	 * @brief Generates the contact manifold of an oriented box (A) and a half-space (B): its corners on or under the
	 * plane, the four deepest at most.
	 * @note The normal points FROM the box TO the half-space (-normal). Feature id: the corner index
	 * (`OrientedBox::corner()`). Between corners of the same depth, the lower index is kept (deterministic).
	 * @param box A reference to the box (A). @pre box.isValid().
	 * @param normal A reference to the plane's unit normal, pointing out of the solid. @pre unit length.
	 * @param offset The plane's offset: dot(normal, p) for any point p of the plane.
	 * @param manifold A reference to the manifold, cleared first and filled when they overlap.
	 * @return bool True when they overlap (or touch).
	 */
	template< typename precision_t = float >
	[[nodiscard]]
	bool
	computeHalfSpaceContactManifold (const OrientedBox< precision_t > & box, const Vector< 3, precision_t > & normal, precision_t offset, ContactManifold< precision_t > & manifold) noexcept requires (std::is_floating_point_v< precision_t >)
	{
		/** A corner on or under the plane: its signed distance (negative = under) and its index. */
		struct Candidate final
		{
			precision_t distance{0};
			uint32_t index{0};
		};

		constexpr uint32_t CornerCount{8};

		manifold.clear();

		StaticVector< Candidate, CornerCount > candidates;

		for ( uint32_t index = 0; index < CornerCount; ++index )
		{
			if ( const precision_t distance = HalfSpaceDetail::signedDistance(box.corner(index), normal, offset); distance <= static_cast< precision_t >(0) )
			{
				/* At most CornerCount pushes into a capacity of CornerCount. */
				candidates.push_back({distance, index});
			}
		}

		/* The deepest first; on a tie the lower index (deterministic). */
		std::ranges::sort(candidates, [] (const Candidate & lhs, const Candidate & rhs) {
			return lhs.distance != rhs.distance ? lhs.distance < rhs.distance : lhs.index < rhs.index;
		});

		for ( const auto & candidate : candidates )
		{
			/* Halfway between the corner and its projection on the plane; a full manifold refuses the fifth and later. */
			const Vector< 3, precision_t > position = box.corner(candidate.index) - (normal * (candidate.distance * static_cast< precision_t >(0.5)));

			if ( !manifold.addPoint({position, -candidate.distance, candidate.index}) )
			{
				break;
			}
		}

		if ( manifold.empty() )
		{
			return false;
		}

		manifold.setNormal(-normal);

		return true;
	}
}
