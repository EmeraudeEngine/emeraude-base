/*
 * src/Math/Space3D/Contacts/ContactManifold.hpp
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
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <initializer_list> // IWYU pragma: keep (a range-for over a braced list uses std::initializer_list, [dcl.init.list])
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Math::Space3D
{
	namespace ContactsDetail
	{
		/**
		 * @brief The base-3 digit of a box region along one axis, used in feature ids: 0 inside the slab [-extent,
		 * extent], 1 under it, 2 above it. Three digits name a face, an edge or a corner of the box.
		 * @param local The coordinate along the box axis, relative to its centre.
		 * @param extent The half extent along that axis.
		 * @return uint32_t
		 */
		template< typename precision_t >
		[[nodiscard]]
		constexpr
		uint32_t
		regionDigit (precision_t local, precision_t extent) noexcept
		{
			if ( local < -extent )
			{
				return 1U;
			}

			if ( local > extent )
			{
				return 2U;
			}

			return 0U;
		}
	}

	/**
	 * @brief One point of a contact manifold.
	 * @tparam precision_t The precision type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class ContactPoint final
	{
		public:

			/**
			 * @brief Constructs an empty contact point.
			 */
			constexpr ContactPoint () noexcept = default;

			/**
			 * @brief Constructs a contact point.
			 * @param position A reference to the world position, halfway between the two surfaces.
			 * @param depth The penetration depth along the manifold normal (positive = penetrating).
			 * @param featureId An identifier of the pair of features that made the point, stable while the same
			 * features stay in contact, so a solver can carry its accumulated impulse from one step to the next.
			 */
			constexpr
			ContactPoint (const Vector< 3, precision_t > & position, precision_t depth, uint32_t featureId) noexcept
				: m_position{position},
				m_depth{depth},
				m_featureId{featureId}
			{

			}

			/**
			 * @brief Returns the world position, halfway between the two surfaces.
			 * @return const Vector< 3, precision_t > &
			 */
			[[nodiscard]]
			constexpr
			const Vector< 3, precision_t > &
			position () const noexcept
			{
				return m_position;
			}

			/**
			 * @brief Returns the penetration depth along the manifold normal (positive = penetrating).
			 * @return precision_t
			 */
			[[nodiscard]]
			constexpr
			precision_t
			depth () const noexcept
			{
				return m_depth;
			}

			/**
			 * @brief Returns the identifier of the pair of features that made this point.
			 * @return uint32_t
			 */
			[[nodiscard]]
			constexpr
			uint32_t
			featureId () const noexcept
			{
				return m_featureId;
			}

		private:

			Vector< 3, precision_t > m_position;
			precision_t m_depth{0};
			uint32_t m_featureId{0};
	};

	/**
	 * @brief The contact between two shapes A and B: one normal and up to four points.
	 * @note ⚠️ CONVENTION: the normal points FROM A TO B (Box2D, Bullet, Jolt, and the engine's constraint solver).
	 * It is the OPPOSITE of the minimum translation vector of the `isColliding()` overlap tests, which pushes A out
	 * of B. Moving A by `-normal * depth` (or B by `+normal * depth`) separates the point.
	 * @note Four points is enough for a stable resting face (D. Gregorius, "Robust Contact Creation for Physics
	 * Simulations", GDC 2015): a pair generator reduces any larger clipped polygon to the four that span it best.
	 * @tparam precision_t The precision type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class ContactManifold final
	{
		public:

			/** @brief The largest number of points of a manifold. */
			static constexpr size_t MaxPoints{4};

			/**
			 * @brief Constructs an empty manifold.
			 */
			constexpr ContactManifold () noexcept = default;

			/**
			 * @brief Returns the normal, from A to B (unit length when the manifold holds points).
			 * @return const Vector< 3, precision_t > &
			 */
			[[nodiscard]]
			constexpr
			const Vector< 3, precision_t > &
			normal () const noexcept
			{
				return m_normal;
			}

			/**
			 * @brief Sets the normal.
			 * @param normal A reference to a unit vector, from A to B.
			 */
			constexpr
			void
			setNormal (const Vector< 3, precision_t > & normal) noexcept
			{
				m_normal = normal;
			}

			/**
			 * @brief Adds a point. A full manifold refuses it.
			 * @param point A reference to a contact point.
			 * @return bool False when the manifold already holds MaxPoints points.
			 */
			bool
			addPoint (const ContactPoint< precision_t > & point) noexcept
			{
				if ( m_points.full() )
				{
					return false;
				}

				m_points.push_back(point);

				return true;
			}

			/**
			 * @brief Returns the points.
			 * @return const StaticVector< ContactPoint< precision_t >, MaxPoints > &
			 */
			[[nodiscard]]
			constexpr
			const StaticVector< ContactPoint< precision_t >, MaxPoints > &
			points () const noexcept
			{
				return m_points;
			}

			/**
			 * @brief Returns whether the manifold holds no point.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			empty () const noexcept
			{
				return m_points.empty();
			}

			/**
			 * @brief Returns the deepest penetration of the points (0 for an empty manifold).
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			maximumDepth () const noexcept
			{
				precision_t deepest = 0;

				for ( const auto & point : m_points )
				{
					deepest = point.depth() > deepest ? point.depth() : deepest;
				}

				return deepest;
			}

			/**
			 * @brief Swaps the roles of A and B: the normal is negated, the points stay.
			 * @note The feature ids keep their value: they identify the same features whatever the order.
			 */
			constexpr
			void
			flip () noexcept
			{
				m_normal = -m_normal;
			}

			/**
			 * @brief Empties the manifold.
			 */
			void
			clear () noexcept
			{
				m_normal.reset();
				m_points.clear();
			}

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend
			std::ostream &
			operator<< (std::ostream & out, const ContactManifold & obj) noexcept
			{
				out << "Contact manifold (normal A to B " << obj.m_normal << ", " << obj.m_points.size() << " points) :\n";

				for ( const auto & point : obj.m_points )
				{
					out << " - " << point.position() << " depth " << point.depth() << " feature 0x" << std::hex << point.featureId() << std::dec << '\n';
				}

				return out;
			}

			/**
			 * @brief Stringifies the object.
			 * @param obj A reference to the object to print.
			 * @return std::string
			 */
			friend
			std::string
			to_string (const ContactManifold & obj) noexcept
			{
				std::stringstream output;

				output << obj;

				return output.str();
			}

		private:

			Vector< 3, precision_t > m_normal;
			StaticVector< ContactPoint< precision_t >, MaxPoints > m_points;
	};

	/**
	 * @brief A candidate of spanningContactPoints(): a point with a position, a depth and a feature id.
	 * @note ContactPoint is one; so is MergedContactPoint (ManifoldMerge.hpp), whose id is 64 bits.
	 */
	template< typename point_t, typename precision_t >
	concept ContactCandidate = requires (const point_t & point) {
		{ point.position() } -> std::convertible_to< const Vector< 3, precision_t > & >;
		{ point.depth() } -> std::convertible_to< precision_t >;
		{ point.featureId() } -> std::unsigned_integral;
	};

	namespace ContactManifoldDetail
	{
		/**
		 * @brief Whether a candidate's score beats the best one's: higher, or as high with a lower feature id.
		 * @param score The candidate's score.
		 * @param id The candidate's feature id.
		 * @param bestScore The best score so far.
		 * @param bestId The best candidate's feature id.
		 * @return bool
		 */
		template< typename precision_t, typename id_t >
		[[nodiscard]]
		constexpr
		bool
		beats (precision_t score, id_t id, precision_t bestScore, id_t bestId) noexcept
		{
			return score > bestScore || (score == bestScore && id < bestId);
		}

		/**
		 * @brief Returns the index of the deepest candidate (of two as deep, the lower feature id).
		 * @param candidates A reference to the candidates. @pre Not empty.
		 * @return size_t
		 */
		template< typename precision_t, typename point_t, size_t capacity >
		[[nodiscard]]
		size_t
		deepestCandidate (const StaticVector< point_t, capacity > & candidates) noexcept
		{
			size_t first = 0;

			for ( size_t index = 1; index < candidates.size(); ++index )
			{
				if ( beats< precision_t >(candidates[index].depth(), candidates[index].featureId(), candidates[first].depth(), candidates[first].featureId()) )
				{
					first = index;
				}
			}

			return first;
		}

		/**
		 * @brief Returns the index of the candidate farthest from another (of two as far, the lower feature id).
		 * @param candidates A reference to the candidates. @pre At least 2.
		 * @param first The index of the other candidate.
		 * @return size_t
		 */
		template< typename precision_t, typename point_t, size_t capacity >
		[[nodiscard]]
		size_t
		farthestCandidate (const StaticVector< point_t, capacity > & candidates, size_t first) noexcept
		{
			size_t second = first == 0 ? 1 : 0;
			precision_t secondScore = -1;

			for ( size_t index = 0; index < candidates.size(); ++index )
			{
				if ( index == first )
				{
					continue;
				}

				const precision_t score = (candidates[index].position() - candidates[first].position()).lengthSquared();

				if ( beats(score, candidates[index].featureId(), secondScore, candidates[second].featureId()) )
				{
					second = index;
					secondScore = score;
				}
			}

			return second;
		}

		/**
		 * @brief Returns the indices of the candidates that make the largest signed triangle area with a segment, one on
		 * each side of it as seen along the normal (of two as large, the lower feature id); `candidates.size()` for a side
		 * no candidate stands on.
		 * @param candidates A reference to the candidates.
		 * @param first The index of the segment's start.
		 * @param second The index of the segment's end.
		 * @param normal A reference to the contact normal.
		 * @return std::pair< size_t, size_t > The positive side's, then the negative side's.
		 */
		template< typename precision_t, typename point_t, size_t capacity >
		[[nodiscard]]
		std::pair< size_t, size_t >
		largestAreasOnEachSide (const StaticVector< point_t, capacity > & candidates, size_t first, size_t second, const Vector< 3, precision_t > & normal) noexcept
		{
			const auto segment = candidates[second].position() - candidates[first].position();

			size_t third = candidates.size();
			size_t fourth = third;
			precision_t thirdScore = 0;
			precision_t fourthScore = 0;

			for ( size_t index = 0; index < candidates.size(); ++index )
			{
				if ( index == first || index == second )
				{
					continue;
				}

				const auto toPoint = candidates[index].position() - candidates[first].position();
				const precision_t area = Vector< 3, precision_t >::dotProduct(Vector< 3, precision_t >::crossProduct(segment, toPoint), normal);
				const auto id = candidates[index].featureId();

				if ( area > 0 && (third == candidates.size() || beats(area, id, thirdScore, candidates[third].featureId())) )
				{
					third = index;
					thirdScore = area;
				}

				if ( area < 0 && (fourth == candidates.size() || beats(-area, id, fourthScore, candidates[fourth].featureId())) )
				{
					fourth = index;
					fourthScore = -area;
				}
			}

			return {third, fourth};
		}
	}

	/**
	 * @brief Picks, among candidate contact points, the at most 4 that span the contact best (D. Gregorius, "Robust
	 * Contact Creation for Physics Simulations", GDC 2015): the deepest, the farthest from it, then the two that make the
	 * largest triangles with that segment, one on each side of it as seen along the normal.
	 * @note Every candidate is kept, in its order, when there are 4 or fewer. Ties break on the feature id (the lower
	 * wins), so the choice does not depend on the order of equal candidates.
	 * @note Used by the box generators (BoxBox, BoxTriangle) on their clipped polygons, and by the merge of a body's
	 * contacts with several triangles (mergeSurfaceContacts()).
	 * @tparam precision_t The precision type.
	 * @tparam point_t The candidate type (ContactCandidate).
	 * @tparam capacity The capacity of the candidates.
	 * @param candidates A reference to the candidates.
	 * @param normal A reference to the contact normal (unit length).
	 * @return StaticVector< size_t, ContactManifold< precision_t >::MaxPoints > The indices of the kept candidates: when
	 * there are more than 4, the deepest, the farthest from it, then the largest triangle on each side (an absent side
	 * is left out).
	 */
	template< typename precision_t, typename point_t, size_t capacity >
	[[nodiscard]]
	StaticVector< size_t, ContactManifold< precision_t >::MaxPoints >
	spanningContactPoints (const StaticVector< point_t, capacity > & candidates, const Vector< 3, precision_t > & normal) noexcept requires (std::is_floating_point_v< precision_t > && ContactCandidate< point_t, precision_t >)
	{
		/* NOTE: every push below is proven in capacity — at most MaxPoints candidates in the first branch, four indices in
		 * the second. */
		StaticVector< size_t, ContactManifold< precision_t >::MaxPoints > kept;

		if ( candidates.size() <= ContactManifold< precision_t >::MaxPoints )
		{
			for ( size_t index = 0; index < candidates.size(); ++index )
			{
				kept.push_back(index);
			}

			return kept;
		}

		/* 1. The deepest point. 2. The farthest from it. 3. and 4. The largest signed triangle areas on each side of the
		 * first segment. */
		const size_t first = ContactManifoldDetail::deepestCandidate< precision_t >(candidates);
		const size_t second = ContactManifoldDetail::farthestCandidate< precision_t >(candidates, first);
		const auto [third, fourth] = ContactManifoldDetail::largestAreasOnEachSide(candidates, first, second, normal);

		for ( const auto index : {first, second, third, fourth} )
		{
			if ( index < candidates.size() )
			{
				kept.push_back(index);
			}
		}

		return kept;
	}

	/**
	 * @brief Adds to a manifold the at most 4 candidates that span the contact best (spanningContactPoints()).
	 * @tparam precision_t The precision type.
	 * @tparam capacity The capacity of the candidates.
	 * @param candidates A reference to the candidates.
	 * @param normal A reference to the contact normal (unit length); the manifold's own is not changed.
	 * @param manifold A reference to the manifold the kept points are added to.
	 */
	template< typename precision_t, size_t capacity >
	void
	reduceContactPoints (const StaticVector< ContactPoint< precision_t >, capacity > & candidates, const Vector< 3, precision_t > & normal, ContactManifold< precision_t > & manifold) noexcept requires (std::is_floating_point_v< precision_t >)
	{
		for ( const auto index : spanningContactPoints(candidates, normal) )
		{
			static_cast< void >(manifold.addPoint(candidates[index]));
		}
	}
}
