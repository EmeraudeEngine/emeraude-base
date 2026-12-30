/*
 * src/Animation/ClipCrossFader.hpp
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
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <span>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "AnimationClip.hpp"
#include "GaitBlend.hpp"
#include "JointPose.hpp"
#include "LimbReach.hpp" // IWYU pragma: keep (reachWithLimb(), reached through the gait blend: one unit asks for it, another asks to remove it)
#include "Math/Base.hpp" // IWYU pragma: keep (cubicSplineInterpolation(), reached through the sampling templates: one unit asks for it, another asks to remove it)
#include "Math/Vector.hpp"
#include "PlaybackWrap.hpp"
#include "Skeleton.hpp"
#include "StaticVector.hpp"

namespace EmEn::Base::Animation
{
	/**
	 * @brief Where a clip starts when it takes over from another one.
	 */
	enum class ClipStart : uint8_t
	{
		/** @brief At its first frame. */
		FromBeginning,
		/**
		 * @brief At the phase (time / duration) of the clip it replaces, which then follows the new clip's phase until it is
		 * gone. For two gaits of one character: the same foot is down in both during the whole fade, so it does not slide.
		 * @note Only between two PlaybackWrap::Loop clips; anything else starts at the first frame.
		 */
		InPhase
	};

	/**
	 * @brief An instant of a clip: the pose it gives there.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	struct ClipInstant final
	{
		/** @brief The clip. Null: the clip the instant is given with. */
		std::shared_ptr< const AnimationClip< precision_t > > clip;
		/** @brief The time inside the clip, in seconds. Each track clamps it to its own range. */
		precision_t time{0};
	};

	/**
	 * @brief Plays one clip at a time and cross-fades from one to the next: the clips that leave keep playing while the new
	 * one takes over, and their poses are mixed.
	 *
	 * The clips are LAYERS, from the oldest to the newest. Each one covers everything under it by its own weight, which goes
	 * from 0 to 1 over its fade: a clip replaced in the middle of its own fade keeps fading while the next one covers it, so
	 * an interruption never makes the pose jump. A layer fully covered is dropped.
	 *
	 * A layer plays a clip, or a GaitBlend: the clips of a character at rest, walking and running, mixed by its velocity. A clip
	 * covers a blend, and a blend a clip, as two clips do.
	 *
	 * @note The pose is a function of the layers alone (clips, times, weights), with no memory of the frames drawn before: a
	 * copy of this object is a complete saved state, and evaluate() gives the same pose again from it.
	 * @note At most MaxLayers clips are mixed. When one more starts, the clip that weighs least in the pose is dropped.
	 * @note Nothing here allocates.
	 * @tparam precision_t Floating point type. Default float.
	 */
	template< typename precision_t = float >
	requires (std::is_floating_point_v< precision_t >)
	class ClipCrossFader final
	{
		public:

			/** @brief The most clips mixed at the same time, the newest included. */
			static constexpr size_t MaxLayers{4};

			/**
			 * @brief One clip, or one blend, being played.
			 */
			struct Layer final
			{
				/** @brief The clip. Null when the layer plays a blend. */
				std::shared_ptr< const AnimationClip< precision_t > > clip;
				/** @brief The blend. Null when the layer plays a clip. One of the two is there, never both. */
				std::shared_ptr< const GaitBlend< precision_t > > blend;
				/** @brief Where the character is in the blend. */
				GaitState< precision_t > gait;
				/** @brief The pose the clip is a difference from, for a player that adds it (LayeredClipPlayer). Not used here. */
				ClipInstant< precision_t > reference;
				/** @brief The time inside the clip, in seconds. */
				precision_t time{0};
				/** @brief The speed multiplier of its clock. */
				precision_t speed{1};
				/** @brief How long the clip takes to cover the ones under it, in seconds. */
				precision_t fadeDuration{0};
				/** @brief How long it has been doing so, in seconds. */
				precision_t fadeElapsed{0};
				/** @brief The wrap mode. */
				PlaybackWrap wrap{PlaybackWrap::Loop};
				/** @brief True once a PlaybackWrap::Once clip reached its end; it holds its last frame. */
				bool ended{false};
				/** @brief True when the clip follows the phase of the layer above instead of its own clock. */
				bool followsAbove{false};
			};

			/**
			 * @brief Constructs a cross-fader that plays nothing.
			 */
			ClipCrossFader () noexcept = default;

			/**
			 * @brief Starts a clip over what is playing.
			 * @note The first clip starts at once whatever the fade says: there is nothing to fade from.
			 * @param clip The clip.
			 * @param wrap The wrap mode.
			 * @param fadeSeconds How long the clip takes to replace what is playing, in seconds. 0 is a cut.
			 * @param start Where the clip starts. Default the first frame.
			 * @param reference The pose the clip is a difference from, kept with it (Layer::reference). Default its first frame.
			 * @return bool False, and nothing changes, when the clip is null, the fade is negative or not finite, or the time of the
			 * reference is not finite.
			 */
			[[nodiscard]]
			bool
			play (std::shared_ptr< const AnimationClip< precision_t > > clip, PlaybackWrap wrap, precision_t fadeSeconds = 0, ClipStart start = ClipStart::FromBeginning, ClipInstant< precision_t > reference = {}) noexcept
			{
				if ( clip == nullptr || !std::isfinite(fadeSeconds) || fadeSeconds < Zero || !std::isfinite(reference.time) )
				{
					return false;
				}

				this->dropUnseenLayers();

				Layer layer{};
				layer.clip = std::move(clip);
				layer.reference = std::move(reference);
				layer.wrap = wrap;

				if ( start == ClipStart::InPhase && !m_layers.empty() )
				{
					auto & previous = m_layers.back();

					if ( wrap == PlaybackWrap::Loop && previous.clip != nullptr && previous.wrap == PlaybackWrap::Loop && layer.clip->duration() > Zero && previous.clip->duration() > Zero )
					{
						layer.time = phaseOf(previous) * layer.clip->duration();
						previous.followsAbove = true;
					}
				}

				this->pushLayer(std::move(layer), fadeSeconds);

				return true;
			}

			/**
			 * @brief Starts a blend over what is playing. It loops, and follows the velocity of the body (setGaitVelocity()).
			 * @note It starts at the velocity of the body, without the delay of a change. When the same blend is still leaving, it
			 * goes on from where that one is: a blow interrupted by the walk gives the walk back in step.
			 * @param blend The blend.
			 * @param fadeSeconds How long it takes to replace what is playing, in seconds. 0 is a cut.
			 * @return bool False, and nothing changes, when the blend is null or the fade is negative or not finite.
			 */
			[[nodiscard]]
			bool
			playBlend (std::shared_ptr< const GaitBlend< precision_t > > blend, precision_t fadeSeconds = 0) noexcept
			{
				if ( blend == nullptr || !std::isfinite(fadeSeconds) || fadeSeconds < Zero )
				{
					return false;
				}

				Layer layer{};
				layer.gait.velocity = m_gaitVelocity;

				/* NOTE: The newest of them, the one nearest to what is seen. */
				for ( const auto & playing : m_layers )
				{
					if ( playing.blend == blend )
					{
						layer.gait = playing.gait;
					}
				}

				layer.blend = std::move(blend);

				this->dropUnseenLayers();
				this->pushLayer(std::move(layer), fadeSeconds);

				return true;
			}

			/**
			 * @brief Sets the velocity of the body, which the blends follow, the leaving ones included.
			 * @note Not the speed of a clock: setSpeed() is.
			 * @param velocity The velocity, in the frame of the character, in the unit the blends were made with. Its vertical part
			 * is left out: a gait is horizontal.
			 * @return bool False, and nothing changes, when it is not finite.
			 */
			[[nodiscard]]
			bool
			setGaitVelocity (const Math::Vector< 3, precision_t > & velocity) noexcept
			{
				if ( !std::isfinite(velocity[Math::X]) || !std::isfinite(velocity[Math::Y]) || !std::isfinite(velocity[Math::Z]) )
				{
					return false;
				}

				m_gaitVelocity = {velocity[Math::X], Zero, velocity[Math::Z]};

				return true;
			}

			/**
			 * @brief Returns the velocity of the body, which the blends follow.
			 * @return const Math::Vector< 3, precision_t > & Horizontal.
			 */
			[[nodiscard]]
			const Math::Vector< 3, precision_t > &
			gaitVelocity () const noexcept
			{
				return m_gaitVelocity;
			}

			/**
			 * @brief Drops every clip. The speeds are kept.
			 */
			void
			clear () noexcept
			{
				m_layers.clear();
			}

			/**
			 * @brief Sets the speed multiplier of the newest clip, and of the clips started later.
			 * @note The clips that leave keep the speed they had. A negative speed plays a looping clip backwards,
			 * and stops a blend.
			 * @param speed The speed (1 = normal, 0.5 = half, 2 = double).
			 * @return bool False, and nothing changes, when the speed is not finite.
			 */
			[[nodiscard]]
			bool
			setSpeed (precision_t speed) noexcept
			{
				if ( !std::isfinite(speed) )
				{
					return false;
				}

				m_speed = speed;

				if ( !m_layers.empty() )
				{
					m_layers.back().speed = speed;
				}

				return true;
			}

			/**
			 * @brief Returns the speed multiplier of the newest clip.
			 * @return precision_t
			 */
			[[nodiscard]]
			precision_t
			speed () const noexcept
			{
				return m_speed;
			}

			/**
			 * @brief Advances every clip and every fade, and drops the clips that are fully covered.
			 * @note The fades run in real time: the speed of a clip does not change how long it takes to come in.
			 * @param deltaSeconds The time elapsed, in seconds. A negative or non-finite one changes nothing.
			 */
			void
			advance (precision_t deltaSeconds) noexcept
			{
				if ( m_layers.empty() || !std::isfinite(deltaSeconds) || deltaSeconds < Zero )
				{
					return;
				}

				/* From the newest to the oldest: a clip that follows the phase above needs it advanced first. */
				for ( size_t index = m_layers.size(); index-- > 0; )
				{
					auto & layer = m_layers[index];

					if ( layer.blend != nullptr )
					{
						layer.blend->advance(layer.gait, deltaSeconds * std::max(layer.speed, Zero), m_gaitVelocity);
					}
					else if ( layer.followsAbove && index + 1 < m_layers.size() )
					{
						layer.time = phaseOf(m_layers[index + 1]) * layer.clip->duration();
					}
					else if ( !layer.ended )
					{
						const auto position = wrapPlaybackTime(layer.time + (deltaSeconds * layer.speed), layer.clip->duration(), layer.wrap);

						layer.time = position.time;
						layer.ended = position.ended;
					}

					layer.fadeElapsed = std::min(layer.fadeElapsed + deltaSeconds, layer.fadeDuration);
				}

				for ( size_t index = m_layers.size() - 1; index > 0; --index )
				{
					if ( this->coverage(index) >= One )
					{
						m_layers.erase(m_layers.begin(), std::next(m_layers.begin(), static_cast< std::ptrdiff_t >(index)));

						break;
					}
				}
			}

			/**
			 * @brief Writes the mixed pose.
			 * @param skeleton The skeleton the clips drive.
			 * @param pose The pose to write, one element per joint: the bind pose when nothing plays.
			 * @param scratch A working pose of the same size, used only during a fade. Its content is lost.
			 * @param blendScratch Another one, used only by a blend. Its content is lost.
			 */
			void
			evaluate (const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, std::span< JointPose< precision_t > > scratch, std::span< JointPose< precision_t > > blendScratch) const noexcept
			{
				if ( m_layers.empty() )
				{
					sampleBindPose(skeleton, pose);

					return;
				}

				sampleLayer(m_layers.front(), skeleton, pose, blendScratch);

				for ( size_t index = 1; index < m_layers.size(); ++index )
				{
					const auto weight = this->coverage(index);

					if ( weight <= Zero )
					{
						continue;
					}

					sampleLayer(m_layers[index], skeleton, scratch, blendScratch);
					mixPose(pose, std::span< const JointPose< precision_t > >{scratch}, weight);
				}
			}

			/**
			 * @brief Returns whether the newest clip is still running: false when nothing plays, and once a PlaybackWrap::Once
			 * clip reached its end (a fade may still be running then: isFading()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPlaying () const noexcept
			{
				return !m_layers.empty() && !m_layers.back().ended;
			}

			/**
			 * @brief Returns whether several clips are being mixed.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isFading () const noexcept
			{
				return m_layers.size() > 1;
			}

			/**
			 * @brief Returns the clips being played, from the oldest to the newest.
			 * @return std::span< const Layer > Valid until the next play(), clear() or advance().
			 */
			[[nodiscard]]
			std::span< const Layer >
			layers () const noexcept
			{
				return std::span< const Layer >(m_layers.data(), m_layers.size());
			}

			/**
			 * @brief Returns the share of a clip in the mixed pose. The shares of all the clips add up to 1.
			 * @param index The index in layers().
			 * @return precision_t In [0, 1]; 0 when there is no such clip.
			 */
			[[nodiscard]]
			precision_t
			weight (size_t index) const noexcept
			{
				if ( index >= m_layers.size() )
				{
					return Zero;
				}

				auto share = this->coverage(index);

				for ( size_t above = index + 1; above < m_layers.size(); ++above )
				{
					share *= One - this->coverage(above);
				}

				return share;
			}

			/**
			 * @brief Returns how much a clip covers the older ones, eased at both ends of its fade (Hermite cubic, 3x² - 2x³). To mix
			 * something else than their poses in the same proportions, from the oldest to the newest.
			 * @param index The index in layers().
			 * @return precision_t In [0, 1]; 1 for the oldest clip, which has nothing under it, 0 when there is no such clip.
			 */
			[[nodiscard]]
			precision_t
			coverage (size_t index) const noexcept
			{
				if ( index >= m_layers.size() )
				{
					return Zero;
				}

				const auto & layer = m_layers[index];

				if ( index == 0 || layer.fadeElapsed >= layer.fadeDuration )
				{
					return One;
				}

				const auto progress = layer.fadeElapsed / layer.fadeDuration;

				return progress * progress * (precision_t{3} - (precision_t{2} * progress));
			}

		private:

			static constexpr precision_t Zero{0};
			static constexpr precision_t One{1};

			/**
			 * @brief Writes the pose of one layer alone.
			 * @param layer The layer.
			 * @param skeleton The skeleton.
			 * @param pose The pose to write.
			 * @param blendScratch A working pose, used only by a blend.
			 */
			static
			void
			sampleLayer (const Layer & layer, const Skeleton< precision_t > & skeleton, std::span< JointPose< precision_t > > pose, std::span< JointPose< precision_t > > blendScratch) noexcept
			{
				if ( layer.blend != nullptr )
				{
					layer.blend->evaluate(layer.gait, skeleton, pose, blendScratch);
				}
				else
				{
					sampleClipPose(*layer.clip, skeleton, layer.time, pose);
				}
			}

			/**
			 * @brief Drops the newest clips that were never seen: replaced in the cycle they started, they leave nothing to fade
			 * from.
			 */
			void
			dropUnseenLayers () noexcept
			{
				while ( m_layers.size() > 1 && this->coverage(m_layers.size() - 1) <= Zero )
				{
					this->removeLayer(m_layers.size() - 1);
				}
			}

			/**
			 * @brief Puts a layer over the others.
			 * @param layer The layer.
			 * @param fadeSeconds How long it takes to cover them. 0 drops them.
			 */
			void
			pushLayer (Layer layer, precision_t fadeSeconds) noexcept
			{
				layer.speed = m_speed;

				if ( fadeSeconds <= Zero )
				{
					m_layers.clear();
				}
				else if ( !m_layers.empty() )
				{
					layer.fadeDuration = fadeSeconds;

					if ( m_layers.full() )
					{
						this->removeLayer(this->lightestLayer());
					}
				}

				m_layers.push_back(std::move(layer));
			}

			/**
			 * @brief Returns the phase of a clip: its time over its duration.
			 * @param layer The layer.
			 * @pre The layer plays a clip that has a duration.
			 * @return precision_t
			 */
			[[nodiscard]]
			static
			precision_t
			phaseOf (const Layer & layer) noexcept
			{
				return layer.time / layer.clip->duration();
			}

			/**
			 * @brief Returns the index of the layer that weighs least in the pose, the oldest one of equals.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			lightestLayer () const noexcept
			{
				size_t lightest = 0;

				for ( size_t index = 1; index < m_layers.size(); ++index )
				{
					if ( this->weight(index) < this->weight(lightest) )
					{
						lightest = index;
					}
				}

				return lightest;
			}

			/**
			 * @brief Removes a layer.
			 * @note The layer under it then follows the phase of the one above only if the removed layer did.
			 * @param index The index of the layer.
			 * @pre `index` is a layer.
			 */
			void
			removeLayer (size_t index) noexcept
			{
				if ( index > 0 )
				{
					m_layers[index - 1].followsAbove = m_layers[index - 1].followsAbove && m_layers[index].followsAbove;
				}

				m_layers.erase(std::next(m_layers.begin(), static_cast< std::ptrdiff_t >(index)));
			}

			StaticVector< Layer, MaxLayers > m_layers;
			precision_t m_speed{1};
			Math::Vector< 3, precision_t > m_gaitVelocity;
	};

	using ClipCrossFaderF = ClipCrossFader< float >;
	using ClipCrossFaderD = ClipCrossFader< double >;
}
