/*
 * src/Math/Space3D/Contacts/ManifoldMerge.hpp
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
#include <optional>
#include <span>
#include <type_traits>
#include <utility>

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "StaticVector.hpp"
#include "ContactManifold.hpp"

/*
 * Merging the contacts of ONE body with the triangles of ONE surface (a ground, a static mesh) into one manifold per
 * direction. Each triangle a body overlaps gives its own manifold: a 1 m box resting on a 1 m grid gets 7 manifolds and
 * 25 points for a contact that its 4 corners describe, most of them duplicates on the shared edges, and a solve that
 * depends on those redundant rows. The manifolds whose normals are within an angle are ONE contact: their points are
 * gathered, the duplicates of a feature of the body alone (a box's corner reported by two triangles, a sphere's one
 * point) are one point, and the result is reduced to 4 (spanningContactPoints()).
 * Ideas: J. Rouwé, Jolt Physics (MIT) — the manifolds of a body pair whose normals are within 5° are combined
 * (PhysicsSettings::mUseManifoldReduction), then pruned to 4 points (PruneContactPoints); Epic Games, Chaos
 * FContactTriangleCollector (the contacts of a convex shape with a triangle mesh reduced to a minimum manifold); NVIDIA
 * PhysX, GuPersistentContactManifold.h (the patches of a mesh within 5° linked); D. Gregorius, "Robust Contact Creation
 * for Physics Simulations", GDC 2015. No third-party code.
 */

namespace EmEn::Base::Math::Space3D
{
	/** @brief The most directions one merge keeps as groups: a manifold along a further direction passes alone. */
	inline constexpr size_t MaxMergedGroups{8};

	/**
	 * @brief Returns the id of a point in a merged manifold: a feature of the body alone keeps its own id (its high word
	 * is 0); any other point carries its triangle in the high word.
	 * @note Two points of one merge share an id only when they are the same feature: a generator's shape ids are never
	 * the id of a point its triangle made (each classifier's contract: boxTriangleShapeFeature(),
	 * sphereTriangleShapeFeature(), capsuleTriangleShapeFeature()), and the ids of one manifold are distinct.
	 * @param featureId The point's id in its triangle's manifold.
	 * @param triangle The triangle that made the point.
	 * @param shapeFeature The feature of the body alone the id names, if any.
	 * @return uint64_t
	 */
	[[nodiscard]]
	constexpr
	uint64_t
	mergedFeatureId (uint32_t featureId, uint32_t triangle, const std::optional< uint32_t > & shapeFeature) noexcept
	{
		if ( shapeFeature.has_value() )
		{
			return *shapeFeature;
		}

		return (static_cast< uint64_t >(triangle) << 32U) | featureId;
	}

	/**
	 * @brief One point of a merged manifold: a contact point whose id may carry its triangle (mergedFeatureId()).
	 * @tparam precision_t The precision type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class MergedContactPoint final
	{
		public:

			/**
			 * @brief Constructs an empty point.
			 */
			constexpr MergedContactPoint () noexcept = default;

			/**
			 * @brief Constructs a point.
			 * @param position A reference to the world position, halfway between the two surfaces.
			 * @param depth The penetration depth along its own manifold's normal (positive = penetrating).
			 * @param featureId The id of the point (mergedFeatureId()).
			 */
			constexpr
			MergedContactPoint (const Vector< 3, precision_t > & position, precision_t depth, uint64_t featureId) noexcept
				: m_position{position},
				m_featureId{featureId},
				m_depth{depth}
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
			 * @brief Returns the penetration depth (positive = penetrating), along the normal of the manifold that made
			 * the point: it is not projected on the merged normal (at most 0.4 % apart at 5°).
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
			 * @brief Returns the id of the point (mergedFeatureId()).
			 * @return uint64_t
			 */
			[[nodiscard]]
			constexpr
			uint64_t
			featureId () const noexcept
			{
				return m_featureId;
			}

		private:

			Vector< 3, precision_t > m_position;
			uint64_t m_featureId{0};
			precision_t m_depth{0};
	};

	/**
	 * @brief The manifold of a body with ONE triangle of a surface, and the triangle: what mergeSurfaceContacts() takes.
	 * @tparam precision_t The precision type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class SurfaceContact final
	{
		public:

			/**
			 * @brief Constructs an empty contact.
			 */
			constexpr SurfaceContact () noexcept = default;

			/**
			 * @brief Constructs a contact.
			 * @param manifold A reference to the manifold of the body (A) and the triangle (B).
			 * @param triangle The triangle's index in its surface.
			 */
			SurfaceContact (const ContactManifold< precision_t > & manifold, uint32_t triangle) noexcept
				: m_manifold{manifold},
				m_triangle{triangle}
			{

			}

			/**
			 * @brief Returns the manifold of the body (A) and the triangle (B).
			 * @return const ContactManifold< precision_t > &
			 */
			[[nodiscard]]
			const ContactManifold< precision_t > &
			manifold () const noexcept
			{
				return m_manifold;
			}

			/**
			 * @brief Returns the triangle's index in its surface.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			triangle () const noexcept
			{
				return m_triangle;
			}

		private:

			ContactManifold< precision_t > m_manifold;
			uint32_t m_triangle{0};
	};

	/**
	 * @brief The contact of a body with a surface along one direction: the manifolds of its triangles whose normals are
	 * within the merge angle, as one manifold of at most 4 points.
	 * @tparam precision_t The precision type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class MergedManifold final
	{
		public:

			/** @brief The largest number of points of a merged manifold. */
			static constexpr size_t MaxPoints{ContactManifold< precision_t >::MaxPoints};

			/**
			 * @brief Constructs an empty manifold.
			 */
			constexpr MergedManifold () noexcept = default;

			/**
			 * @brief Starts a manifold on its first member, the deepest.
			 * @param normal A reference to the normal of the first member, from the body (A) to the surface (B).
			 * @param triangle The triangle of the first member.
			 * @param grouped Whether the manifold is a group of the merge (false: a manifold that passed alone, beyond
			 * MaxMergedGroups directions).
			 */
			MergedManifold (const Vector< 3, precision_t > & normal, uint32_t triangle, bool grouped) noexcept
				: m_normal{normal},
				m_triangle{triangle},
				m_grouped{grouped}
			{

			}

			/**
			 * @brief Returns the normal, from the body (A) to the surface (B): its deepest member's.
			 * @return const Vector< 3, precision_t > &
			 */
			[[nodiscard]]
			const Vector< 3, precision_t > &
			normal () const noexcept
			{
				return m_normal;
			}

			/**
			 * @brief Returns the points.
			 * @return const StaticVector< MergedContactPoint< precision_t >, MaxPoints > &
			 */
			[[nodiscard]]
			const StaticVector< MergedContactPoint< precision_t >, MaxPoints > &
			points () const noexcept
			{
				return m_points;
			}

			/**
			 * @brief Returns the triangle of the deepest member: a name of the manifold that the members do not share.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			triangle () const noexcept
			{
				return m_triangle;
			}

			/**
			 * @brief Returns how many manifolds of triangles were gathered.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			memberCount () const noexcept
			{
				return m_memberCount;
			}

			/**
			 * @brief Returns whether the manifold is a group of the merge (false: it passed alone).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			grouped () const noexcept
			{
				return m_grouped;
			}

			/**
			 * @brief Gathers the points of one member: a feature already there is one point, the deeper of the two (the
			 * one there on a tie); then the points are reduced to MaxPoints (spanningContactPoints(), along this
			 * manifold's normal).
			 * @note Incremental: the 4 points kept and the 4 new ones give the next 4. Bounded and deterministic for one
			 * order of the members; mergeSurfaceContacts() gives them deepest first.
			 * @tparam shape_feature_t A callable: uint32_t → std::optional< uint32_t >, the feature of the body alone a
			 * generator's id names (boxTriangleShapeFeature() …).
			 * @param contact A reference to the member.
			 * @param shapeFeature A reference to the classifier of the body's generator.
			 */
			template< typename shape_feature_t >
			void
			gather (const SurfaceContact< precision_t > & contact, const shape_feature_t & shapeFeature) noexcept requires (std::is_nothrow_invocable_r_v< std::optional< uint32_t >, const shape_feature_t &, uint32_t >)
			{
				/* NOTE: the kept points (at most MaxPoints) and those of one manifold (at most MaxPoints): every push is
				 * proven in capacity. */
				StaticVector< MergedContactPoint< precision_t >, 2 * MaxPoints > candidates;

				for ( const auto & kept : m_points )
				{
					candidates.push_back(kept);
				}

				for ( const auto & point : contact.manifold().points() )
				{
					const MergedContactPoint< precision_t > merged{point.position(), point.depth(), mergedFeatureId(point.featureId(), contact.triangle(), shapeFeature(point.featureId()))};

					bool known = false;

					for ( auto & candidate : candidates )
					{
						if ( candidate.featureId() == merged.featureId() )
						{
							if ( merged.depth() > candidate.depth() )
							{
								candidate = merged;
							}

							known = true;

							break;
						}
					}

					if ( !known )
					{
						candidates.push_back(merged);
					}
				}

				m_points.clear();

				for ( const auto index : spanningContactPoints(candidates, m_normal) )
				{
					m_points.push_back(candidates[index]);
				}

				++m_memberCount;
			}

		private:

			Vector< 3, precision_t > m_normal;
			StaticVector< MergedContactPoint< precision_t >, MaxPoints > m_points;
			uint32_t m_triangle{0};
			uint32_t m_memberCount{0};
			bool m_grouped{false};
	};

	/**
	 * @brief Merges the contacts of ONE body with the triangles of ONE surface: the manifolds whose normals are within
	 * an angle become one manifold (MergedManifold), with the normal of the deepest of them.
	 * @note The contacts are taken deepest first (of two as deep, the lower triangle), and each joins the group whose
	 * normal it is the closest to within the angle; one within the angle of no group starts a new group, unless
	 * MaxMergedGroups are there: it then passes alone (grouped() false), as it came. The groups are given after the
	 * contacts that passed alone, in the order they were started. The result depends on the contacts, never on their
	 * order in the span.
	 * @note A body across a real ridge keeps one manifold per side; a body on one flat surface gets one manifold.
	 * @tparam precision_t The precision type.
	 * @tparam shape_feature_t A callable: uint32_t → std::optional< uint32_t > (MergedManifold::gather()).
	 * @tparam sink_t A callable taking a const MergedManifold< precision_t > &, called through a const reference.
	 * @param contacts The contacts of the body with the surface, REORDERED by the merge (deepest first). @pre The
	 * triangles are distinct.
	 * @param minimumCosine The cosine of the merge angle (Jolt: 5°, cos = 0.9961947).
	 * @param shapeFeature A reference to the classifier of the body's generator.
	 * @param sink A reference to the callable that takes each merged manifold.
	 */
	template< typename precision_t, typename shape_feature_t, typename sink_t >
	void
	mergeSurfaceContacts (std::span< SurfaceContact< precision_t > > contacts, precision_t minimumCosine, const shape_feature_t & shapeFeature, const sink_t & sink) noexcept requires (std::is_floating_point_v< precision_t > && std::is_nothrow_invocable_r_v< std::optional< uint32_t >, const shape_feature_t &, uint32_t > && std::invocable< const sink_t &, const MergedManifold< precision_t > & >)
	{
		/* The deepest first; of two as deep, the lower triangle: a total order (maximumDepth() never answers a NaN). */
		std::ranges::sort(contacts, [] (const SurfaceContact< precision_t > & lhs, const SurfaceContact< precision_t > & rhs) {
			const precision_t lhsDepth = lhs.manifold().maximumDepth();
			const precision_t rhsDepth = rhs.manifold().maximumDepth();

			if ( lhsDepth != rhsDepth )
			{
				return lhsDepth > rhsDepth;
			}

			return lhs.triangle() < rhs.triangle();
		});

		StaticVector< MergedManifold< precision_t >, MaxMergedGroups > groups;

		for ( const auto & contact : contacts )
		{
			if ( contact.manifold().empty() )
			{
				continue;
			}

			const auto & normal = contact.manifold().normal();

			/* The group whose normal is the closest within the angle; of two as close, the first started. */
			size_t best = groups.size();
			precision_t bestCosine = minimumCosine;

			for ( size_t index = 0; index < groups.size(); ++index )
			{
				const precision_t cosine = Vector< 3, precision_t >::dotProduct(groups[index].normal(), normal);

				if ( cosine >= minimumCosine && (best == groups.size() || cosine > bestCosine) )
				{
					best = index;
					bestCosine = cosine;
				}
			}

			if ( best == groups.size() )
			{
				if ( groups.full() )
				{
					MergedManifold< precision_t > alone{normal, contact.triangle(), false};

					alone.gather(contact, shapeFeature);

					sink(std::as_const(alone));

					continue;
				}

				/* The new group's index is the size before the push. */
				groups.push_back(MergedManifold< precision_t >{normal, contact.triangle(), true});
			}

			groups[best].gather(contact, shapeFeature);
		}

		for ( const auto & group : groups )
		{
			sink(group);
		}
	}
}
