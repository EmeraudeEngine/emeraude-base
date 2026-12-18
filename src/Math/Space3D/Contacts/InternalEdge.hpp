/*
 * src/Math/Space3D/Contacts/InternalEdge.hpp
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
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"
#include "ContactManifold.hpp"
#include "SphereTriangle.hpp"

/*
 * The normal a contact with ONE triangle of a surface may carry (a ground grid, a triangle mesh).
 * A body is met triangle by triangle, and each triangle answers as if it stood alone: the closest feature of the
 * triangle AHEAD of a sliding body is its near edge, and the normal it gives leans back against the motion — a "ghost"
 * contact that kicks the body on a flat surface. Yet on a real convex edge the same kind of normal is the true one.
 * The rule (the polar cone of the surface at the contact point): a normal is SUPPORTED when no direction of the surface
 * leaving that point has a component along it — on an edge, the edge itself and the two triangles that share it; on a
 * corner, every edge of the fan around it. On a convex edge this is the cone between the normals of its two faces; on
 * a flat or concave one, nothing but the face normal is left. A normal that is not supported is replaced by the
 * triangle's face normal and the depths are projected on it.
 * The contact point is taken ON the triangle (half a depth back from a manifold's point, which lies halfway between
 * the two surfaces) and matched to an edge or a corner within a distance: the halfway point itself projects into the
 * face as soon as the normal leans.
 * An INACTIVE edge (flat within a threshold, or concave — isSharedEdgeActive()) answers the face normal without the
 * triangle across being read.
 * References, ideas only: J. Rouwé, Jolt Physics, "ActiveEdges.h" (MIT; `IsEdgeActive()`, and `FixNormal()`, which
 * finds the edge from the collision point on the triangle and answers the triangle normal on an inactive one);
 * P. Terdiman, "Contact generation for meshes" (v1.2, undated, codercorner.com/MeshContacts.pdf; the invalid contacts
 * of internal edges); Epic Games, Chaos `FMeshContactGeneratorSettings` (public API reference: an edge or vertex
 * contact is corrected to a valid normal, or rejected beyond `EdgeNormalDotRejectTolerance`). No third-party code.
 */

namespace EmEn::Base::Math::Space3D
{
	namespace InternalEdge
	{
		/** @brief The most vertices a fan holds; a corner joined to more is not judged (its contact takes the face normal). */
		inline constexpr size_t MaxFanVertices{32};

		/** @brief The vertices joined to a corner of a triangle by an edge of the surface. */
		template< typename precision_t >
		using Fan = StaticVector< Vector< 3, precision_t >, MaxFanVertices >;

		/**
		 * @brief How strictly a contact is matched to a feature and its normal to the surface.
		 * @tparam precision_t The floating point type.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		struct Tolerances final
		{
			/** @brief A contact point within this distance of an edge or a corner lies on it (the triangles' unit). */
			precision_t featureDistance{0};
			/** @brief A normal may lean this much (the sine of the angle) along a direction of the surface and still be
			 * supported. */
			precision_t leaning{0};
		};

		/** @brief Within this cosine a normal already is the face normal. */
		template< typename precision_t >
		inline constexpr auto AlignedCosine = static_cast< precision_t >(1) - static_cast< precision_t >(1.0e-6);

		/**
		 * @brief Returns a corner of a triangle.
		 * @pre index < 3.
		 * @param triangle A reference to the triangle.
		 * @param index 0 for A, 1 for B, 2 for C.
		 * @return const Vector< 3, precision_t > &
		 */
		template< typename precision_t >
		[[nodiscard]]
		const Vector< 3, precision_t > &
		cornerOf (const Triangle< precision_t > & triangle, uint32_t index) noexcept
		{
			switch ( index )
			{
				case 0U :
					return triangle.pointA();

				case 1U :
					return triangle.pointB();

				default :
					return triangle.pointC();
			}
		}

		/**
		 * @brief Two triangles at the edge they share: what isSharedEdgeActive() reads.
		 * @note Four vectors of one type: they are given by name (designated initializers), never by position.
		 * @tparam precision_t The floating point type.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		struct SharedEdge final
		{
			/** @brief The unit winding normal of the first triangle. */
			Vector< 3, precision_t > normal;
			/** @brief The unit winding normal of the triangle across. */
			Vector< 3, precision_t > normalAcross;
			/** @brief A point of the shared edge. */
			Vector< 3, precision_t > onEdge;
			/** @brief The corner of the triangle across that is not on the edge. */
			Vector< 3, precision_t > apexAcross;
		};

		/**
		 * @brief A unit normal at a point of a triangle: what isNormalSupported() judges.
		 * @note Two vectors of one type: they are given by name (designated initializers), never by position.
		 * @tparam precision_t The floating point type.
		 */
		template< typename precision_t >
		requires (std::is_floating_point_v< precision_t >)
		struct NormalAtPoint final
		{
			/** @brief The contact point ON the triangle. */
			Vector< 3, precision_t > point;
			/** @brief The unit normal, pointing away from the surface (towards the body). */
			Vector< 3, precision_t > outward;
		};

		/**
		 * @brief Returns whether the edge two triangles share is ACTIVE: convex beyond a threshold, or a knife edge
		 * (two faces back to back). A flat or a concave edge is inactive.
		 * @param edge A reference to the two triangles at that edge.
		 * @param activeEdgeCosine The cosine of the angle under which a convex edge is flat.
		 * @return bool
		 */
		template< typename precision_t >
		[[nodiscard]]
		bool
		isSharedEdgeActive (const SharedEdge< precision_t > & edge, precision_t activeEdgeCosine) noexcept
		{
			/* Opposite normals within this make a knife edge: active. */
			constexpr auto KnifeCosine = static_cast< precision_t >(-0.999);
			/* A vertex this far above a plane makes the edge concave (in the triangles' unit, after a unit normal). */
			constexpr auto ConcaveDistance = static_cast< precision_t >(1.0e-6);

			const auto cosine = Vector< 3, precision_t >::dotProduct(edge.normal, edge.normalAcross);

			if ( cosine >= activeEdgeCosine )
			{
				return false;
			}

			if ( cosine <= KnifeCosine )
			{
				return true;
			}

			/* Concave: the far vertex of the other triangle stands in front of this one's plane. */
			return Vector< 3, precision_t >::dotProduct(edge.normal, edge.apexAcross - edge.onEdge) <= ConcaveDistance;
		}

		/**
		 * @brief Returns the feature of a triangle a point lies on: a corner or an edge within a distance, else the face.
		 * @note Unlike TriangleDetail::closestPointOnTriangle(), which answers the exact Voronoi region, a point that
		 * sits ON an edge up to the rounding of its coordinates is matched to that edge. A degenerate triangle answers
		 * the face.
		 * @param triangle A reference to the triangle.
		 * @param point A reference to the point, on the triangle's plane (or next to it: it is projected).
		 * @param distance The matching distance. @pre distance >= 0.
		 * @return TriangleDetail::Region
		 */
		template< typename precision_t >
		[[nodiscard]]
		TriangleDetail::Region
		featureAt (const Triangle< precision_t > & triangle, const Vector< 3, precision_t > & point, precision_t distance) noexcept
		{
			using Vec3 = Vector< 3, precision_t >;
			using TriangleDetail::Region;

			const Vec3 & a = triangle.pointA();
			const Vec3 & b = triangle.pointB();
			const Vec3 & c = triangle.pointC();
			const precision_t reach = distance * distance;
			const Vec3 fromA = point - a;

			if ( fromA.lengthSquared() <= reach )
			{
				return Region::VertexA;
			}

			if ( (point - b).lengthSquared() <= reach )
			{
				return Region::VertexB;
			}

			if ( (point - c).lengthSquared() <= reach )
			{
				return Region::VertexC;
			}

			const Vec3 ab = b - a;
			const Vec3 ac = c - a;
			const precision_t abSquared = Vec3::dotProduct(ab, ab);
			const precision_t acSquared = Vec3::dotProduct(ac, ac);
			const precision_t abDotAc = Vec3::dotProduct(ab, ac);
			/* Four times the squared area (Lagrange's identity). */
			const precision_t area = (abSquared * acSquared) - (abDotAc * abDotAc);

			if ( !(area > 0) )
			{
				return Region::Face;
			}

			/* The barycentric weights of the point, each times `area` (Ericson, "Real-Time Collision Detection", § 3.4). */
			const precision_t alongAB = Vec3::dotProduct(fromA, ab);
			const precision_t alongAC = Vec3::dotProduct(fromA, ac);
			const precision_t weightB = (acSquared * alongAB) - (abDotAc * alongAC);
			const precision_t weightC = (abSquared * alongAC) - (abDotAc * alongAB);
			const precision_t weightA = area - weightB - weightC;

			/* The squared distance to an edge's line, on the triangle's side of it: (weight / area × the height over that
			 * edge)², the height being √area / the edge's length. Zero on the other side of the line. */
			const auto distanceSquared = [area] (precision_t weight, precision_t edgeSquared) {
				return weight <= 0 ? static_cast< precision_t >(0) : (weight * weight) / (area * edgeSquared);
			};

			const precision_t toAB = distanceSquared(weightC, abSquared);
			const precision_t toBC = distanceSquared(weightA, (c - b).lengthSquared());
			const precision_t toCA = distanceSquared(weightB, acSquared);

			Region nearest = Region::EdgeAB;
			precision_t smallest = toAB;

			if ( toBC < smallest )
			{
				nearest = Region::EdgeBC;
				smallest = toBC;
			}

			if ( toCA < smallest )
			{
				nearest = Region::EdgeAC;
				smallest = toCA;
			}

			return smallest <= reach ? nearest : Region::Face;
		}

		/**
		 * @brief Returns whether a unit vector leans along a direction by more than a tolerance.
		 * @param outward A reference to the unit vector.
		 * @param direction A reference to the direction, of any length; a null one leans nowhere.
		 * @param leaning The sine tolerated.
		 * @return bool
		 */
		template< typename precision_t >
		[[nodiscard]]
		bool
		leansAlong (const Vector< 3, precision_t > & outward, const Vector< 3, precision_t > & direction, precision_t leaning) noexcept
		{
			const precision_t along = Vector< 3, precision_t >::dotProduct(outward, direction);

			/* along > leaning × |direction|, without the square root. */
			return along > 0 && (along * along) > (leaning * leaning) * direction.lengthSquared();
		}
	}

	/**
	 * @brief What surrounds ONE triangle of a surface, for the judgement of a contact normal on its edges and corners.
	 * @note The edges are numbered by their start: 0 for A → B, 1 for B → C, 2 for C → A; the corners 0 for A, 1 for B,
	 * 2 for C. Everything is given in the space of the triangle handed with it.
	 * - `isEdgeActive(edge)`: whether that edge is active (InternalEdge::isSharedEdgeActive(); a border is active).
	 * - `apexAcross(edge, apex)`: writes the far corner of the triangle sharing that edge; false when none (a border).
	 * - `fanAround(corner, fan)`: writes EVERY vertex joined to that corner by an edge of the surface (the two other
	 *   corners of this triangle included); false when it cannot give them all — the corner is then not judged.
	 */
	template< typename surroundings_t, typename precision_t >
	concept TriangleSurroundings = std::is_floating_point_v< precision_t > && requires (const surroundings_t & surroundings, uint32_t index, Vector< 3, precision_t > & apex, InternalEdge::Fan< precision_t > & fan)
	{
		{ surroundings.isEdgeActive(index) } noexcept -> std::convertible_to< bool >;
		{ surroundings.apexAcross(index, apex) } noexcept -> std::convertible_to< bool >;
		{ surroundings.fanAround(index, fan) } noexcept -> std::convertible_to< bool >;
	};

	namespace InternalEdge
	{
		/**
		 * @brief Returns whether a normal is supported on an edge of a triangle: the edge is active, the normal does not
		 * lean along it, nor into this triangle, nor into the one across.
		 * @pre edge < 3; `outward` is a unit vector.
		 */
		template< typename precision_t, typename surroundings_t >
		requires (TriangleSurroundings< surroundings_t, precision_t >)
		[[nodiscard]]
		bool
		isSupportedOnEdge (const Triangle< precision_t > & triangle, const surroundings_t & surroundings, uint32_t edge, const Vector< 3, precision_t > & outward, precision_t leaning) noexcept
		{
			using Vec3 = Vector< 3, precision_t >;

			if ( !surroundings.isEdgeActive(edge) )
			{
				return false;
			}

			const Vec3 & start = cornerOf(triangle, edge);
			const Vec3 along = cornerOf(triangle, (edge + 1U) % 3U) - start;
			const precision_t alongSquared = along.lengthSquared();

			if ( !(alongSquared > 0) )
			{
				return false;
			}

			if ( leansAlong(outward, along, leaning) || leansAlong(outward, -along, leaning) )
			{
				return false;
			}

			/* The direction of a triangle leaving the edge: towards its far corner, the part along the edge removed. */
			const auto leansInto = [&] (const Vec3 & apex) {
				const Vec3 toApex = apex - start;

				return leansAlong(outward, toApex - (along * (Vec3::dotProduct(toApex, along) / alongSquared)), leaning);
			};

			if ( leansInto(cornerOf(triangle, (edge + 2U) % 3U)) )
			{
				return false;
			}

			Vec3 apex;

			return !surroundings.apexAcross(edge, apex) || !leansInto(apex);
		}

		/**
		 * @brief Returns whether a normal is supported on a corner of a triangle: one of the two edges of the triangle
		 * that meet there is active, and the normal leans along no edge of the fan around it.
		 * @pre corner < 3; `outward` is a unit vector.
		 */
		template< typename precision_t, typename surroundings_t >
		requires (TriangleSurroundings< surroundings_t, precision_t >)
		[[nodiscard]]
		bool
		isSupportedOnCorner (const Triangle< precision_t > & triangle, const surroundings_t & surroundings, uint32_t corner, const Vector< 3, precision_t > & outward, precision_t leaning) noexcept
		{
			/* The edge that leaves the corner, and the one that arrives at it. */
			if ( !surroundings.isEdgeActive(corner) && !surroundings.isEdgeActive((corner + 2U) % 3U) )
			{
				return false;
			}

			Fan< precision_t > fan;

			if ( !surroundings.fanAround(corner, fan) )
			{
				return false;
			}

			const auto & vertex = cornerOf(triangle, corner);

			return std::ranges::none_of(fan, [&] (const Vector< 3, precision_t > & joined) {
				return leansAlong(outward, joined - vertex, leaning);
			});
		}

		/**
		 * @brief Returns whether a contact normal is the surface's own at a point of a triangle.
		 * @note Never on the face: there, only the face normal is (the callers test it first).
		 * @param triangle A reference to the triangle.
		 * @param surroundings A reference to what surrounds it, in the same space.
		 * @param candidate A reference to the normal and to the contact point ON the triangle it is judged at.
		 * @param tolerances A reference to the tolerances.
		 * @return bool
		 */
		template< typename precision_t, typename surroundings_t >
		requires (TriangleSurroundings< surroundings_t, precision_t >)
		[[nodiscard]]
		bool
		isNormalSupported (const Triangle< precision_t > & triangle, const surroundings_t & surroundings, const NormalAtPoint< precision_t > & candidate, const Tolerances< precision_t > & tolerances) noexcept
		{
			using TriangleDetail::Region;

			switch ( featureAt(triangle, candidate.point, tolerances.featureDistance) )
			{
				case Region::EdgeAB :
					return isSupportedOnEdge(triangle, surroundings, 0U, candidate.outward, tolerances.leaning);

				case Region::EdgeBC :
					return isSupportedOnEdge(triangle, surroundings, 1U, candidate.outward, tolerances.leaning);

				case Region::EdgeAC :
					return isSupportedOnEdge(triangle, surroundings, 2U, candidate.outward, tolerances.leaning);

				case Region::VertexA :
					return isSupportedOnCorner(triangle, surroundings, 0U, candidate.outward, tolerances.leaning);

				case Region::VertexB :
					return isSupportedOnCorner(triangle, surroundings, 1U, candidate.outward, tolerances.leaning);

				case Region::VertexC :
					return isSupportedOnCorner(triangle, surroundings, 2U, candidate.outward, tolerances.leaning);

				case Region::Face :
					return false;
			}

			return false;
		}
	}

	/**
	 * @brief Gives a contact manifold with ONE triangle of a surface the triangle's face normal, unless its own normal
	 * is the surface's at one of its points (InternalEdge::isNormalSupported()).
	 * @note The manifold is A (a body) ↔ B (the triangle), its normal from A to B, each point halfway between the two
	 * surfaces. When the normal is replaced, it becomes the face normal on the body's side and each depth is projected
	 * on it (never increased).
	 * @param triangle A reference to the triangle, in the manifold's space.
	 * @param faceNormal A reference to its unit front normal in that space.
	 * @param surroundings A reference to what surrounds the triangle, in that space.
	 * @param tolerances A reference to the tolerances.
	 * @param manifold A reference to the manifold.
	 * @return bool True when the normal was replaced.
	 */
	template< typename precision_t, typename surroundings_t >
	requires (TriangleSurroundings< surroundings_t, precision_t >)
	bool
	correctInternalEdgeNormal (const Triangle< precision_t > & triangle, const Vector< 3, precision_t > & faceNormal, const surroundings_t & surroundings, const InternalEdge::Tolerances< precision_t > & tolerances, ContactManifold< precision_t > & manifold) noexcept
	{
		using Vec3 = Vector< 3, precision_t >;

		constexpr auto Half = static_cast< precision_t >(0.5);

		if ( manifold.empty() )
		{
			return false;
		}

		const Vec3 previous = manifold.normal();
		/* From the body to the triangle: against the face normal when the body is in front of it. */
		const Vec3 target = Vec3::dotProduct(previous, faceNormal) <= 0 ? -faceNormal : faceNormal;
		const precision_t cosine = Vec3::dotProduct(previous, target);

		if ( cosine >= InternalEdge::AlignedCosine< precision_t > )
		{
			return false;
		}

		const Vec3 outward = -previous;

		for ( const auto & point : manifold.points() )
		{
			/* The triangle's own point: half a depth back from the halfway point, against the normal. */
			if ( InternalEdge::isNormalSupported(triangle, surroundings, {.point = point.position() - (previous * (point.depth() * Half)), .outward = outward}, tolerances) )
			{
				return false;
			}
		}

		const auto points = manifold.points();
		const precision_t projection = std::max(cosine, static_cast< precision_t >(0));

		manifold.clear();
		manifold.setNormal(target);

		for ( const auto & point : points )
		{
			static_cast< void >(manifold.addPoint({point.position(), point.depth() * projection, point.featureId()}));
		}

		return true;
	}

	/**
	 * @brief The same judgement for ONE surface normal at a point of a triangle (the hit of a sweep).
	 * @param triangle A reference to the triangle.
	 * @param faceNormal A reference to its unit front normal.
	 * @param surroundings A reference to what surrounds the triangle, in the same space.
	 * @param tolerances A reference to the tolerances.
	 * @param point A reference to the contact point on the triangle.
	 * @param normal A reference to the unit surface normal (pointing away from the triangle, towards the body).
	 * @return bool True when the normal was replaced by the face normal on its side.
	 */
	template< typename precision_t, typename surroundings_t >
	requires (TriangleSurroundings< surroundings_t, precision_t >)
	bool
	correctInternalEdgeNormal (const Triangle< precision_t > & triangle, const Vector< 3, precision_t > & faceNormal, const surroundings_t & surroundings, const InternalEdge::Tolerances< precision_t > & tolerances, const Vector< 3, precision_t > & point, Vector< 3, precision_t > & normal) noexcept
	{
		using Vec3 = Vector< 3, precision_t >;

		const Vec3 target = Vec3::dotProduct(normal, faceNormal) >= 0 ? faceNormal : -faceNormal;

		if ( Vec3::dotProduct(normal, target) >= InternalEdge::AlignedCosine< precision_t > || InternalEdge::isNormalSupported(triangle, surroundings, {.point = point, .outward = normal}, tolerances) )
		{
			return false;
		}

		normal = target;

		return true;
	}
}
