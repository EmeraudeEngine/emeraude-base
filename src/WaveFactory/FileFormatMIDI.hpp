/*
 * src/WaveFactory/FileFormatMIDI.hpp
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
#include <limits>
#include <span>
#include <type_traits>
#include <vector>

/* Local inclusions for inheritances. */
#include "FileFormatInterface.hpp"

/* Local inclusions for usages. */
#include "IO/ByteStream.hpp"
#include "Logging/Logging.hpp"
#include "MIDIRenderer.hpp"
#include "Wave.hpp"
#include "WaveFactory/Types.hpp"

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief Class for reading MIDI files and converting them to synthesized audio.
	 * @tparam precision_t The sample precision type. Default int16_t.
	 * @extends EmEn::Base::WaveFactory::FileFormatInterface The base IO class.
	 * @note MIDIRenderer reads the song and renders it; here it is rendered whole, its peak brought to 95 %.
	 */
	template< typename precision_t = int16_t >
	requires (std::is_arithmetic_v< precision_t >)
	class FileFormatMIDI final : public FileFormatInterface< precision_t >
	{
		public:

			FileFormatMIDI () noexcept = default;

			/** @copydoc EmEn::Base::WaveFactory::FileFormatInterface::readStream() */
			[[nodiscard]]
			bool
			readStream (IO::ByteStream & stream, Wave< precision_t > & wave, const ReadOptions & options) noexcept override
			{
				if ( !stream.isOpen() )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "readStream(), stream is not open !");

					return false;
				}

				/* The whole file: the renderer reads it in place. */
				std::vector< std::byte > file(stream.size());

				if ( !stream.read(file.data(), file.size()) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "readStream(), failed to read stream data !");

					return false;
				}

				MIDIRenderer renderer{options};

				if ( !renderer.open(file) )
				{
					return false;
				}

				constexpr size_t BlockFrames{4096};

				/* Rendered in floating point: the level is known at the end. */
				std::vector< float > rendered;
				rendered.reserve(static_cast< size_t >(renderer.songFrames()) * 2);

				while ( !renderer.isFinished() )
				{
					const auto start = rendered.size();

					rendered.resize(start + (BlockFrames * 2));

					const auto frames = renderer.render(std::span{rendered}.subspan(start));

					rendered.resize(start + (frames * 2));

					/* NOTE: A rendering given up on a requested stop is not a failure: the renderer said "stopped". */
					if ( frames < BlockFrames && !renderer.isFinished() )
					{
						return false;
					}
				}

				/* The song ends where nothing is heard any more. */
				rendered.resize(std::min(rendered.size(), static_cast< size_t >(std::max(renderer.songFrames(), renderer.heardFrames())) * 2));

				return writeNormalized(wave, rendered, options, renderer.peak());
			}

			/** @copydoc EmEn::Base::WaveFactory::FileFormatInterface::writeStream() */
			[[nodiscard]]
			bool
			writeStream (IO::ByteStream & /*stream*/, const Wave< precision_t > & /*wave*/, const WriteOptions & /*options*/) const noexcept override
			{
				/* NOTE: Converting audio back to MIDI would require pitch detection and note segmentation,
				 * which is beyond the scope of this basic implementation. */
				Logging::error("WaveFactory::FileFormatMIDI", "writeStream() is not supported ! MIDI format is read-only.");

				return false;
			}

		private:

			/**
			 * @brief Writes a rendered song to a wave, its peak brought to 95 %.
			 * @param wave The destination wave (will be stereo).
			 * @param floatAccumulator The song, stereo interleaved.
			 * @param options The options of the reading.
			 * @param peakAmplitude The highest absolute value of the song.
			 * @return bool
			 */
			[[nodiscard]]
			static
			bool
			writeNormalized (Wave< precision_t > & wave, const std::vector< float > & floatAccumulator, const ReadOptions & options, float peakAmplitude) noexcept
			{
				/* Initialize the wave as stereo. */
				if ( !wave.initialize(floatAccumulator.size() / 2, Channels::Stereo, options.synthesisFrequency) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "writeNormalized(), failed to initialize wave !");

					return false;
				}

				/* Calculate normalization factor (with headroom to avoid clipping). */
				const float normalizationFactor = (std::isfinite(peakAmplitude) && peakAmplitude > 0.0F) ? (MIDIRenderer::TargetPeak / peakAmplitude) : 1.0F;

				/* Convert to output format with normalization. */
				auto & waveData = wave.data();

				for ( size_t i = 0; i < floatAccumulator.size() && i < waveData.size(); ++i )
				{
					const float rawSample = floatAccumulator[i] * normalizationFactor;
					const float normalizedSample = std::isfinite(rawSample) ? rawSample : 0.0F;  /* Guard against NaN/Inf from TSF. */

					if constexpr ( std::is_floating_point_v< precision_t > )
					{
						waveData[i] = static_cast< precision_t >(normalizedSample);
					}
					else
					{
						const auto maxVal = static_cast< float >(std::numeric_limits< precision_t >::max());
						waveData[i] = static_cast< precision_t >(std::clamp(normalizedSample, -1.0F, 1.0F) * maxVal);
					}
				}

				return true;
			}
	};
}
