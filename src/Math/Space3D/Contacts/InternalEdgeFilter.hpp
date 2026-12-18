/*
 * src/Math/Space3D/Contacts/InternalEdgeFilter.hpp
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
#include <type_traits>

/* Local inclusions for usages. */
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"
#include "ContactManifold.hpp"
#include "InternalEdge.hpp"
#include "SphereTriangle.hpp"

/*
 * The contacts of ONE ROUND body with the triangles of ONE surface, judged TOGETHER (two passes).
 * The rule of "InternalEdge.hpp" judges a triangle alone: a normal the surface does not carry becomes the face normal,
 * but the contact keeps its POINT, on the edge. For a body that touches the surface by the face of the triangle beside
 * — a ball rolling on a flat ground, 14 cm from the next cell — that second contact is a duplicate placed AHEAD of the
 * true one: a solver reads the body's spin there as an approach speed and kicks it (measured: +0.5 m/s at every cell
 * side for a ball rolling at 5 m/s). What the body touches by a face needs no contact on that face's edges.
 * First pass, as the triangles are met: a FACE contact (its normal is the face normal) is taken at once and COVERS the
 * three vertices of its triangle; any other contact is judged by the rule above, then kept aside. Second pass, once
 * every triangle was met: the contacts kept aside are taken from the deepest to the shallowest; one whose points all
 * lie on covered features (a corner whose vertex is covered, an edge whose two ends are) is dropped; each one, dropped
 * or not, covers its triangle in turn (two triangles answering the same edge contact give one). The ones that remain
 * come out in the order they were met.
 * The covering spreads: a contact dropped on the edge of a face contact's triangle covers its own triangle, and so the
 * one a third triangle answers further away, on an edge that only touches the first by a corner (the fan around a
 * vertex a ball rolls by). At least one contact always remains: the deepest of those kept aside is only dropped under
 * a face contact, and a contact no face contact covers is kept (a body on a ridge, on a tip, on the line between two
 * triangles that answer no face contact).
 * FOR A ROUND BODY ONLY — a sphere, a capsule: it touches a surface where its centre or its axis projects, and its
 * generators answer a face contact for every triangle that really carries it. A POLYHEDRON does not: a box over a flat
 * mesh gets, from a triangle it overlaps by a corner, a single point on that triangle's edge with a leaning normal (the
 * axis of least overlap of the pair alone), and that point is a real support no other triangle repeats. Covering by
 * vertices drops it (measured: a 1 m box landing on four triangles of a 1 m grid lost two supports out of its seven
 * manifolds, and tumbled further). A polyhedron's manifolds are judged triangle by triangle, by "InternalEdge.hpp".
 * References, ideas only: P. Terdiman, "Contact generation for meshes" (v1.2, undated,
 * codercorner.com/MeshContacts.pdf: this algorithm, shown on a sphere — the face contacts at once, the delayed ones
 * sorted, every triangle voiding its features along the way, vertex positions where meshes share no index);
 * J. Rouwé, Jolt Physics, "InternalEdgeRemovingCollector.h" (MIT; the same for a convex shape: a normal within 1° of
 * the triangle's is a face contact, the delayed hits go deepest first, a dropped hit still voids its triangle);
 * NVIDIA PhysX, "GuPCMContactSphereMesh.cpp" (public source; the sphere's edge and vertex contacts are delayed, then
 * kept only on a feature no earlier contact used); Epic Games, Chaos `FContactTriangleCollector` (public API
 * reference: the edge contacts pruned with the edges of the face contacts, the vertex contacts with the vertices of
 * the face and edge contacts). No third-party code.
 */

namespace EmEn::Base::Math::Space3D::InternalEdge
{
	/**
	 * @brief Judges together the contact manifolds of one ROUND body (a sphere, a capsule) with the triangles of one
	 * surface.
	 * @note Use: add() for each triangle met, taking at once the manifolds it answers true for; then flush(), which
	 * hands out the others that remain. A flushed filter is empty and serves the next surface.
	 * @warning Not for a polyhedron's manifolds: their points are real supports, each one where the body is, and the
	 * covering by vertices drops the ones only one triangle reports (the file's note). Judge those triangle by
	 * triangle with correctInternalEdgeNormal().
	 * @note Bounded: when `deferred_capacity` contacts are already kept aside, a further one is judged alone (the rule
	 * of correctInternalEdgeNormal(), taken at once); when `covered_capacity` vertices are covered, a further one is not
	 * recorded (fewer contacts are dropped). Never a contact lost.
	 * @tparam precision_t The floating point type.
	 * @tparam payload_t What a caller attaches to a manifold and gets back with it (a key, an index).
	 * @tparam deferred_capacity The most contacts kept aside. Default 16.
	 * @tparam covered_capacity The most vertices covered. Default 96.
	 */
	template< typename precision_t, typename payload_t, size_t deferred_capacity = 16, size_t covered_capacity = 96 >
	requires (std::is_floating_point_v< precision_t > && std::is_trivially_copyable_v< payload_t > && deferred_capacity > 0 && covered_capacity >= 3)
	class Filter final
	{
		public:

			/** @brief The most contacts kept aside for the second pass. */
			static constexpr size_t DeferredCapacity{deferred_capacity};

			/** @brief The most vertices covered. */
			static constexpr size_t CoveredCapacity{covered_capacity};

			/**
			 * @brief Constructs an empty filter.
			 * @param tolerances A reference to the tolerances (copied): how a contact is matched to a feature, a vertex
			 * to a covered one (within Tolerances::featureDistance), a normal to the surface.
			 */
			explicit
			constexpr
			Filter (const Tolerances< precision_t > & tolerances) noexcept
				: m_tolerances{tolerances}
			{

			}

			/**
			 * @brief Judges the manifold of the body with one triangle of the surface.
			 * @note The manifold is A (the body) ↔ B (the triangle), its normal from A to B, each point halfway between
			 * the two surfaces — what a pair generator answers for this triangle alone.
			 * @param triangle A reference to the triangle, in the manifold's space.
			 * @param faceNormal A reference to its unit front normal in that space.
			 * @param surroundings A reference to what surrounds the triangle, in that space (read now, not kept).
			 * @param manifold A reference to the manifold. Answered true, it is final (its normal may have been replaced
			 * by the rule of correctInternalEdgeNormal()). Answered false, it was copied aside and must not be taken.
			 * @param payload A reference to what comes back with the manifold from flush().
			 * @return bool True when the manifold is to be taken now; false when it is empty or kept for flush().
			 */
			template< typename surroundings_t >
			requires (TriangleSurroundings< surroundings_t, precision_t >)
			[[nodiscard]]
			bool
			add (const Triangle< precision_t > & triangle, const Vector< 3, precision_t > & faceNormal, const surroundings_t & surroundings, ContactManifold< precision_t > & manifold, const payload_t & payload) noexcept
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

				/* A face contact: nothing to judge, and no other contact is needed on this triangle's edges. */
				if ( Vec3::dotProduct(previous, target) >= AlignedCosine< precision_t > )
				{
					this->cover(triangle);

					return true;
				}

				/* No room left: this triangle is judged alone. */
				if ( m_deferred.full() )
				{
					static_cast< void >(correctInternalEdgeNormal(triangle, faceNormal, surroundings, m_tolerances, manifold));

					return true;
				}

				Deferred deferred;
				deferred.triangle = triangle;
				deferred.payload = payload;
				deferred.depth = manifold.maximumDepth();

				/* Where each point lies on the triangle, read from the manifold as the generator gave it: half a depth
				 * back from the halfway point, against its normal. One feature per point: a manifold holds no more
				 * points than the features have room for. */
				for ( const auto & point : manifold.points() )
				{
					deferred.features.push_back(featureAt(triangle, point.position() - (previous * (point.depth() * Half)), m_tolerances.featureDistance));
				}

				/* The surroundings are only readable now: the normal this contact would carry is settled here. */
				static_cast< void >(correctInternalEdgeNormal(triangle, faceNormal, surroundings, m_tolerances, manifold));

				deferred.manifold = manifold;

				m_deferred.push_back(deferred);

				return false;
			}

			/**
			 * @brief Ends the surface: hands out, in the order they were met, the contacts kept aside that no other
			 * contact covers, then empties the filter.
			 * @param sink A reference to a callable taking (const ContactManifold< precision_t > &, const payload_t &);
			 * called once per contact that remains.
			 */
			template< typename sink_t >
			requires (std::invocable< const sink_t &, const ContactManifold< precision_t > &, const payload_t & >)
			void
			flush (const sink_t & sink) noexcept
			{
				/* One contact judged per turn: the deepest of those not judged yet; of two as deep, the first met (a
				 * strict comparison keeps the earlier one, and stays sound whatever the depths hold). */
				for ( size_t turn = 0; turn < m_deferred.size(); ++turn )
				{
					Deferred * deepest = nullptr;

					for ( auto & deferred : m_deferred )
					{
						if ( !deferred.judged && (deepest == nullptr || deferred.depth > deepest->depth) )
						{
							deepest = &deferred;
						}
					}

					/* Never: each turn judges one, and there are as many turns as contacts. */
					if ( deepest == nullptr )
					{
						break;
					}

					deepest->kept = !this->liesOnCoveredFeatures(*deepest);
					deepest->judged = true;

					/* Dropped or not, it covers its triangle (the file's note: the covering spreads). */
					this->cover(deepest->triangle);
				}

				for ( const auto & deferred : m_deferred )
				{
					if ( deferred.kept )
					{
						sink(deferred.manifold, deferred.payload);
					}
				}

				this->clear();
			}

			/**
			 * @brief Returns the number of contacts kept aside, waiting for flush().
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			pending () const noexcept
			{
				return m_deferred.size();
			}

			/**
			 * @brief Returns the number of vertices covered so far.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			coveredCount () const noexcept
			{
				return m_covered.size();
			}

			/**
			 * @brief Forgets everything: the contacts kept aside are dropped unseen.
			 */
			void
			clear () noexcept
			{
				m_deferred.clear();
				m_covered.clear();
			}

		private:

			/** @brief A contact kept aside for the second pass. */
			struct Deferred final
			{
				Triangle< precision_t > triangle;
				/* As it would be taken: the normal already judged. */
				ContactManifold< precision_t > manifold;
				payload_t payload{};
				/* The deepest point of the manifold as the generator gave it. */
				precision_t depth{0};
				/* The feature of the triangle each point lies on, one per point of the manifold. */
				StaticVector< TriangleDetail::Region, ContactManifold< precision_t >::MaxPoints > features;
				/* Set by flush(): its turn came. */
				bool judged{false};
				/* Set by flush(): it is handed out. */
				bool kept{false};
			};

			/**
			 * @brief Returns whether a vertex is covered (within the feature distance of a covered one).
			 */
			[[nodiscard]]
			bool
			isCovered (const Vector< 3, precision_t > & vertex) const noexcept
			{
				const precision_t reach = m_tolerances.featureDistance * m_tolerances.featureDistance;

				return std::ranges::any_of(m_covered, [&vertex, reach] (const Vector< 3, precision_t > & covered) {
					return (covered - vertex).lengthSquared() <= reach;
				});
			}

			/**
			 * @brief Covers the three vertices of a triangle (as far as there is room).
			 */
			void
			cover (const Triangle< precision_t > & triangle) noexcept
			{
				for ( const auto & vertex : triangle.points() )
				{
					if ( !m_covered.full() && !this->isCovered(vertex) )
					{
						m_covered.push_back(vertex);
					}
				}
			}

			/**
			 * @brief Returns whether a feature of a triangle is covered: a corner by its vertex, an edge by its two
			 * ends, the face never.
			 */
			[[nodiscard]]
			bool
			isFeatureCovered (const Triangle< precision_t > & triangle, TriangleDetail::Region feature) const noexcept
			{
				using TriangleDetail::Region;

				switch ( feature )
				{
					case Region::VertexA :
						return this->isCovered(triangle.pointA());

					case Region::VertexB :
						return this->isCovered(triangle.pointB());

					case Region::VertexC :
						return this->isCovered(triangle.pointC());

					case Region::EdgeAB :
						return this->isCovered(triangle.pointA()) && this->isCovered(triangle.pointB());

					case Region::EdgeAC :
						return this->isCovered(triangle.pointA()) && this->isCovered(triangle.pointC());

					case Region::EdgeBC :
						return this->isCovered(triangle.pointB()) && this->isCovered(triangle.pointC());

					case Region::Face :
						return false;
				}

				return false;
			}

			/**
			 * @brief Returns whether EVERY point of a contact kept aside lies on a covered feature.
			 */
			[[nodiscard]]
			bool
			liesOnCoveredFeatures (const Deferred & deferred) const noexcept
			{
				if ( deferred.features.empty() )
				{
					return false;
				}

				return std::ranges::all_of(deferred.features, [this, &deferred] (TriangleDetail::Region feature) {
					return this->isFeatureCovered(deferred.triangle, feature);
				});
			}

			StaticVector< Deferred, deferred_capacity > m_deferred;
			StaticVector< Vector< 3, precision_t >, covered_capacity > m_covered;
			Tolerances< precision_t > m_tolerances;
	};
}
