/*
 * src/Animation/LayeredClipPlayer.hpp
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
#include <iterator>
#include <memory>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "AnimationClip.hpp"
#include "ClipCrossFader.hpp"
#include "Joint.hpp"
#include "JointMask.hpp"
#include "JointPose.hpp"
#include "LimbReach.hpp" // IWYU pragma: keep (reachWithLimb(), reached through the gait blend of the cross-fader it holds: one unit asks for it, another asks to remove it)
#include "Math/Base.hpp" // IWYU pragma: keep (Math::exponential(), reached through the gait blend of the cross-fader it holds: one unit asks for it, another does not)
#include "Math/Quaternion.hpp"
#include "PlaybackWrap.hpp"
#include "PoseDifference.hpp"
#include "Skeleton.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief What an overlay does of the joints it drives.
	 */
	enum class OverlayMode : uint8_t
	{
		/** @brief Its clip replaces what the joints were doing: a torso that strikes no longer swings its arms with the walk. */
		Replace,
		/**
		 * @brief Its clip is ADDED to what the joints are doing: what the clip did since a reference pose, its first frame unless
		 * told otherwise. A blow shakes a torso that goes on walking; a breath lifts one that holds a guard.
		 */
		Add
	};

	/**
	 * @brief What the rotations of an overlay are relative to.
	 */
	enum class OverlayRotation : uint8_t
	{
		/**
		 * @brief To the character: the joints keep the orientation the clip was made with, whatever the hips under them do.
		 * A blow lands where it was animated. A clip that turns its own hips far away twists the torso as much over the legs.
		 * @note Added (OverlayMode::Add), each joint turns in the character by as much as in the clip: an aim goes up by thirty
		 * degrees whatever the lean of the body.
		 */
		Model,
		/**
		 * @brief To the parent joint: the overlay leans and turns with the body that carries it.
		 * @note Added, each joint turns on its parent by as much as in the clip: what the hips of the clip did is left out.
		 */
		Parent
	};

	/**
	 * @brief How a clip is played on an overlay: how long it takes to come and to leave, how much of it is seen.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct OverlayPlayback final
	{
		/** @brief How long the clip takes to replace what the joints were doing, in seconds. 0 is a cut. */
		precision_t fadeSeconds{0};
		/**
		 * @brief How long before its end a PlaybackWrap::Once clip starts to give the joints back, in seconds. A clip shorter
		 * than that starts at once. Ignored for the other wrap modes.
		 */
		precision_t returnSeconds{0};
		/**
		 * @brief How much of the clip the overlay takes once it came, over 0 and up to 1: a blow half absorbed shakes half as
		 * much.
		 */
		precision_t amount{1};
		/** @brief The pose the clip is a difference from. Default its first frame. Ignored by an overlay that replaces. */
		ClipInstant< precision_t > reference{.clip = nullptr, .time = precision_t{0}};
	};

	/**
	 * @brief The working memory of LayeredClipPlayer::evaluate(). It holds no state: its content is lost at each evaluation.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct LayeredPoseBuffers final
	{
		std::vector< JointPose< precision_t > > overlay;
		std::vector< JointPose< precision_t > > scratch;
		std::vector< JointPose< precision_t > > blend;
		/** @brief What an overlay adds to each joint. */
		std::vector< JointDifference< precision_t > > differences;
		/** @brief The rotations relative to the character: under the overlay, and with it. */
		std::vector< Math::Quaternion< precision_t > > underRotations;
		std::vector< Math::Quaternion< precision_t > > mixedRotations;

		/**
		 * @brief Sizes the buffers. Allocates only when the number of joints grows.
		 * @param jointCount The number of joints.
		 */
		void
		resize (size_t jointCount) noexcept
		{
			overlay.resize(jointCount);
			scratch.resize(jointCount);
			blend.resize(jointCount);
			differences.resize(jointCount);
			underRotations.resize(jointCount);
			mixedRotations.resize(jointCount);
		}
	};

	/**
	 * @brief Plays a clip on the whole body and, over it, clips that drive a part of the body only: the legs run, the torso
	 * strikes.
	 *
	 * The body is a ClipCrossFader. Each OVERLAY is another one, seen through a JointMask and a weight of its own, which
	 * rises when a clip starts on it and falls when it gives the joints back. An overlay covers the body and the overlays
	 * before it, or adds to them (OverlayMode).
	 *
	 * A PlaybackWrap::Once clip gives the joints back by itself, and its return ENDS WITH THE CLIP: no pose is ever held. Any
	 * other clip stays until releaseOverlay().
	 *
	 * @note As with ClipCrossFader, the pose is a function of the clips, their times and their weights alone: a copy of this
	 * object is a complete saved state, and copying it allocates nothing.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class LayeredClipPlayer final
	{
		public:

			/** @brief The most overlays over the body. */
			static constexpr size_t MaxOverlays{3};

			/**
			 * @brief Constructs a player that plays nothing and has no overlay.
			 */
			LayeredClipPlayer () noexcept = default;

			/**
			 * @brief Returns what the whole body plays.
			 * @return ClipCrossFader< precision_t > &
			 */
			[[nodiscard]]
			ClipCrossFader< precision_t > &
			body () noexcept
			{
				return m_body;
			}

			/** @copydoc body() */
			[[nodiscard]]
			const ClipCrossFader< precision_t > &
			body () const noexcept
			{
				return m_body;
			}

			/**
			 * @brief Says which joints an overlay drives, and how.
			 * @note What the overlay was playing is dropped at once: another mask would make it jump anyway.
			 * @param index The overlay, under MaxOverlays.
			 * @param mask The joints it drives.
			 * @param rotation What its rotations are relative to. Default the character.
			 * @param mode Whether its clips replace what the joints were doing, or are added to it. Default they replace it.
			 * @return bool False, and nothing changes, when there is no such overlay or no mask.
			 */
			[[nodiscard]]
			bool
			setOverlay (size_t index, std::shared_ptr< const JointMask< precision_t > > mask, OverlayRotation rotation = OverlayRotation::Model, OverlayMode mode = OverlayMode::Replace) noexcept
			{
				auto * overlay = this->overlayAt(index);

				if ( overlay == nullptr || mask == nullptr )
				{
					return false;
				}

				*overlay = Overlay{};
				overlay->mask = std::move(mask);
				overlay->rotation = rotation;
				overlay->mode = mode;

				return true;
			}

			/**
			 * @brief Starts a clip on an overlay.
			 * @note Allowed at any time, during a fade or a return included: the pose never jumps, unless the fade is 0.
			 * @param index The overlay, given its joints by setOverlay().
			 * @param clip The clip.
			 * @param wrap The wrap mode.
			 * @param playback How long it takes to come and to leave, and how much of it is seen.
			 * @return bool False, and nothing changes, when the overlay has no joints, the clip is null, a duration is negative or
			 * not finite, the amount is not over 0 and up to 1, or the time of the reference is not finite.
			 */
			[[nodiscard]]
			bool
			playOverlay (size_t index, std::shared_ptr< const AnimationClip< precision_t > > clip, PlaybackWrap wrap, const OverlayPlayback< precision_t > & playback) noexcept
			{
				auto * overlay = this->overlayAt(index);

				if ( overlay == nullptr || overlay->mask == nullptr || !isDuration(playback.returnSeconds) || !(playback.amount > Zero && playback.amount <= One) )
				{
					return false;
				}

				/* NOTE: play() checks the clip, the fade and the reference. The first clip of an overlay fades by the overlay's own
				 * weight. */
				if ( !overlay->clips.play(std::move(clip), wrap, playback.fadeSeconds, ClipStart::FromBeginning, playback.reference) )
				{
					return false;
				}

				overlay->comeIn(playback);

				return true;
			}

			/**
			 * @brief Makes an overlay give its joints back.
			 * @param index The overlay. One that plays nothing is left alone.
			 * @param fadeSeconds How long it takes, in seconds. 0 is a cut.
			 * @return bool False, and nothing changes, when there is no such overlay, or the fade is negative or not finite.
			 */
			[[nodiscard]]
			bool
			releaseOverlay (size_t index, precision_t fadeSeconds) noexcept
			{
				auto * overlay = this->overlayAt(index);

				if ( overlay == nullptr || !isDuration(fadeSeconds) )
				{
					return false;
				}

				overlay->giveBack(fadeSeconds);
				overlay->dropWhenGone();

				return true;
			}

			/**
			 * @brief Drops every clip, on the body and on the overlays. The overlays keep their joints.
			 */
			void
			clear () noexcept
			{
				m_body.clear();

				this->clearOverlays();
			}

			/**
			 * @brief Drops the clips of the overlays at once. They keep their joints.
			 */
			void
			clearOverlays () noexcept
			{
				for ( auto & overlay : m_overlays )
				{
					overlay.giveBack(Zero);
					overlay.dropWhenGone();
				}
			}

			/**
			 * @brief Advances every clip, every fade and every return.
			 * @note The result does not depend on how the time is cut into steps.
			 * @param deltaSeconds The time elapsed, in seconds. A negative or non-finite one changes nothing.
			 */
			void
			advance (precision_t deltaSeconds) noexcept
			{
				if ( !isDuration(deltaSeconds) )
				{
					return;
				}

				m_body.advance(deltaSeconds);

				for ( auto & overlay : m_overlays )
				{
					overlay.advance(deltaSeconds);
				}
			}

			/**
			 * @brief Writes the pose.
			 * @param skeleton The skeleton the clips drive.
			 * @param pose The pose to write, one element per joint: the bind pose when nothing plays.
			 * @param buffers The working memory. It is sized here, once per skeleton.
			 * @pre The skeleton is valid (Skeleton::isValid()): the parents come before their children.
			 * @note An overlay whose mask was built for a skeleton of another size is not drawn.
			 */
			void
			evaluate (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, LayeredPoseBuffers< precision_t > & buffers) const noexcept
			{
				const auto jointCount = skeleton.jointCount();

				buffers.resize(jointCount);

				m_body.evaluate(skeleton, pose, buffers.scratch, buffers.blend);

				if ( pose.size() < jointCount )
				{
					return;
				}

				for ( const auto & overlay : m_overlays )
				{
					const auto weight = overlay.weight();

					if ( weight <= Zero || overlay.mask == nullptr || overlay.mask->jointCount() != jointCount )
					{
						continue;
					}

					if ( overlay.mode == OverlayMode::Add )
					{
						overlay.sampleDifferences(skeleton, buffers);
						overlay.apply(skeleton, weight, pose, buffers, [&buffers] (const JointPose< precision_t > & under, size_t index, precision_t share) {
							return addDifference(under, buffers.differences[index], share);
						});
					}
					else
					{
						overlay.samplePose(skeleton, buffers);
						overlay.apply(skeleton, weight, pose, buffers, [&buffers] (const JointPose< precision_t > & under, size_t index, precision_t share) {
							return mixJointPose(under, buffers.overlay[index], share);
						});
					}
				}
			}

			/**
			 * @brief Returns whether anything moves: advance() then changes the pose.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isActive () const noexcept
			{
				return m_body.isPlaying() || m_body.isFading() || std::ranges::any_of(m_overlays, [] (const Overlay & overlay) {
					return !overlay.clips.layers().empty();
				});
			}

			/**
			 * @brief Returns whether an overlay is busy with its clip: false when it plays nothing, and as soon as it gives its
			 * joints back.
			 * @param index The overlay.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOverlayPlaying (size_t index) const noexcept
			{
				const auto * overlay = this->overlayAt(index);

				return overlay != nullptr && overlay->toWeight > Zero && overlay->clips.isPlaying();
			}

			/**
			 * @brief Returns how much an overlay covers what is under it, or adds to it, before its mask.
			 * @param index The overlay.
			 * @return precision_t In [0, 1], up to the amount its clip was started with; 0 when there is no such overlay.
			 */
			[[nodiscard]]
			precision_t
			overlayWeight (size_t index) const noexcept
			{
				const auto * overlay = this->overlayAt(index);

				return overlay != nullptr ? overlay->weight() : Zero;
			}

			/**
			 * @brief Returns whether an overlay replaces what its joints were doing, or adds to it.
			 * @param index The overlay.
			 * @return OverlayMode OverlayMode::Replace when there is no such overlay, or it was given no joints.
			 */
			[[nodiscard]]
			OverlayMode
			overlayMode (size_t index) const noexcept
			{
				const auto * overlay = this->overlayAt(index);

				return overlay != nullptr ? overlay->mode : OverlayMode::Replace;
			}

			/**
			 * @brief Returns the clips of an overlay.
			 * @param index The overlay.
			 * @return const ClipCrossFader< precision_t > * nullptr when there is no such overlay, or it was given no joints.
			 */
			[[nodiscard]]
			const ClipCrossFader< precision_t > *
			overlayClips (size_t index) const noexcept
			{
				const auto * overlay = this->overlayAt(index);

				return overlay != nullptr && overlay->mask != nullptr ? &overlay->clips : nullptr;
			}

		private:

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};

			/**
			 * @brief Clips over a part of the body. Its weight goes from one value to another over a fade.
			 */
			struct Overlay final
			{
				ClipCrossFader< precision_t > clips;
				std::shared_ptr< const JointMask< precision_t > > mask;
				precision_t fromWeight{0};
				precision_t toWeight{0};
				precision_t fadeDuration{0};
				precision_t fadeElapsed{0};
				/** @brief How long before its end a PlaybackWrap::Once clip starts to give the joints back. */
				precision_t returnDuration{0};
				OverlayRotation rotation{OverlayRotation::Model};
				OverlayMode mode{OverlayMode::Replace};

				/**
				 * @brief Returns the weight now, eased at both ends of the fade (Hermite cubic, 3x² - 2x³).
				 * @return precision_t
				 */
				[[nodiscard]]
				precision_t
				weight () const noexcept
				{
					if ( fadeElapsed >= fadeDuration )
					{
						return toWeight;
					}

					const auto progress = fadeElapsed / fadeDuration;

					return fromWeight + ((toWeight - fromWeight) * progress * progress * (precision_t{3} - (precision_t{2} * progress)));
				}

				/**
				 * @brief Sends the weight from where it is to the one of a clip: the overlay covers what is under it.
				 * @param playback How the clip is played.
				 */
				void
				comeIn (const OverlayPlayback< precision_t > & playback) noexcept
				{
					this->startFade(playback.fadeSeconds);

					toWeight = playback.amount;
					returnDuration = playback.returnSeconds;
				}

				/**
				 * @brief Sends the weight from where it is to 0: the overlay gives its joints back.
				 * @param seconds How long it takes.
				 */
				void
				giveBack (precision_t seconds) noexcept
				{
					this->startFade(seconds);

					toWeight = Zero;
				}

				/**
				 * @brief Starts a fade from the weight of now. The caller then says where it goes.
				 * @param seconds How long it takes.
				 */
				void
				startFade (precision_t seconds) noexcept
				{
					fromWeight = this->weight();
					fadeDuration = seconds;
					fadeElapsed = Zero;
				}

				/**
				 * @brief Drops the clips once the overlay gave its joints back.
				 */
				void
				dropWhenGone () noexcept
				{
					if ( toWeight <= Zero && fadeElapsed >= fadeDuration )
					{
						clips.clear();
					}
				}

				/**
				 * @brief Advances the clips and the weight, and starts the return of a PlaybackWrap::Once clip.
				 * @param deltaSeconds The time elapsed.
				 */
				void
				advance (precision_t deltaSeconds) noexcept
				{
					const auto layers = clips.layers();

					if ( layers.empty() )
					{
						return;
					}

					auto fadeSeconds = deltaSeconds;

					if ( const auto & newest = layers.back(); newest.wrap == PlaybackWrap::Once && toWeight > Zero )
					{
						/* NOTE: An overlay plays its clips at their own speed: a second of the clip is a second. */
						const auto remaining = std::max(newest.clip->duration() - newest.time, Zero);

						if ( remaining - deltaSeconds <= returnDuration )
						{
							/* The return starts INSIDE this step, where the clip has exactly its duration left. */
							const auto seconds = std::min(returnDuration, remaining);
							const auto lead = remaining - seconds;

							fadeElapsed = std::min(fadeElapsed + lead, fadeDuration);
							fadeSeconds -= lead;

							this->giveBack(seconds);
						}
					}

					clips.advance(deltaSeconds);

					fadeElapsed = std::min(fadeElapsed + fadeSeconds, fadeDuration);

					this->dropWhenGone();
				}

				/**
				 * @brief Writes the pose of the clips in LayeredPoseBuffers::overlay, its rotations as the overlay mixes them.
				 * @param skeleton The skeleton.
				 * @param buffers The working memory.
				 */
				void
				samplePose (const Skeleton< precision_t > & skeleton, LayeredPoseBuffers< precision_t > & buffers) const noexcept
				{
					clips.evaluate(skeleton, buffers.overlay, buffers.scratch, buffers.blend);

					if ( rotation == OverlayRotation::Model )
					{
						turnRotationsToCharacter(skeleton, std::span{buffers.overlay});
					}
				}

				/**
				 * @brief Writes what the clips did since their references in LayeredPoseBuffers::differences, for the joints of the
				 * mask.
				 * @param skeleton The skeleton.
				 * @param buffers The working memory.
				 */
				void
				sampleDifferences (const Skeleton< precision_t > & skeleton, LayeredPoseBuffers< precision_t > & buffers) const noexcept
				{
					const auto layers = clips.layers();

					/* From the oldest to the newest, each one covering the others as their poses would (ClipCrossFader::evaluate()). */
					for ( size_t layerIndex = 0; layerIndex < layers.size(); ++layerIndex )
					{
						const auto & layer = layers[layerIndex];
						const auto coverage = clips.coverage(layerIndex);

						/* NOTE: The oldest one covers all: the differences are always written. */
						if ( coverage <= Zero )
						{
							continue;
						}

						/* NOTE: An overlay plays clips alone, never a blend (playOverlay()). */
						const auto & reference = layer.reference.clip != nullptr ? *layer.reference.clip : *layer.clip;

						sampleClipPose(*layer.clip, skeleton, layer.time, std::span{buffers.overlay});
						sampleClipPose(reference, skeleton, layer.reference.time, std::span{buffers.scratch});

						if ( rotation == OverlayRotation::Model )
						{
							turnRotationsToCharacter(skeleton, std::span{buffers.overlay});
							turnRotationsToCharacter(skeleton, std::span{buffers.scratch});
						}

						for ( size_t index = 0; index < skeleton.jointCount(); ++index )
						{
							if ( mask->weight(index) > Zero )
							{
								buffers.differences[index] = mixDifferences(buffers.differences[index], differenceOf(buffers.overlay[index], buffers.scratch[index]), coverage);
							}
						}
					}
				}

				/**
				 * @brief Applies the overlay to a pose, joint by joint. With OverlayRotation::Model the rotations are combined
				 * relative to the character, then written back relative to the parent as combined.
				 * @tparam combine_t JointPose (const JointPose & under, size_t index, precision_t share).
				 * @param skeleton The skeleton.
				 * @param weight The weight of the overlay.
				 * @param pose The pose under the overlay, which receives the result.
				 * @param buffers The working memory.
				 * @param combine Gives the joint with its share of the overlay.
				 */
				template< typename combine_t >
				void
				apply (const Skeleton< precision_t > & skeleton, precision_t weight, std::span< JointPose< precision_t > > pose, LayeredPoseBuffers< precision_t > & buffers, const combine_t & combine) const noexcept
				{
					const auto inCharacter = rotation == OverlayRotation::Model;

					for ( size_t index = 0; index < skeleton.jointCount(); ++index )
					{
						const auto share = weight * mask->weight(index);

						if ( !inCharacter )
						{
							pose[index] = combine(pose[index], index, share);

							continue;
						}

						const auto parentIndex = skeleton.joint(index).parentIndex;
						const auto isRoot = parentIndex == NoParent;
						const auto parent = isRoot ? size_t{0} : static_cast< size_t >(parentIndex);

						buffers.underRotations[index] = isRoot ? pose[index].rotation : buffers.underRotations[parent] * pose[index].rotation;

						/* A joint outside the mask has no ancestor inside it (JointMask): it is left exactly as it was. */
						if ( share <= Zero )
						{
							buffers.mixedRotations[index] = buffers.underRotations[index];

							continue;
						}

						auto mixed = combine(JointPose< precision_t >{pose[index].translation, buffers.underRotations[index], pose[index].scale}, index, share);

						buffers.mixedRotations[index] = mixed.rotation;

						if ( !isRoot )
						{
							mixed.rotation = (buffers.mixedRotations[parent].conjugated() * mixed.rotation).normalized();
						}

						pose[index] = mixed;
					}
				}
			};

			/**
			 * @brief Returns an overlay.
			 * @param index The overlay.
			 * @return Overlay * nullptr when there is no such overlay.
			 */
			[[nodiscard]]
			Overlay *
			overlayAt (size_t index) noexcept
			{
				return index < MaxOverlays ? std::next(m_overlays.data(), static_cast< std::ptrdiff_t >(index)) : nullptr;
			}

			/** @copydoc overlayAt() */
			[[nodiscard]]
			const Overlay *
			overlayAt (size_t index) const noexcept
			{
				return index < MaxOverlays ? std::next(m_overlays.data(), static_cast< std::ptrdiff_t >(index)) : nullptr;
			}

			/**
			 * @brief Returns whether a value can be a duration.
			 * @param seconds The value.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			isDuration (precision_t seconds) noexcept
			{
				return std::isfinite(seconds) && seconds >= Zero;
			}

			ClipCrossFader< precision_t > m_body;
			std::array< Overlay, MaxOverlays > m_overlays{};
	};

	using LayeredClipPlayerF = LayeredClipPlayer< float >;
	using LayeredClipPlayerD = LayeredClipPlayer< double >;
}
