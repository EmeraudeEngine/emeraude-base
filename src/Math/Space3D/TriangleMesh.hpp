/*
 * src/Math/Space3D/TriangleMesh.hpp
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
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions for usages. */
#include "Math/Space3D/Triangle.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Contacts/InternalEdge.hpp"
#include "Math/Space3D/Contacts/SphereTriangle.hpp"
#include "Math/Vector.hpp"

/*
 * A static triangle mesh for collision queries (physics overhaul P5): its triangles, their winding normals, the
 * ACTIVE EDGES of each one, and a bounding-volume hierarchy built once.
 * - The hierarchy is a binary AABB tree built with the surface area heuristic over 12 bins of the centroids
 *   (I. Wald, "On fast Construction of SAH-based Bounding Volume Hierarchies", 2007), at most 4 triangles per leaf,
 *   stored depth first (a node's left child follows it).
 * - Active edges: a body sliding across two coplanar triangles must not bump on the edge they share. An edge shared
 *   by exactly two triangles is INACTIVE when it is flat (the normals within the threshold) or concave, ACTIVE when it
 *   is convex beyond the threshold; a border or a knife edge is active (InternalEdge::isSharedEdgeActive()). A
 *   non-manifold edge (3 triangles or more) is INACTIVE since 2026-12-18 (it was active): a contact normal is judged
 *   between the two faces of an edge, and there is no such pair there — its contacts take the face normal. The idea of
 *   Jolt's MeshShape "active edges" (J. Rouwé, MIT) — no code taken.
 * - Neighbours: each triangle keeps, per edge, the triangle that shares it (when exactly one does) and the corner of
 *   that one away from the edge. They are what the judgement of a contact normal reads on an ACTIVE edge or corner
 *   (Contacts/InternalEdge.hpp: the normal is kept when no direction of the surface around the contact point runs
 *   along it — on a convex edge, the cone between its two faces — else the contact takes the face normal); a contact
 *   on an inactive edge takes the face normal without them. 12 bytes per triangle.
 * - Vertices of the same position are welded first (an exported mesh splits them by normal or by texture coordinate).
 */

namespace EmEn::Base::Math::Space3D
{
	/**
	 * @brief A static triangle mesh with its bounding-volume hierarchy and its active edges.
	 * @tparam precision_t The floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class TriangleMesh final
	{
		public:

			using Vec3 = Vector< 3, precision_t >;

			/** @brief The edge from A to B is active. */
			static constexpr uint8_t EdgeABActive{1};
			/** @brief The edge from B to C is active. */
			static constexpr uint8_t EdgeBCActive{2};
			/** @brief The edge from C to A is active. */
			static constexpr uint8_t EdgeCAActive{4};
			/** @brief The most triangles a leaf holds. */
			static constexpr uint32_t MaxLeafTriangles{4};
			/** @brief The deepest node (a leaf is forced there; the query stack is sized by it). */
			static constexpr uint32_t MaxDepth{48};
			/** @brief The most triangles a mesh holds: a neighbour is kept as its index with, in the two top bits, the
			 * corner of it away from the shared edge. */
			static constexpr size_t MaxTriangles{size_t{1} << 30U};

			/** @brief A node of the hierarchy: a leaf when count > 0 (its triangles [first, first + count)), else its left
			 * child is the next node and its right child is `right`. */
			struct Node final
			{
				Vec3 minimum;
				Vec3 maximum;
				uint32_t first{0};
				uint32_t count{0};
				uint32_t right{0};
			};

			/**
			 * @brief Constructs an empty mesh.
			 */
			TriangleMesh () noexcept = default;

			/**
			 * @brief Builds the mesh from an indexed triangle list.
			 * @note Refused (false, the mesh left empty): no index, a count not a multiple of 3, more than MaxTriangles
			 * triangles, an index out of the vertices, a non-finite vertex, a cosine outside [-1, 1] or not finite.
			 * Degenerate triangles are skipped; none left is a refusal too.
			 * @param vertices The positions.
			 * @param indices Three indices per triangle, counter-clockwise for the front face.
			 * @param activeEdgeCosine The cosine of the angle under which a convex edge is flat (inactive). Jolt's
			 * default is cos(5°).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			build (std::span< const Vec3 > vertices, std::span< const uint32_t > indices, precision_t activeEdgeCosine) noexcept
			{
				this->clear();

				if ( indices.empty() || indices.size() % 3 != 0 || indices.size() / 3 > MaxTriangles || !std::isfinite(activeEdgeCosine) || activeEdgeCosine < static_cast< precision_t >(-1) || activeEdgeCosine > static_cast< precision_t >(1) )
				{
					return false;
				}

				for ( const auto index : indices )
				{
					if ( index >= vertices.size() || !isFiniteVector(vertices[index]) )
					{
						return false;
					}
				}

				const auto welded = weldedIdentifiers(vertices);

				/* The triangles, the degenerate ones skipped. */
				std::vector< std::array< uint32_t, 3 > > identifiers;

				identifiers.reserve(indices.size() / 3);
				m_triangles.reserve(indices.size() / 3);
				m_normals.reserve(indices.size() / 3);

				for ( size_t offset = 0; offset < indices.size(); offset += 3 )
				{
					const Triangle< precision_t > triangle{vertices[indices[offset]], vertices[indices[offset + 1]], vertices[indices[offset + 2]]};
					Vec3 normal;

					if ( !TriangleDetail::unitNormal(triangle, normal) )
					{
						continue;
					}

					m_triangles.push_back(triangle);
					m_normals.push_back(normal);
					identifiers.push_back({welded[indices[offset]], welded[indices[offset + 1]], welded[indices[offset + 2]]});
				}

				if ( m_triangles.empty() )
				{
					this->clear();

					return false;
				}

				this->computeActiveEdges(identifiers, activeEdgeCosine);
				this->buildHierarchy();

				return true;
			}

			/**
			 * @brief Empties the mesh.
			 */
			void
			clear () noexcept
			{
				m_triangles.clear();
				m_normals.clear();
				m_activeEdges.clear();
				m_neighbours.clear();
				m_nodes.clear();
				m_minimum.reset();
				m_maximum.reset();
			}

			/** @brief Returns whether the mesh holds no triangle. */
			[[nodiscard]]
			bool
			empty () const noexcept
			{
				return m_triangles.empty();
			}

			/** @brief Returns the number of triangles (the degenerate ones were skipped). */
			[[nodiscard]]
			size_t
			triangleCount () const noexcept
			{
				return m_triangles.size();
			}

			/**
			 * @brief Returns a triangle, in the hierarchy's order.
			 * @pre index < triangleCount().
			 * @param index The index.
			 * @return const Triangle< precision_t > &
			 */
			[[nodiscard]]
			const Triangle< precision_t > &
			triangle (size_t index) const noexcept
			{
				return m_triangles[index];
			}

			/**
			 * @brief Returns the unit winding normal of a triangle ((B - A) × (C - A)): its front face.
			 * @pre index < triangleCount().
			 * @param index The index.
			 * @return const Vec3 &
			 */
			[[nodiscard]]
			const Vec3 &
			normal (size_t index) const noexcept
			{
				return m_normals[index];
			}

			/**
			 * @brief Returns the active edge flags of a triangle (EdgeABActive | EdgeBCActive | EdgeCAActive).
			 * @pre index < triangleCount().
			 * @param index The index.
			 * @return uint8_t
			 */
			[[nodiscard]]
			uint8_t
			activeEdges (size_t index) const noexcept
			{
				return m_activeEdges[index];
			}

			/**
			 * @brief Returns whether an edge of a triangle is active.
			 * @pre triangleIndex < triangleCount(), edge < 3.
			 * @param triangleIndex The triangle.
			 * @param edge Its edge: 0 for A → B, 1 for B → C, 2 for C → A.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isEdgeActive (size_t triangleIndex, uint32_t edge) const noexcept
			{
				return (m_activeEdges[triangleIndex] & (1U << edge)) != 0;
			}

			/** @brief The triangle that shares an edge of another one. */
			struct Neighbour final
			{
				/** @brief The index of the triangle across. */
				uint32_t triangle{0};
				/** @brief The corner of it (0 for A, 1 for B, 2 for C) that is not on the shared edge. */
				uint32_t apexCorner{0};
			};

			/**
			 * @brief Returns the triangle that shares an edge of a triangle, when exactly one does.
			 * @pre triangleIndex < triangleCount(), edge < 3.
			 * @param triangleIndex The triangle.
			 * @param edge Its edge: 0 for A → B, 1 for B → C, 2 for C → A.
			 * @return std::optional< Neighbour > Empty on a border and on an edge of three triangles or more.
			 */
			[[nodiscard]]
			std::optional< Neighbour >
			neighbourAcross (size_t triangleIndex, uint32_t edge) const noexcept
			{
				const auto packed = this->packedNeighbour(triangleIndex, edge);

				/* A border, or three triangles and more. */
				if ( packed >= SeveralNeighbours )
				{
					return std::nullopt;
				}

				return Neighbour{.triangle = packed & NeighbourIndexMask, .apexCorner = packed >> NeighbourCornerShift};
			}

			/**
			 * @brief Gives the far corner of the triangle that shares an edge of a triangle.
			 * @pre triangleIndex < triangleCount(), edge < 3.
			 * @param triangleIndex The triangle.
			 * @param edge Its edge: 0 for A → B, 1 for B → C, 2 for C → A.
			 * @param apex A reference to the corner written on success, in the mesh's space.
			 * @return bool False on a border and on an edge of three triangles or more.
			 */
			[[nodiscard]]
			bool
			apexAcross (size_t triangleIndex, uint32_t edge, Vec3 & apex) const noexcept
			{
				const auto neighbour = this->neighbourAcross(triangleIndex, edge);

				if ( !neighbour.has_value() )
				{
					return false;
				}

				apex = InternalEdge::cornerOf(m_triangles[neighbour->triangle], neighbour->apexCorner);

				return true;
			}

			/**
			 * @brief Collects every vertex joined to a corner of a triangle by an edge of the mesh: the fan around that
			 * corner, walked from triangle to triangle over the shared edges, both ways up to a border.
			 * @note False — the fan is not whole — when it holds more than InternalEdge::MaxFanVertices vertices, when the
			 * triangles around the corner do not agree on it (the walk loses the corner), or when the walk meets an edge
			 * of three triangles or more.
			 * @pre triangleIndex < triangleCount(), corner < 3.
			 * @param triangleIndex The triangle.
			 * @param corner Its corner: 0 for A, 1 for B, 2 for C.
			 * @param fan A reference to the vertices written (cleared first), in the mesh's space.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			fanAround (size_t triangleIndex, uint32_t corner, InternalEdge::Fan< precision_t > & fan) const noexcept
			{
				fan.clear();

				const auto start = static_cast< uint32_t >(triangleIndex);
				const Vec3 vertex = InternalEdge::cornerOf(m_triangles[triangleIndex], corner);
				bool closed = false;

				/* Over the edge that leaves the corner; a closed fan comes back to the triangle with every vertex met. */
				if ( !this->walkFan({.triangle = start, .pivot = corner, .towards = (corner + 1U) % 3U}, vertex, fan, closed) )
				{
					return false;
				}

				/* An open fan: the other way, over the edge that arrives at the corner, up to the other border. */
				return closed || this->walkFan({.triangle = start, .pivot = corner, .towards = (corner + 2U) % 3U}, vertex, fan, closed);
			}

			/**
			 * @brief What surrounds one triangle of a mesh, in the mesh's own space (the TriangleSurroundings contract of
			 * Contacts/InternalEdge.hpp).
			 */
			class Surroundings final
			{
				public:

					/**
					 * @brief Constructs the surroundings of a triangle.
					 * @param mesh A reference to the mesh; it outlives this object.
					 * @param triangleIndex The triangle. @pre triangleIndex < mesh.triangleCount().
					 */
					Surroundings (const TriangleMesh & mesh, size_t triangleIndex) noexcept
						: m_mesh{&mesh},
						m_triangleIndex{triangleIndex}
					{

					}

					/** @brief Returns whether an edge of the triangle is active. @pre edge < 3. */
					[[nodiscard]]
					bool
					isEdgeActive (uint32_t edge) const noexcept
					{
						return m_mesh->isEdgeActive(m_triangleIndex, edge);
					}

					/** @brief Gives the far corner of the triangle across an edge; false when none. @pre edge < 3. */
					[[nodiscard]]
					bool
					apexAcross (uint32_t edge, Vec3 & apex) const noexcept
					{
						return m_mesh->apexAcross(m_triangleIndex, edge, apex);
					}

					/** @brief Gives the vertices joined to a corner; false when not all of them. @pre corner < 3. */
					[[nodiscard]]
					bool
					fanAround (uint32_t corner, InternalEdge::Fan< precision_t > & fan) const noexcept
					{
						return m_mesh->fanAround(m_triangleIndex, corner, fan);
					}

				private:

					/* NOTE: Non-owning: the mesh the triangle belongs to. */
					const TriangleMesh * m_mesh;
					size_t m_triangleIndex;
			};

			/**
			 * @brief Gives a contact with a triangle of the mesh the triangle's face normal, unless its own normal is the
			 * surface's at one of its points (Space3D::correctInternalEdgeNormal(), Contacts/InternalEdge.hpp).
			 * @pre triangleIndex < triangleCount().
			 * @param triangleIndex The triangle the manifold was generated with, in the mesh's space.
			 * @param tolerances A reference to the tolerances.
			 * @param manifold A reference to the manifold, A (a body) ↔ B (the triangle).
			 * @return bool True when the normal was replaced.
			 */
			bool
			correctInternalEdgeNormal (size_t triangleIndex, const InternalEdge::Tolerances< precision_t > & tolerances, ContactManifold< precision_t > & manifold) const noexcept
			{
				return Space3D::correctInternalEdgeNormal(m_triangles[triangleIndex], m_normals[triangleIndex], Surroundings{*this, triangleIndex}, tolerances, manifold);
			}

			/** @brief Returns the nodes of the hierarchy (the root first). */
			[[nodiscard]]
			const std::vector< Node > &
			nodes () const noexcept
			{
				return m_nodes;
			}

			/** @brief Returns the lowest corner of the mesh's bounds. */
			[[nodiscard]]
			const Vec3 &
			minimum () const noexcept
			{
				return m_minimum;
			}

			/** @brief Returns the highest corner of the mesh's bounds. */
			[[nodiscard]]
			const Vec3 &
			maximum () const noexcept
			{
				return m_maximum;
			}

			/**
			 * @brief Calls a function with the index of every triangle whose bounds overlap a box (borders included).
			 * @tparam function_t A callable taking the triangle index (uint32_t).
			 * @param minimum The lowest corner of the box.
			 * @param maximum The highest corner of the box.
			 * @param function The callable.
			 */
			template< typename function_t >
			void
			visit (const Vec3 & minimum, const Vec3 & maximum, const function_t & function) const noexcept
			{
				if ( m_nodes.empty() )
				{
					return;
				}

				std::array< uint32_t, MaxDepth + 2 > stack{};
				size_t top = 0;
				uint32_t current = 0;

				while ( true )
				{
					const auto & node = m_nodes[current];

					if ( overlaps(node.minimum, node.maximum, minimum, maximum) )
					{
						if ( node.count > 0 )
						{
							for ( uint32_t index = node.first; index < node.first + node.count; ++index )
							{
								Vec3 lowest;
								Vec3 highest;

								triangleBounds(m_triangles[index], lowest, highest);

								if ( overlaps(lowest, highest, minimum, maximum) )
								{
									function(index);
								}
							}
						}
						else
						{
							/* The right child waits, the left one (the next node) goes on. A push happens once per level
							 * of an inner node, so the stack never holds more than the depth. */
							stack[top++] = node.right;
							current += 1;

							continue;
						}
					}

					if ( top == 0 )
					{
						return;
					}

					current = stack[--top];
				}
			}

		private:

			/** @brief The number of bins of the surface area heuristic. */
			static constexpr size_t Bins{12};

			/** @brief No triangle shares the edge: a border. */
			static constexpr uint32_t NoNeighbour{std::numeric_limits< uint32_t >::max()};

			/** @brief Three triangles or more share the edge: none of them is "the" triangle across, and no fan is walked
			 * through it. Like NoNeighbour, above every packed neighbour (their corner is 0, 1 or 2). */
			static constexpr uint32_t SeveralNeighbours{NoNeighbour - 1U};

			/** @brief A neighbour's corner away from the shared edge sits above this bit. */
			static constexpr uint32_t NeighbourCornerShift{30};

			/** @brief The bits of a neighbour's index. */
			static constexpr uint32_t NeighbourIndexMask{(1U << NeighbourCornerShift) - 1U};

			/** @brief Whether two points have the same components (Vector::operator== has a tolerance). */
			[[nodiscard]]
			static
			bool
			samePosition (const Vec3 & lhs, const Vec3 & rhs) noexcept
			{
				return lhs[X] == rhs[X] && lhs[Y] == rhs[Y] && lhs[Z] == rhs[Z];
			}

			/** @brief Where a walk around a vertex stands: in a triangle, at the corner of it the vertex is, about to
			 * cross the edge that leads to another of its corners. */
			struct FanCursor final
			{
				/** @brief The triangle. */
				uint32_t triangle{0};
				/** @brief The corner of it the vertex is. */
				uint32_t pivot{0};
				/** @brief The corner of it the next edge crossed leads to. */
				uint32_t towards{0};
			};

			/**
			 * @brief Returns what an edge of a triangle keeps of its neighbour: the triangle across with its far corner
			 * (packed), NoNeighbour or SeveralNeighbours.
			 * @pre triangleIndex < triangleCount(), edge < 3.
			 */
			[[nodiscard]]
			uint32_t
			packedNeighbour (size_t triangleIndex, uint32_t edge) const noexcept
			{
				return m_neighbours[(triangleIndex * 3U) + edge];
			}

			/**
			 * @brief Walks the fan around a vertex from a triangle, turning each time over the edge that joins the vertex
			 * to the last corner met, and pushes each corner met (the first one included).
			 * @param from A reference to where the walk starts: the triangle, the corner of it the vertex is, the corner
			 * of it the first edge crossed leads to.
			 * @param vertex A reference to the vertex.
			 * @param fan A reference to the vertices written.
			 * @param closed A reference set when the walk came back to the starting triangle.
			 * @return bool False when the fan is full, when a triangle across does not hold the vertex, or when the walk
			 * meets an edge of three triangles or more (the vertices beyond it cannot be listed).
			 */
			[[nodiscard]]
			bool
			walkFan (const FanCursor & from, const Vec3 & vertex, InternalEdge::Fan< precision_t > & fan, bool & closed) const noexcept
			{
				FanCursor cursor = from;

				if ( fan.full() )
				{
					return false;
				}

				fan.push_back(InternalEdge::cornerOf(m_triangles[cursor.triangle], cursor.towards));

				/* Each step pushes one vertex or ends the walk: never more steps than the fan holds. */
				for ( size_t step = 0; step < InternalEdge::MaxFanVertices; ++step )
				{
					/* The edge between two corners is numbered by the one it starts from. */
					const uint32_t edge = (cursor.pivot + 1U) % 3U == cursor.towards ? cursor.pivot : cursor.towards;
					const auto neighbour = this->neighbourAcross(cursor.triangle, edge);

					if ( !neighbour.has_value() )
					{
						/* A border: the fan is open on this side. */
						return this->packedNeighbour(cursor.triangle, edge) == NoNeighbour;
					}

					if ( neighbour->triangle == from.triangle )
					{
						closed = true;

						return true;
					}

					const auto & triangle = m_triangles[neighbour->triangle];
					const uint32_t first = (neighbour->apexCorner + 1U) % 3U;
					const uint32_t second = (neighbour->apexCorner + 2U) % 3U;

					if ( samePosition(InternalEdge::cornerOf(triangle, first), vertex) )
					{
						cursor.pivot = first;
					}
					else if ( samePosition(InternalEdge::cornerOf(triangle, second), vertex) )
					{
						cursor.pivot = second;
					}
					else
					{
						return false;
					}

					if ( fan.full() )
					{
						return false;
					}

					fan.push_back(InternalEdge::cornerOf(triangle, neighbour->apexCorner));

					cursor.triangle = neighbour->triangle;
					cursor.towards = neighbour->apexCorner;
				}

				return false;
			}

			[[nodiscard]]
			static
			bool
			isFiniteVector (const Vec3 & vector) noexcept
			{
				return std::isfinite(vector[X]) && std::isfinite(vector[Y]) && std::isfinite(vector[Z]);
			}

			[[nodiscard]]
			static
			bool
			overlaps (const Vec3 & minimumA, const Vec3 & maximumA, const Vec3 & minimumB, const Vec3 & maximumB) noexcept
			{
				return minimumA[X] <= maximumB[X] && maximumA[X] >= minimumB[X] &&
					minimumA[Y] <= maximumB[Y] && maximumA[Y] >= minimumB[Y] &&
					minimumA[Z] <= maximumB[Z] && maximumA[Z] >= minimumB[Z];
			}

			static
			void
			triangleBounds (const Triangle< precision_t > & triangle, Vec3 & minimum, Vec3 & maximum) noexcept
			{
				for ( size_t axis = 0; axis < 3; ++axis )
				{
					minimum[axis] = std::min({triangle.pointA()[axis], triangle.pointB()[axis], triangle.pointC()[axis]});
					maximum[axis] = std::max({triangle.pointA()[axis], triangle.pointB()[axis], triangle.pointC()[axis]});
				}
			}

			[[nodiscard]]
			static
			precision_t
			halfArea (const Vec3 & minimum, const Vec3 & maximum) noexcept
			{
				const auto extent = maximum - minimum;

				return (extent[X] * extent[Y]) + (extent[Y] * extent[Z]) + (extent[Z] * extent[X]);
			}

			/**
			 * @brief One identifier per vertex, the same for the vertices of the same position (the lowest index).
			 */
			[[nodiscard]]
			static
			std::vector< uint32_t >
			weldedIdentifiers (std::span< const Vec3 > vertices) noexcept
			{
				std::vector< uint32_t > order(vertices.size());

				for ( uint32_t index = 0; index < order.size(); ++index )
				{
					order[index] = index;
				}

				std::ranges::sort(order, [&vertices] (uint32_t lhs, uint32_t rhs) {
					const auto & a = vertices[lhs];
					const auto & b = vertices[rhs];

					if ( a[X] != b[X] )
					{
						return a[X] < b[X];
					}

					if ( a[Y] != b[Y] )
					{
						return a[Y] < b[Y];
					}

					if ( a[Z] != b[Z] )
					{
						return a[Z] < b[Z];
					}

					return lhs < rhs;
				});

				std::vector< uint32_t > identifiers(vertices.size());

				for ( size_t position = 0; position < order.size(); ++position )
				{
					const auto index = order[position];

					/* Exact components (Vector::operator== has a tolerance, the sort above has none). */
					if ( position > 0 && samePosition(vertices[order[position - 1]], vertices[index]) )
					{
						identifiers[index] = identifiers[order[position - 1]];
					}
					else
					{
						identifiers[index] = index;
					}
				}

				return identifiers;
			}

			/**
			 * @brief Sets the active edge flags and the neighbours from the shared edges (by welded vertex).
			 */
			void
			computeActiveEdges (const std::vector< std::array< uint32_t, 3 > > & identifiers, precision_t activeEdgeCosine) noexcept
			{
				struct Edge final
				{
					uint64_t key;
					uint32_t triangle;
					uint32_t slot;
				};

				std::vector< Edge > edges;

				edges.reserve(identifiers.size() * 3);

				const auto keyOf = [] (uint32_t first, uint32_t second) {
					return (static_cast< uint64_t >(std::min(first, second)) << 32U) | std::max(first, second);
				};

				for ( uint32_t triangleIndex = 0; triangleIndex < identifiers.size(); ++triangleIndex )
				{
					const auto & [a, b, c] = identifiers[triangleIndex];

					/* Slot 0 = AB, 1 = BC, 2 = CA (the bit of its flag). */
					edges.push_back({keyOf(a, b), triangleIndex, 0});
					edges.push_back({keyOf(b, c), triangleIndex, 1});
					edges.push_back({keyOf(c, a), triangleIndex, 2});
				}

				std::ranges::sort(edges, [] (const Edge & lhs, const Edge & rhs) {
					return lhs.key != rhs.key ? lhs.key < rhs.key : lhs.triangle < rhs.triangle;
				});

				/* Every edge starts active and alone; the flat or concave shared ones are cleared, and those three
				 * triangles or more share. */
				m_activeEdges.assign(identifiers.size(), static_cast< uint8_t >(EdgeABActive | EdgeBCActive | EdgeCAActive));
				m_neighbours.assign(identifiers.size() * 3, NoNeighbour);

				/* Where an edge keeps its neighbour: three slots per triangle (AB, BC, CA). */
				const auto slotOf = [] (const Edge & edge) {
					return (static_cast< size_t >(edge.triangle) * 3U) + edge.slot;
				};

				const auto vertexOf = [this] (uint32_t triangleIndex, uint32_t slot) -> const Vec3 & {
					const auto & triangle = m_triangles[triangleIndex];

					switch ( slot )
					{
						case 0 :
							return triangle.pointA();

						case 1 :
							return triangle.pointB();

						default :
							return triangle.pointC();
					}
				};

				size_t begin = 0;

				while ( begin < edges.size() )
				{
					size_t end = begin + 1;

					while ( end < edges.size() && edges[end].key == edges[begin].key )
					{
						++end;
					}

					if ( end - begin == 2 )
					{
						const auto & edgeA = edges[begin];
						const auto & edgeB = edges[begin + 1];
						/* The corner of each triangle away from the edge: C for AB, A for BC, B for CA. */
						const uint32_t apexA = (edgeA.slot + 2U) % 3U;
						const uint32_t apexB = (edgeB.slot + 2U) % 3U;

						m_neighbours[slotOf(edgeA)] = edgeB.triangle | (apexB << NeighbourCornerShift);
						m_neighbours[slotOf(edgeB)] = edgeA.triangle | (apexA << NeighbourCornerShift);

						const InternalEdge::SharedEdge< precision_t > shared{
							.normal = m_normals[edgeA.triangle],
							.normalAcross = m_normals[edgeB.triangle],
							.onEdge = vertexOf(edgeA.triangle, edgeA.slot),
							.apexAcross = vertexOf(edgeB.triangle, apexB)
						};

						if ( !InternalEdge::isSharedEdgeActive(shared, activeEdgeCosine) )
						{
							m_activeEdges[edgeA.triangle] &= static_cast< uint8_t >(~(1U << edgeA.slot));
							m_activeEdges[edgeB.triangle] &= static_cast< uint8_t >(~(1U << edgeB.slot));
						}
					}
					else if ( end - begin > 2 )
					{
						/* Three triangles or more: no pair of faces to judge a contact normal between. */
						for ( size_t index = begin; index < end; ++index )
						{
							const auto & edge = edges[index];

							m_neighbours[slotOf(edge)] = SeveralNeighbours;
							m_activeEdges[edge.triangle] &= static_cast< uint8_t >(~(1U << edge.slot));
						}
					}

					begin = end;
				}
			}

			/**
			 * @brief Builds the hierarchy (iterative: a right range waits on a stack while the left one is built next, so a
			 * node's left child follows it) and puts the triangles in its leaf order.
			 */
			void
			buildHierarchy () noexcept
			{
				const auto count = static_cast< uint32_t >(m_triangles.size());

				std::vector< Vec3 > centroids(count);
				std::vector< uint32_t > order(count);

				for ( uint32_t index = 0; index < count; ++index )
				{
					const auto & triangle = m_triangles[index];

					centroids[index] = (triangle.pointA() + triangle.pointB() + triangle.pointC()) * (static_cast< precision_t >(1) / static_cast< precision_t >(3));
					order[index] = index;
				}

				struct Task final
				{
					uint32_t parent;
					uint32_t begin;
					uint32_t end;
					uint32_t depth;
				};

				constexpr auto NoParent = std::numeric_limits< uint32_t >::max();

				std::vector< Task > tasks;

				tasks.push_back({NoParent, 0, count, 0});
				m_nodes.reserve((2 * count / MaxLeafTriangles) + 1);

				while ( !tasks.empty() )
				{
					auto task = tasks.back();

					tasks.pop_back();

					while ( true )
					{
						const auto nodeIndex = static_cast< uint32_t >(m_nodes.size());

						m_nodes.emplace_back();

						if ( task.parent != NoParent )
						{
							m_nodes[task.parent].right = nodeIndex;
						}

						Vec3 lowest;
						Vec3 highest;
						Vec3 centroidLowest;
						Vec3 centroidHighest;

						for ( uint32_t position = task.begin; position < task.end; ++position )
						{
							Vec3 triangleLowest;
							Vec3 triangleHighest;

							triangleBounds(m_triangles[order[position]], triangleLowest, triangleHighest);

							const auto & centroid = centroids[order[position]];

							for ( size_t axis = 0; axis < 3; ++axis )
							{
								const bool first = position == task.begin;

								lowest[axis] = first ? triangleLowest[axis] : std::min(lowest[axis], triangleLowest[axis]);
								highest[axis] = first ? triangleHighest[axis] : std::max(highest[axis], triangleHighest[axis]);
								centroidLowest[axis] = first ? centroid[axis] : std::min(centroidLowest[axis], centroid[axis]);
								centroidHighest[axis] = first ? centroid[axis] : std::max(centroidHighest[axis], centroid[axis]);
							}
						}

						m_nodes[nodeIndex].minimum = lowest;
						m_nodes[nodeIndex].maximum = highest;

						const auto size = task.end - task.begin;
						const auto split = size <= MaxLeafTriangles || task.depth + 1 >= MaxDepth ? task.begin : this->splitPosition(centroids, order, task.begin, task.end, centroidLowest, centroidHighest);

						if ( split == task.begin )
						{
							m_nodes[nodeIndex].first = task.begin;
							m_nodes[nodeIndex].count = size;

							break;
						}

						tasks.push_back({nodeIndex, split, task.end, task.depth + 1});
						task = {NoParent, task.begin, split, task.depth + 1};
					}
				}

				/* The triangles in the leaves' order: a leaf's range indexes them directly. A neighbour is named by the
				 * place its triangle takes. */
				std::vector< uint32_t > placeOf(count);

				for ( uint32_t position = 0; position < count; ++position )
				{
					placeOf[order[position]] = position;
				}

				std::vector< Triangle< precision_t > > triangles;
				std::vector< Vec3 > normals;
				std::vector< uint8_t > activeEdges;
				std::vector< uint32_t > neighbours;

				triangles.reserve(count);
				normals.reserve(count);
				activeEdges.reserve(count);
				neighbours.reserve(static_cast< size_t >(count) * 3U);

				for ( const auto index : order )
				{
					triangles.push_back(m_triangles[index]);
					normals.push_back(m_normals[index]);
					activeEdges.push_back(m_activeEdges[index]);

					for ( uint32_t edge = 0; edge < 3U; ++edge )
					{
						auto packed = this->packedNeighbour(index, edge);

						if ( packed < SeveralNeighbours )
						{
							packed = placeOf[packed & NeighbourIndexMask] | (packed & ~NeighbourIndexMask);
						}

						neighbours.push_back(packed);
					}
				}

				m_triangles = std::move(triangles);
				m_normals = std::move(normals);
				m_activeEdges = std::move(activeEdges);
				m_neighbours = std::move(neighbours);
				m_minimum = m_nodes.front().minimum;
				m_maximum = m_nodes.front().maximum;
			}

			/**
			 * @brief Splits a range by the surface area heuristic on its longest centroid axis; falls back to the median
			 * when no bin boundary separates it. Answers `begin` to make a leaf (the split costs more than the leaf).
			 */
			[[nodiscard]]
			uint32_t
			splitPosition (const std::vector< Vec3 > & centroids, std::vector< uint32_t > & order, uint32_t begin, uint32_t end, const Vec3 & centroidLowest, const Vec3 & centroidHighest) const noexcept
			{
				const auto extent = centroidHighest - centroidLowest;
				size_t axis = 0;

				if ( extent[Y] > extent[axis] )
				{
					axis = 1;
				}

				if ( extent[Z] > extent[axis] )
				{
					axis = 2;
				}

				const auto middle = begin + ((end - begin) / 2);

				/* All the centroids in one point: the median of the order (the triangles overlap). */
				if ( !(extent[axis] > 0) )
				{
					return middle;
				}

				struct Bin final
				{
					Vec3 lowest;
					Vec3 highest;
					uint32_t count{0};
				};

				std::array< Bin, Bins > bins{};
				const auto scale = static_cast< precision_t >(Bins) / extent[axis];
				const auto binOf = [&] (uint32_t triangleIndex) {
					const auto bin = static_cast< size_t >((centroids[triangleIndex][axis] - centroidLowest[axis]) * scale);

					return std::min(bin, Bins - 1);
				};

				for ( uint32_t position = begin; position < end; ++position )
				{
					auto & bin = bins[binOf(order[position])];
					Vec3 triangleLowest;
					Vec3 triangleHighest;

					triangleBounds(m_triangles[order[position]], triangleLowest, triangleHighest);

					for ( size_t component = 0; component < 3; ++component )
					{
						bin.lowest[component] = bin.count == 0 ? triangleLowest[component] : std::min(bin.lowest[component], triangleLowest[component]);
						bin.highest[component] = bin.count == 0 ? triangleHighest[component] : std::max(bin.highest[component], triangleHighest[component]);
					}

					++bin.count;
				}

				/* The cost of each boundary: the areas and counts on its two sides. */
				std::array< precision_t, Bins - 1 > leftCost{};
				Vec3 lowest;
				Vec3 highest;
				uint32_t leftCount = 0;

				for ( size_t boundary = 0; boundary + 1 < Bins; ++boundary )
				{
					const auto & bin = bins[boundary];

					if ( bin.count > 0 )
					{
						for ( size_t component = 0; component < 3; ++component )
						{
							lowest[component] = leftCount == 0 ? bin.lowest[component] : std::min(lowest[component], bin.lowest[component]);
							highest[component] = leftCount == 0 ? bin.highest[component] : std::max(highest[component], bin.highest[component]);
						}

						leftCount += bin.count;
					}

					leftCost[boundary] = leftCount == 0 ? 0 : halfArea(lowest, highest) * static_cast< precision_t >(leftCount);
				}

				auto bestCost = std::numeric_limits< precision_t >::max();
				size_t bestBoundary = Bins;
				uint32_t rightCount = 0;

				for ( size_t boundary = Bins - 1; boundary > 0; --boundary )
				{
					const auto & bin = bins[boundary];

					if ( bin.count > 0 )
					{
						for ( size_t component = 0; component < 3; ++component )
						{
							lowest[component] = rightCount == 0 ? bin.lowest[component] : std::min(lowest[component], bin.lowest[component]);
							highest[component] = rightCount == 0 ? bin.highest[component] : std::max(highest[component], bin.highest[component]);
						}

						rightCount += bin.count;
					}

					const auto leftTriangles = (end - begin) - rightCount;

					if ( rightCount == 0 || leftTriangles == 0 )
					{
						continue;
					}

					const auto cost = leftCost[boundary - 1] + (halfArea(lowest, highest) * static_cast< precision_t >(rightCount));

					if ( cost < bestCost )
					{
						bestCost = cost;
						bestBoundary = boundary;
					}
				}

				if ( bestBoundary == Bins )
				{
					/* NOTE: A full sort on (centroid, triangle), never std::nth_element: the mesh keeps its triangles in leaf
					 * order, and nth_element leaves each half in an order of its standard library's choosing, even with a
					 * total comparator. Reached only when no bin boundary has a finite cost. */
					std::sort(order.begin() + begin, order.begin() + end, [&centroids, axis] (uint32_t lhs, uint32_t rhs) {
						if ( centroids[lhs][axis] < centroids[rhs][axis] )
						{
							return true;
						}

						if ( centroids[rhs][axis] < centroids[lhs][axis] )
						{
							return false;
						}

						return lhs < rhs;
					});

					return middle;
				}

				const auto partition = std::stable_partition(order.begin() + begin, order.begin() + end, [&binOf, bestBoundary] (uint32_t triangleIndex) {
					return binOf(triangleIndex) < bestBoundary;
				});

				return static_cast< uint32_t >(partition - order.begin());
			}

			std::vector< Triangle< precision_t > > m_triangles;
			std::vector< Vec3 > m_normals;
			std::vector< uint8_t > m_activeEdges;
			/* Three slots per triangle (its edges AB, BC, CA): the triangle across with its far corner (packed),
			 * NoNeighbour or SeveralNeighbours. */
			std::vector< uint32_t > m_neighbours;
			std::vector< Node > m_nodes;
			Vec3 m_minimum;
			Vec3 m_maximum;
	};
}
