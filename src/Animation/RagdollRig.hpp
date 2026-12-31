/*
 * src/Animation/RagdollRig.hpp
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
#include <compare> // IWYU pragma: keep (the order of two pairs: asked for by one of the files that read this one, not by the other)
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Joint.hpp"
#include "JointPose.hpp"
#include "Math/Base.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/Contacts/BoxBox.hpp"
#include "Math/Space3D/Contacts/CapsuleBox.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Contacts/RoundShapes.hpp"
#include "Math/Space3D/OrientedBox.hpp"
#include "Math/Space3D/Point.hpp"
#include "Math/Vector.hpp"
#include "Skeleton.hpp"
#include "SkeletonRig.hpp"
#include "Skin.hpp"
#include "StaticVector.hpp"
#include "VertexFactory/Shape.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief A vertex of a skinned mesh, and the joint it follows the most.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct BoundVertex final
	{
		/** @brief Where it is, seen from the joint. */
		Math::Vector< 3, precision_t > position;
		/** @brief The joint, in the skeleton. */
		size_t joint{0};
	};

	/**
	 * @brief Adds the vertices of a skinned mesh to a list: several meshes may make one character.
	 * @param shape The mesh. A vertex that follows no joint is left out.
	 * @param skin Its skin.
	 * @param vertices The list.
	 */
	template< typename precision_t, typename index_t >
	requires (std::is_floating_point_v< precision_t >)
	void
	appendBoundVertices (const VertexFactory::Shape< precision_t, index_t > & shape, const Skin< precision_t > & skin, std::vector< BoundVertex< precision_t > > & vertices) noexcept
	{
		const auto count = shape.vertices().size();

		vertices.reserve(vertices.size() + count);

		for ( size_t index = 0; index < count; ++index )
		{
			const auto & influences = shape.vertexInfluences(static_cast< index_t >(index));
			const auto & weights = shape.vertexWeights(static_cast< index_t >(index));

			auto heaviest = int32_t{-1};
			auto most = precision_t{0};

			for ( size_t slot = 0; slot < 4; ++slot )
			{
				if ( influences[slot] >= 0 && weights[slot] > most )
				{
					heaviest = influences[slot];
					most = weights[slot];
				}
			}

			/* NOTE: The skin comes from a file as the influences do: neither is trusted to be within the other. */
			if ( heaviest < 0 || std::cmp_greater_equal(heaviest, std::min(skin.jointCount(), skin.inverseBindMatrices().size())) )
			{
				continue;
			}

			const auto local = static_cast< size_t >(heaviest);
			const auto joint = skin.skeletonJointIndex(local);

			if ( joint < 0 )
			{
				continue;
			}

			const auto & place = shape.vertices()[index].position();
			const auto bound = skin.inverseBindMatrix(local) * Math::Vector< 4, precision_t >{place[Math::X], place[Math::Y], place[Math::Z], precision_t{1}};

			vertices.push_back({.position = {bound[Math::X], bound[Math::Y], bound[Math::Z]}, .joint = static_cast< size_t >(joint)});
		}
	}

	/** @brief What the body of a part looks like to the physics. */
	enum class PartForm : uint8_t
	{
		/** @brief Round, along its longest side: a limb, a back, which lies across, a foot. */
		Capsule,
		/** @brief Flat: a shield, an open hand. */
		Box
	};

	/**
	 * @brief The shape of a part: along the axes of its body, +Y being its length, from the joint it turns about.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct PartShape final
	{
		/** @brief Its centre, in the units of the skeleton. */
		Math::Vector< 3, precision_t > centre;
		/** @brief Half its width, half its length, half its depth, in the same units. The two shortest of a capsule are its radius. */
		Math::Vector< 3, precision_t > halfSizes;
		PartForm form{PartForm::Capsule};

		/**
		 * @brief Returns the radius of a capsule.
		 * @return precision_t
		 */
		[[nodiscard]]
		precision_t
		radius () const noexcept
		{
			return std::min({halfSizes[Math::X], halfSizes[Math::Y], halfSizes[Math::Z]});
		}

		/**
		 * @brief Returns where the round end of a capsule is, seen from its centre. The other one is opposite.
		 * @return Math::Vector< 3, precision_t > Null for a ball.
		 */
		[[nodiscard]]
		Math::Vector< 3, precision_t >
		toEnd () const noexcept
		{
			const auto thin = this->radius();

			return {halfSizes[Math::X] - thin, halfSizes[Math::Y] - thin, halfSizes[Math::Z] - thin};
		}
	};

	/**
	 * @brief How a part turns about its joint, seen from the part it hangs from.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct PartRange final
	{
		/** @brief The orientation of its body in the one it hangs from, where the angles are 0: the limb straight, the part in the middle of its cone. */
		Math::Quaternion< precision_t > rest;
		/** @brief What it turns about, along the axes of its body: the hinge of a knee, else its length. Of unit length. */
		Math::Vector< 3, precision_t > axis{0, 1, 0};
		/** @brief Whether it only folds, as a knee or an elbow does. */
		bool isHinge{false};
		/** @brief The least and the most a hinge folds, in radians. */
		precision_t leastFold{0};
		precision_t mostFold{0};
		/** @brief How far it leans to any side, in radians. */
		precision_t swing{0};
		/** @brief How far it turns about its length to each side, in radians. */
		precision_t twist{0};
	};

	/**
	 * @brief A part of a character the physics can move, found in a skeleton.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct RagdollPart final
	{
		/** @brief The joint its body is put on: the body turns about it. */
		size_t joint{0};
		/** @brief The part it hangs from, before it in the list. The first one hangs from nothing, and names itself. */
		size_t parent{0};
		/** @brief Its share of the weight of the whole, over 0 and up to 1. */
		precision_t mass{0};
		/** @brief The orientation of its body, seen from its joint. */
		Math::Quaternion< precision_t > turn;
		PartShape< precision_t > shape;
		PartRange< precision_t > range;
	};

	/**
	 * @brief Where the body of a part is.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct PartPlace final
	{
		/** @brief Where its joint is. */
		Math::Vector< 3, precision_t > position;
		/** @brief The orientation of the body. Of unit length. */
		Math::Quaternion< precision_t > rotation;
	};

	/**
	 * @brief The bodies the physics moves a character with, once it is left to fall: their sizes measured on its meshes, and how far each one turns.
	 *
	 * Each body is put on a joint and turns about it. The joints between two bodies (a finger, a vertebra) keep the pose they had.
	 *
	 * @note Immutable: shared by every character of the same meshes.
	 * @note Unreal Engine 5: the Physics Asset, made in its editor from the same measure. Unity: the Ragdoll Wizard, whose eleven bodies are given by hand.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class RagdollRig final
	{
		public:

			using Vector = Math::Vector< 3, precision_t >;
			using Rotation = Math::Quaternion< precision_t >;
			using Pose = JointPose< precision_t >;
			using Part = RagdollPart< precision_t >;
			using Place = PartPlace< precision_t >;
			using Vertex = BoundVertex< precision_t >;

			/** @brief The most parts a character may have: fifteen or so for a human. */
			static constexpr size_t MaxParts{24};

			/** @brief Two parts, the first one before the second one in the list. */
			struct Pair final
			{
				size_t first{0};
				size_t second{0};
			};

			/**
			 * @brief Finds the parts of a description in a skeleton, and measures them.
			 * @param skeleton The skeleton. Its bind pose stands on the ground, at the height 0, and faces +Z.
			 * @param description What its joints and its parts are.
			 * @param vertices The vertices of the character, without what it holds.
			 * @param fault Receives what is wrong, for a person to read. Left alone when nothing is.
			 * @return std::optional< RagdollRig > Nothing when the skeleton or its description is refused (SkeletonRig::build()), without a part or with more
			 * than MaxParts, when a joint is missing or named twice, when a part but the pelvis hangs from no other, when a weight or a size is not above 0,
			 * when an angle is out of its range, or when no vertex tells the size of a part that is not held and that no other goes on with.
			 */
			[[nodiscard]]
			static
			std::optional< RagdollRig >
			build (const Skeleton< precision_t > & skeleton, const SkeletonDescription & description, std::span< const Vertex > vertices, std::string & fault) noexcept
			{
				const auto rig = SkeletonRig< precision_t >::build(skeleton, description, fault);

				if ( !rig.has_value() )
				{
					return std::nullopt;
				}

				if ( description.parts.empty() || description.parts.size() > MaxParts )
				{
					fault = "a body is described with 1 to " + std::to_string(MaxParts) + " parts, not " + std::to_string(description.parts.size());

					return std::nullopt;
				}

				std::vector< Pose > bind(skeleton.jointCount());
				sampleBindPose(skeleton, std::span< Pose >{bind});

				const Source source{.skeleton = &skeleton, .rig = &*rig, .bind = std::span< const Pose >{bind}};

				RagdollRig made;
				made.m_jointCount = skeleton.jointCount();

				Descriptions ordered;

				if ( !made.findParts(source, description, vertices, ordered, fault) )
				{
					return std::nullopt;
				}

				const auto clouds = made.shareVertices(source, vertices);

				/* NOTE: The last one first: a part the meshes hardly show takes its thickness from the one that goes on with it. */
				for ( auto index = made.m_parts.size(); index-- > 0; )
				{
					if ( !made.measure(source, *ordered[index], clouds[index], index, fault) )
					{
						return std::nullopt;
					}
				}

				/* NOTE: The range of a part is told in the axes of the one it hangs from: once all of them are known. */
				for ( size_t index = 1; index < made.m_parts.size(); ++index )
				{
					if ( !made.setRange(source, *ordered[index], index, fault) )
					{
						return std::nullopt;
					}
				}

				made.findTouching(source);
				made.measureGyration(source);

				return made;
			}

			/**
			 * @brief Returns the parts, each one after the one it hangs from. The first one is the pelvis.
			 * @return std::span< const Part > One or more.
			 */
			[[nodiscard]]
			std::span< const Part >
			parts () const noexcept
			{
				return std::span{m_parts};
			}

			/**
			 * @brief Returns the parts whose bodies touch as the character stands in its bind pose, but for those that hang from one another: two thighs, a hand
			 * and a hip. The physics leaves them through each other, or it would push them away for ever.
			 * @return std::span< const Pair >
			 */
			[[nodiscard]]
			std::span< const Pair >
			touching () const noexcept
			{
				return std::span{m_touching};
			}

			/**
			 * @brief Returns how far from its centre of mass the character has its weight, in its bind pose: its radius of gyration, each part counted as a point.
			 * @note What tells a man from a fox when the physics needs a length: about 0.45 m for a man, arms open.
			 * @return precision_t In the units of the skeleton. 0 for a single part.
			 */
			[[nodiscard]]
			precision_t
			gyration () const noexcept
			{
				return m_gyration;
			}

			/**
			 * @brief Returns how many joints the skeleton it was built from has: a pose of another size is not of that skeleton.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			jointCount () const noexcept
			{
				return m_jointCount;
			}

			/**
			 * @brief Returns where the body of a part is in a pose.
			 * @param skeleton The skeleton it was built from.
			 * @param pose The pose, one element per joint.
			 * @param index The part.
			 * @pre `pose` holds every joint of the skeleton, `index` is one of the parts.
			 * @return Place In the character, in the units of the skeleton.
			 */
			[[nodiscard]]
			Place
			placeOf (const Skeleton< precision_t > & skeleton, std::span< const Pose > pose, size_t index) const noexcept
			{
				const auto & part = m_parts[index];
				const auto joint = jointInCharacter(skeleton, pose, part.joint);

				return {.position = joint.translation, .rotation = (joint.rotation * part.turn).normalized()};
			}

			/**
			 * @brief Puts a pose where the bodies are.
			 *
			 * The pelvis takes the place of its body. The others take the orientation of theirs alone: a joint the physics opens by a hair never stretches the mesh.
			 *
			 * @param skeleton The skeleton it was built from.
			 * @param places Where the bodies are in the character, in the units of the skeleton, one for each part.
			 * @param pose The pose. The joints without a body are left alone.
			 * @return bool False, nothing changed, when a size is not the one of the parts, or of the skeleton.
			 */
			[[nodiscard]]
			bool
			pose (const Skeleton< precision_t > & skeleton, std::span< const Place > places, std::span< Pose > pose) const noexcept
			{
				if ( places.size() != m_parts.size() || pose.size() != m_jointCount || skeleton.jointCount() != m_jointCount )
				{
					return false;
				}

				for ( size_t index = 0; index < m_parts.size(); ++index )
				{
					const auto & part = m_parts[index];
					const auto & place = places[index];
					const auto parent = parentOf(skeleton, std::span< const Pose >{pose}, part.joint);
					const auto toParent = parent.rotation.normalized().conjugated();
					auto & joint = pose[part.joint];

					joint.rotation = (toParent * (place.rotation * part.turn.conjugated())).normalized();

					if ( index == 0 )
					{
						const auto seen = toParent * (place.position - parent.translation);

						/* NOTE: What a scale of 0 flattens has no place to take. */
						for ( auto axis : {Math::X, Math::Y, Math::Z} )
						{
							if ( parent.scale[axis] != precision_t{0} )
							{
								joint.translation[axis] = seen[axis] / parent.scale[axis];
							}
						}
					}
				}

				return true;
			}

		private:

			/** @brief The description of each part, in the order of the parts. */
			using Descriptions = StaticVector< const BodyPartDescription *, MaxParts >;

			/** @brief The vertices of a part, in the character in its bind pose, seen from the joint of the part. */
			using Cloud = std::vector< Vector >;

			/** @brief What the parts are found in. */
			struct Source final
			{
				const Skeleton< precision_t > * skeleton{nullptr};
				const SkeletonRig< precision_t > * rig{nullptr};
				std::span< const Pose > bind;
			};

			RagdollRig () noexcept = default;

			/**
			 * @brief Returns the transform of the parent of a joint in the character.
			 * @param skeleton The skeleton.
			 * @param pose The pose.
			 * @param joint The joint.
			 * @return Pose The identity for a joint without a parent.
			 */
			[[nodiscard]]
			static
			Pose
			parentOf (const Skeleton< precision_t > & skeleton, std::span< const Pose > pose, size_t joint) noexcept
			{
				const auto parentIndex = skeleton.joint(joint).parentIndex;

				return parentIndex != NoParent ? jointInCharacter(skeleton, pose, static_cast< size_t >(parentIndex)) : Pose{};
			}

			/**
			 * @brief Returns the part a joint belongs to: its own, else the one of the nearest joint it hangs from.
			 * @param skeleton The skeleton.
			 * @param joint The joint.
			 * @return std::optional< size_t > Nothing above the first part.
			 */
			[[nodiscard]]
			std::optional< size_t >
			partOver (const Skeleton< precision_t > & skeleton, int32_t joint) const noexcept
			{
				/* NOTE: A parent comes before its child (isValid()): the walk up ends. */
				for ( ; joint != NoParent; joint = skeleton.joint(static_cast< size_t >(joint)).parentIndex )
				{
					const auto it = std::ranges::find_if(m_parts, [joint] (const auto & part) {
						return std::cmp_equal(part.joint, joint);
					});

					if ( it != m_parts.end() )
					{
						return static_cast< size_t >(std::distance(m_parts.begin(), it));
					}
				}

				return std::nullopt;
			}

			/**
			 * @brief Returns whether a vertex follows a joint, or one that hangs from it.
			 * @param skeleton The skeleton.
			 * @param vertices The vertices.
			 * @param joint The joint.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isFollowed (const Skeleton< precision_t > & skeleton, std::span< const Vertex > vertices, int32_t joint) noexcept
			{
				/* NOTE: A parent comes before its child: one pass is enough. */
				std::vector< bool > isBelow(skeleton.jointCount(), false);

				for ( auto index = static_cast< size_t >(joint); index < isBelow.size(); ++index )
				{
					const auto parentIndex = skeleton.joint(index).parentIndex;

					isBelow[index] = std::cmp_equal(index, joint) || (parentIndex != NoParent && isBelow[static_cast< size_t >(parentIndex)]);
				}

				return std::ranges::any_of(vertices, [&isBelow] (const auto & vertex) {
					return vertex.joint < isBelow.size() && isBelow[vertex.joint];
				});
			}

			/**
			 * @brief Finds the joint of each part, and the part it hangs from.
			 * @param source What they are found in.
			 * @param description The description.
			 * @param vertices The vertices: what is held is no part without any.
			 * @param ordered Receives the description of each part.
			 * @param fault Receives what is wrong.
			 * @return bool False when something is.
			 */
			[[nodiscard]]
			bool
			findParts (const Source & source, const SkeletonDescription & description, std::span< const Vertex > vertices, Descriptions & ordered, std::string & fault) noexcept
			{
				/* NOTE: A parent comes before its child in a skeleton: in the order of the joints, every part comes after the one it hangs from. */
				std::vector< std::pair< size_t, const BodyPartDescription * > > found;
				precision_t whole{0};

				found.reserve(description.parts.size());

				for ( const auto & part : description.parts )
				{
					const auto joint = source.skeleton->findJoint(part.joint);

					if ( joint == NoParent )
					{
						fault = "no joint is named '" + part.joint + "' (a part of the body)";

						return false;
					}

					/* NOTE: Written so that a value that is no number is refused. */
					const auto isSized = part.mass > 0.0F && std::isfinite(part.mass) && part.thickness > 0.0F && std::isfinite(part.thickness) && part.length > 0.0F && std::isfinite(part.length);

					if ( !isSized )
					{
						fault = "the weight, the thickness and the length of '" + part.joint + "' are not all above 0";

						return false;
					}

					if ( part.isHeld && !isFollowed(*source.skeleton, vertices, joint) )
					{
						continue;
					}

					found.emplace_back(static_cast< size_t >(joint), &part);
					whole += static_cast< precision_t >(part.mass);
				}

				std::ranges::sort(found, {}, &std::pair< size_t, const BodyPartDescription * >::first);

				for ( const auto & [joint, part] : found )
				{
					const auto parent = this->partOver(*source.skeleton, static_cast< int32_t >(joint));
					const auto isFirst = m_parts.empty();

					if ( parent.has_value() && m_parts[*parent].joint == joint )
					{
						fault = "'" + part->joint + "' is two parts of the body";

						return false;
					}

					if ( isFirst ? joint != source.rig->pelvis() : !parent.has_value() )
					{
						fault = isFirst ? "the pelvis is no part of the body, which hangs from it" : "'" + part->joint + "' does not hang from the pelvis";

						return false;
					}

					/* NOTE: Never full: the count is checked by build(). */
					m_parts.push_back({.joint = joint, .parent = parent.value_or(0), .mass = static_cast< precision_t >(part->mass) / whole, .turn = {}, .shape = {}, .range = {}});
					ordered.push_back(part);
				}

				return true;
			}

			/**
			 * @brief Gives each vertex to the part it follows.
			 * @param source What the parts were found in.
			 * @param vertices The vertices. One of no joint of the skeleton, of no part, or that is nowhere, is left out.
			 * @return std::vector< Cloud > One for each part.
			 */
			[[nodiscard]]
			std::vector< Cloud >
			shareVertices (const Source & source, std::span< const Vertex > vertices) const noexcept
			{
				std::vector< Pose > joints;
				std::vector< std::optional< size_t > > owners;

				joints.reserve(m_jointCount);
				owners.reserve(m_jointCount);

				for ( size_t index = 0; index < m_jointCount; ++index )
				{
					joints.push_back(jointInCharacter(*source.skeleton, source.bind, index));
					owners.push_back(this->partOver(*source.skeleton, static_cast< int32_t >(index)));
				}

				std::vector< Cloud > clouds(m_parts.size());

				for ( const auto & vertex : vertices )
				{
					const auto owner = vertex.joint < m_jointCount ? owners[vertex.joint] : std::nullopt;

					if ( !owner.has_value() )
					{
						continue;
					}

					const auto & joint = joints[vertex.joint];
					const auto place = (joint.rotation * (vertex.position * joint.scale)) + joint.translation - joints[m_parts[*owner].joint].translation;

					if ( std::isfinite(place[Math::X]) && std::isfinite(place[Math::Y]) && std::isfinite(place[Math::Z]) )
					{
						clouds[*owner].push_back(place);
					}
				}

				return clouds;
			}

			/**
			 * @brief Returns whether a part begins a leg or an arm.
			 * @param rig The joints of the skeleton.
			 * @param joint The joint of the part.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isLimb (const SkeletonRig< precision_t > & rig, size_t joint) noexcept
			{
				const auto begins = [joint] (const auto & limb) {
					return limb.limb.upper == joint;
				};

				return std::ranges::any_of(rig.legs(), begins) || std::ranges::any_of(rig.arms(), begins);
			}

			/**
			 * @brief Returns the part that goes on with another one, the back before a leg or an arm.
			 * @param source What the parts were found in.
			 * @param index The part.
			 * @return const Part * Null for the end of a limb, of the back, of the tail.
			 */
			[[nodiscard]]
			const Part *
			nextOf (const Source & source, size_t index) const noexcept
			{
				const auto rank = [&source] (const Part & hanging) {
					return std::pair{!isLimb(*source.rig, hanging.joint), hanging.mass};
				};

				const Part * next = nullptr;

				for ( size_t other = index + 1; other < m_parts.size(); ++other )
				{
					const auto & candidate = m_parts[other];

					if ( candidate.parent == index && (next == nullptr || rank(candidate) > rank(*next)) )
					{
						next = &candidate;
					}
				}

				return next;
			}

			/**
			 * @brief Returns the length of a part in the character: which way it goes from its joint.
			 *
			 * To the part that goes on with it. Else to the middle of its vertices: a head, a hand. A foot lies flat.
			 *
			 * @param source What the parts were found in.
			 * @param cloud The vertices of the part.
			 * @param index The part.
			 * @return Vector Of unit length.
			 */
			[[nodiscard]]
			Vector
			lengthOf (const Source & source, const Cloud & cloud, size_t index) const noexcept
			{
				const auto & part = m_parts[index];
				const auto from = jointInCharacter(*source.skeleton, source.bind, part.joint).translation;
				const auto * next = this->nextOf(source, index);

				Vector way;

				if ( next != nullptr )
				{
					way = jointInCharacter(*source.skeleton, source.bind, next->joint).translation - from;
				}
				else
				{
					for ( const auto & place : cloud )
					{
						way += place / static_cast< precision_t >(cloud.size());
					}
				}

				const auto isFoot = std::ranges::any_of(source.rig->legs(), [&part] (const auto & leg) {
					return leg.limb.end == part.joint;
				});

				if ( isFoot )
				{
					const auto reach = way.length();

					way[Math::Y] = precision_t{0};

					/* NOTE: The paw of an animal goes straight down from its joint: it points ahead. */
					if ( way.length() < reach * static_cast< precision_t >(0.2) )
					{
						way = {0, 0, 1};
					}
				}

				return way.length() > precision_t{0} ? way.normalized() : Vector{0, 1, 0};
			}

			/**
			 * @brief Returns the axes of a body whose length is known: its width goes across the character, or ahead for a part that goes across it.
			 * @param length The length, in the character.
			 * @return Rotation
			 */
			[[nodiscard]]
			static
			Rotation
			axesAlong (const Vector & length) noexcept
			{
				/* NOTE: Under 18 degrees between the two, across is no width any more. */
				const auto isAcross = std::abs(length[Math::X]) > static_cast< precision_t >(0.95);
				const auto aside = isAcross ? Vector{0, 0, 1} : Vector{1, 0, 0};
				const auto width = (aside - (length * Vector::dotProduct(aside, length))).normalized();

				return Rotation{Math::Matrix< 3, precision_t >{width, length, Vector::crossProduct(width, length)}}.normalized();
			}

			/** @brief What holds most of the values of a list. */
			struct Extent final
			{
				precision_t least{0};
				precision_t most{0};
			};

			/**
			 * @brief Returns between which values most of a list is: a buckle, a strap or a lock of hair makes no part any larger.
			 * @param values The values. Their order changes.
			 * @pre `values` is not empty.
			 * @return Extent
			 */
			[[nodiscard]]
			static
			Extent
			extentOf (std::vector< precision_t > & values) noexcept
			{
				/* NOTE: One vertex of 25 is left out on each side. */
				const auto left = values.size() / 25;
				const auto at = [&values] (size_t rank) {
					const auto it = std::next(values.begin(), static_cast< std::ptrdiff_t >(rank));

					std::ranges::nth_element(values, it);

					return *it;
				};

				return {.least = at(left), .most = at(values.size() - 1 - left)};
			}

			/**
			 * @brief Measures a part the meshes hardly show, from its joint to the part that goes on with it and as thick as that one.
			 *
			 * The skin of a thigh or of a tail may follow the joints before and after it, and none of it its own.
			 *
			 * @param source What the parts were found in.
			 * @param description What the part is.
			 * @param cloud Its vertices.
			 * @param index The part. The ones after it are measured.
			 * @return bool False, nothing changed, when its vertices tell its size, and when no part goes on with it.
			 */
			[[nodiscard]]
			bool
			measureByTheNext (const Source & source, const BodyPartDescription & description, const Cloud & cloud, size_t index) noexcept
			{
				const auto * next = this->nextOf(source, index);

				if ( next == nullptr )
				{
					return false;
				}

				auto & part = m_parts[index];
				const auto way = jointInCharacter(*source.skeleton, source.bind, next->joint).translation - jointInCharacter(*source.skeleton, source.bind, part.joint).translation;
				const auto reach = way.length();

				if ( !(reach > precision_t{0}) )
				{
					return false;
				}

				std::vector< precision_t > along;
				along.reserve(cloud.size());

				for ( const auto & place : cloud )
				{
					along.push_back(Vector::dotProduct(place, way) / reach);
				}

				if ( !along.empty() )
				{
					const auto [least, most] = std::ranges::minmax(along);

					/* NOTE: A quarter of the way: a thigh whose skin is its knee alone tells no size. */
					if ( most - least >= reach * static_cast< precision_t >(0.25) )
					{
						return false;
					}
				}

				const auto half = reach * static_cast< precision_t >(0.5);
				const auto halfLength = half * static_cast< precision_t >(description.length);
				const auto radius = std::min(std::min(next->shape.halfSizes[Math::X], next->shape.halfSizes[Math::Z]) * static_cast< precision_t >(description.thickness), halfLength);

				part.turn = this->turnOf(source, cloud, index);
				part.shape = {.centre = {precision_t{0}, half, precision_t{0}}, .halfSizes = {radius, halfLength, radius}, .form = PartForm::Capsule};

				return true;
			}

			/**
			 * @brief Returns the orientation of the body of a part, seen from its joint.
			 * @param source What the parts were found in.
			 * @param cloud The vertices of the part.
			 * @param index The part.
			 * @return Rotation
			 */
			[[nodiscard]]
			Rotation
			turnOf (const Source & source, const Cloud & cloud, size_t index) const noexcept
			{
				return (jointInCharacter(*source.skeleton, source.bind, m_parts[index].joint).rotation.normalized().conjugated() * axesAlong(this->lengthOf(source, cloud, index))).normalized();
			}

			/**
			 * @brief Measures a part.
			 * @param source What the parts were found in.
			 * @param description What the part is.
			 * @param cloud Its vertices.
			 * @param index The part.
			 * @param fault Receives what is wrong.
			 * @return bool False when something is.
			 */
			[[nodiscard]]
			bool
			measure (const Source & source, const BodyPartDescription & description, const Cloud & cloud, size_t index, std::string & fault) noexcept
			{
				if ( this->measureByTheNext(source, description, cloud, index) )
				{
					return true;
				}

				if ( cloud.empty() )
				{
					fault = "no vertex follows '" + description.joint + "', whose size cannot be told";

					return false;
				}

				auto & part = m_parts[index];
				const auto toCharacter = axesAlong(this->lengthOf(source, cloud, index));
				const auto toBody = toCharacter.conjugated();

				part.turn = this->turnOf(source, cloud, index);

				std::array< std::vector< precision_t >, 3 > sides;

				for ( auto & side : sides )
				{
					side.reserve(cloud.size());
				}

				auto & [width, length, depth] = sides;

				for ( const auto & place : cloud )
				{
					const auto seen = toBody * place;

					width.push_back(seen[Math::X]);
					length.push_back(seen[Math::Y]);
					depth.push_back(seen[Math::Z]);
				}

				const auto across = extentOf(width);
				const auto along = extentOf(length);
				const auto through = extentOf(depth);
				const auto half = static_cast< precision_t >(0.5);

				part.shape.centre = {(across.least + across.most) * half, (along.least + along.most) * half, (through.least + through.most) * half};

				Vector halfSizes{
					(across.most - across.least) * half * static_cast< precision_t >(description.thickness),
					(along.most - along.least) * half * static_cast< precision_t >(description.length),
					(through.most - through.least) * half * static_cast< precision_t >(description.thickness)
				};

				const auto largest = std::max({halfSizes[Math::X], halfSizes[Math::Y], halfSizes[Math::Z]});

				if ( !(largest > precision_t{0}) || !std::isfinite(largest) )
				{
					fault = "the vertices that follow '" + description.joint + "' are all at one point, its size cannot be told";

					return false;
				}

				/* NOTE: A part cut out of a sheet still has a thickness: a body without one goes through the ground. */
				const auto thinnest = largest * static_cast< precision_t >(0.05);

				for ( auto axis : {Math::X, Math::Y, Math::Z} )
				{
					halfSizes[axis] = std::max(halfSizes[axis], thinnest);
				}

				part.shape.halfSizes = halfSizes;
				part.shape.form = PartForm::Box;

				/* NOTE: What is round slides on what it falls on. The contact of two boxes jumps from one face to the next: a foot caught in a heap was
				 * struck every few steps, and nothing fell asleep. */
				std::array< size_t, 3 > axes{Math::X, Math::Y, Math::Z};
				std::ranges::stable_sort(axes, {}, [&halfSizes] (size_t axis) {
					return halfSizes[axis];
				});

				const auto [thin, thick, longest] = axes;

				if ( halfSizes[thin] >= halfSizes[thick] * static_cast< precision_t >(0.4) )
				{
					const auto radius = (halfSizes[thin] + halfSizes[thick]) * half;

					part.shape.halfSizes[thin] = radius;
					part.shape.halfSizes[thick] = radius;
					part.shape.form = PartForm::Capsule;
				}

				return true;
			}

			/** @brief What folds in the middle of a limb, in the character in its bind pose. */
			struct Fold final
			{
				/** @brief What the lower bone turns about to fold. */
				Vector hinge;
				/** @brief How far it is folded already, in radians. */
				precision_t folded{0};
				precision_t least{0};
				precision_t most{0};
			};

			/**
			 * @brief Returns how a part folds.
			 * @param source What the parts were found in.
			 * @param joint The joint of the part.
			 * @return std::optional< Fold > Nothing for a part that is not the middle of a leg or of an arm.
			 */
			[[nodiscard]]
			static
			std::optional< Fold >
			foldOf (const Source & source, size_t joint) noexcept
			{
				const auto placeOf = [&source] (size_t index) {
					return jointInCharacter(*source.skeleton, source.bind, index);
				};

				/* NOTE: Where the middle joint points is told in the axes of the foot for a leg, of the upper bone for an arm. */
				const auto from = [&placeOf] (const auto & limb, size_t holder) {
					const auto root = placeOf(limb.limb.upper).translation;
					const auto middle = placeOf(limb.limb.middle).translation;
					const auto upper = (middle - root).normalized();
					const auto lower = (placeOf(limb.limb.end).translation - middle).normalized();
					const auto bend = placeOf(holder).rotation.normalized() * limb.facing;

					return Fold{
						.hinge = Vector::crossProduct(bend, upper).normalized(),
						.folded = Math::arcTangent2(Vector::crossProduct(upper, lower).length(), Vector::dotProduct(upper, lower)),
						.least = Math::arcCosine(limb.fold.leastCosine),
						.most = Math::arcCosine(limb.fold.mostCosine)
					};
				};

				for ( const auto & leg : source.rig->legs() )
				{
					if ( leg.limb.middle == joint )
					{
						return from(leg, leg.limb.end);
					}
				}

				for ( const auto & arm : source.rig->arms() )
				{
					if ( arm.limb.middle == joint )
					{
						return from(arm, arm.limb.upper);
					}
				}

				return std::nullopt;
			}

			/**
			 * @brief Tells how far a part turns. Every part is measured.
			 * @param source What the parts were found in.
			 * @param description What the part is.
			 * @param index The part, not the first one.
			 * @param fault Receives what is wrong.
			 * @return bool False when something is.
			 */
			[[nodiscard]]
			bool
			setRange (const Source & source, const BodyPartDescription & description, size_t index, std::string & fault) noexcept
			{
				auto & part = m_parts[index];
				const auto own = this->placeOf(*source.skeleton, source.bind, index).rotation;
				const auto toParent = this->placeOf(*source.skeleton, source.bind, part.parent).rotation.conjugated();

				if ( const auto fold = foldOf(source, part.joint); fold.has_value() )
				{
					if ( description.swing != 0.0F || description.twist != 0.0F || description.middle.has_value() )
					{
						fault = "'" + description.joint + "' folds as its limb says: it has no swing, no twist and no middle of its own";

						return false;
					}

					if ( !(fold->hinge.length() > precision_t{0}) )
					{
						fault = "'" + description.joint + "' folds the way its limb goes, which is no way";

						return false;
					}

					part.range.isHinge = true;
					part.range.axis = own.conjugated() * fold->hinge;
					part.range.rest = (toParent * Rotation{}.fromAngleAxis(-fold->folded, fold->hinge) * own).normalized();
					part.range.leastFold = fold->least;
					part.range.mostFold = fold->most;

					return true;
				}

				/* NOTE: Written so that a value that is no number is refused. */
				const auto isRange = description.swing >= 0.0F && description.swing <= Math::HalfRevolution< float > && description.twist >= 0.0F && description.twist <= Math::HalfRevolution< float >;

				if ( !isRange )
				{
					fault = "'" + description.joint + "' leans by " + std::to_string(description.swing) + " and turns by " + std::to_string(description.twist) + " degrees, not 0 to 180";

					return false;
				}

				auto middle = own;

				if ( description.middle.has_value() )
				{
					const Vector told{
						static_cast< precision_t >((*description.middle)[Math::X]),
						static_cast< precision_t >((*description.middle)[Math::Y]),
						static_cast< precision_t >((*description.middle)[Math::Z])
					};

					if ( !(told.length() > precision_t{0}) || !std::isfinite(told.length()) )
					{
						fault = "the middle of the range of '" + description.joint + "' is no direction";

						return false;
					}

					Rotation toMiddle;
					toMiddle.rotationFromTo(own * Vector{0, 1, 0}, told.normalized());

					middle = toMiddle * own;
				}

				part.range.rest = (toParent * middle).normalized();
				part.range.swing = Math::Radian(static_cast< precision_t >(description.swing));
				part.range.twist = Math::Radian(static_cast< precision_t >(description.twist));

				return true;
			}

			/** @brief The body of a part in the character in its bind pose. */
			struct Solid final
			{
				Math::Space3D::OrientedBox< precision_t > box;
				Math::Space3D::Capsule< precision_t > capsule;
				PartForm form{PartForm::Capsule};
			};

			/**
			 * @brief Returns the body of a part in the bind pose.
			 * @param source What the parts were found in.
			 * @param index The part.
			 * @return Solid
			 */
			[[nodiscard]]
			Solid
			solidOf (const Source & source, size_t index) const noexcept
			{
				const auto & shape = m_parts[index].shape;
				const auto place = this->placeOf(*source.skeleton, source.bind, index);
				const auto centre = place.position + (place.rotation * shape.centre);
				const std::array< Vector, 3 > axes{place.rotation * Vector{1, 0, 0}, place.rotation * Vector{0, 1, 0}, place.rotation * Vector{0, 0, 1}};
				const auto toEnd = place.rotation * shape.toEnd();

				return {
					.box = Math::Space3D::OrientedBox< precision_t >{centre, axes, shape.halfSizes},
					.capsule = Math::Space3D::Capsule< precision_t >{Math::Space3D::Point< precision_t >{centre - toEnd}, Math::Space3D::Point< precision_t >{centre + toEnd}, shape.radius()},
					.form = shape.form
				};
			}

			/**
			 * @brief Returns whether two bodies touch.
			 * @param one A body.
			 * @param other Another one.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isTouching (const Solid & one, const Solid & other) noexcept
			{
				Math::Space3D::ContactManifold< precision_t > manifold;

				if ( one.form == PartForm::Capsule )
				{
					return other.form == PartForm::Capsule ?
						Math::Space3D::computeContactManifold(one.capsule, other.capsule, manifold) :
						Math::Space3D::computeContactManifold(one.capsule, other.box, manifold);
				}

				return other.form == PartForm::Capsule ?
					Math::Space3D::computeContactManifold(other.capsule, one.box, manifold) :
					Math::Space3D::computeContactManifold(one.box, other.box, manifold);
			}

			/**
			 * @brief Finds the parts that touch. Every part is measured.
			 * @param source What the parts were found in.
			 */
			void
			findTouching (const Source & source) noexcept
			{
				std::vector< Solid > solids;

				solids.reserve(m_parts.size());

				for ( size_t index = 0; index < m_parts.size(); ++index )
				{
					solids.push_back(this->solidOf(source, index));
				}

				for ( size_t second = 1; second < solids.size(); ++second )
				{
					for ( size_t first = 0; first < second; ++first )
					{
						if ( m_parts[second].parent != first && isTouching(solids[first], solids[second]) )
						{
							m_touching.push_back({.first = first, .second = second});
						}
					}
				}
			}

			/**
			 * @brief Measures how far from its centre of mass the character has its weight. Every part is measured.
			 * @param source What the parts were found in.
			 */
			void
			measureGyration (const Source & source) noexcept
			{
				StaticVector< Vector, MaxParts > centres;
				Vector balance;
				auto weight = precision_t{0};

				for ( size_t index = 0; index < m_parts.size(); ++index )
				{
					const auto & part = m_parts[index];
					const auto place = this->placeOf(*source.skeleton, source.bind, index);

					centres.push_back(place.position + place.rotation.rotatedVector(part.shape.centre));

					balance += centres[index] * part.mass;
					weight += part.mass;
				}

				/* NOTE: Every part has a weight (findParts()). */
				balance /= weight;

				auto spread = precision_t{0};

				for ( size_t index = 0; index < m_parts.size(); ++index )
				{
					spread += (centres[index] - balance).lengthSquared() * m_parts[index].mass;
				}

				m_gyration = std::sqrt(spread / weight);
			}

			StaticVector< Part, MaxParts > m_parts;
			std::vector< Pair > m_touching;
			size_t m_jointCount{0};
			precision_t m_gyration{0};
	};

	using RagdollRigF = RagdollRig< float >;
	using RagdollRigD = RagdollRig< double >;
}
