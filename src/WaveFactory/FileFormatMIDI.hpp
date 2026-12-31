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
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <istream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <vector>

/* Third-party inclusions. */
#include "tsf.h"

/* Local inclusions for inheritances. */
#include "DLSSoundBank.hpp"
#include "FileFormatInterface.hpp"

/* Local inclusions for usages. */
#include "DrumSynthesizer.hpp"
#include "IO/ByteStream.hpp"
#include "IO/MemoryStreamBuffer.hpp"
#include "Logging/Logging.hpp"
#include "Math/Base.hpp"
#include "Processor.hpp"
#include "StaticVector.hpp"
#include "Synthesizer.hpp"
#include "Wave.hpp"
#include "WaveFactory/Types.hpp"

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief Class for reading MIDI files and converting them to synthesized audio.
	 * @tparam precision_t The sample precision type. Default int16_t.
	 * @extends EmEn::Base::WaveFactory::FileFormatInterface The base IO class.
	 * @note Two renderers, one reading of the file: a SoundFont through TinySoundFont, or the additive synthesizer when
	 * there is none. Both follow the state of each channel over time (ChannelState), never its state at the end of the file.
	 */
	template< typename precision_t = int16_t >
	requires (std::is_arithmetic_v< precision_t >)
	class FileFormatMIDI final : public FileFormatInterface< precision_t >
	{
		public:

			/** @brief The additive renderer's polyphony (owner decision 2026-10-27, as TinySoundFont's
			 * tsf_set_max_voices(256)): beyond it, a starting note steals the oldest sounding voice. */
			static constexpr size_t MaxAdditiveVoices{256};

			FileFormatMIDI () noexcept = default;

			/**
			 * @brief Bounds the polyphony of a note list to MaxAdditiveVoices: a note that starts while MaxAdditiveVoices
			 * notes sound cuts the OLDEST of them (the earliest start) at its own start.
			 * @note Why (2026-10-27): the additive renderer synthesizes every note sample by sample, so its cost is the sum
			 * of the notes' durations — a 4 KB file of ~1 000 notes held 30 minutes cost ~50 minutes of CPU. A stolen
			 * note keeps its envelope, computed over its shortened length (its release still fades). The cost is then
			 * bounded by MaxAdditiveVoices × the rendered duration.
			 * @pre The notes are sorted by start (a stable sort: equal starts keep their order, the same on every OS).
			 * @tparam note_t A note with `startTick` and `endTick`.
			 * @param notes The notes, sorted by start; a stolen note's endTick is lowered.
			 * @return size_t The number of notes cut.
			 */
			template< typename note_t >
			[[nodiscard]]
			static
			size_t
			stealOldestVoices (std::vector< note_t > & notes) noexcept
			{
				/* The sounding notes, oldest first (the notes come in start order). */
				StaticVector< size_t, MaxAdditiveVoices > sounding;
				size_t stolen = 0;

				for ( size_t index = 0; index < notes.size(); ++index )
				{
					const auto start = notes[index].startTick;

					sounding.erase(std::remove_if(sounding.begin(), sounding.end(), [&notes, start] (size_t voice) {
						return notes[voice].endTick <= start;
					}), sounding.end());

					if ( sounding.full() )
					{
						notes[sounding.front()].endTick = start;
						sounding.erase(sounding.begin());

						++stolen;
					}

					sounding.push_back(index);
				}

				return stolen;
			}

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

				/* Store options for use by rendering methods. */
				m_frequency = options.synthesisFrequency;
				m_soundfont = options.soundfont;
				m_stopToken = options.stopToken;

				/* Read the entire stream into memory for std::istream-based parsing. */
				const auto dataSize = stream.size();

				std::string buffer(dataSize, '\0');

				if ( !stream.read(buffer.data(), dataSize) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "readStream(), failed to read stream data !");

					return false;
				}

				/* Detect and unwrap RMID (Resource Interchange File Format MIDI) — a Microsoft container
				 * that wraps a standard SMF inside a RIFF chunk. Layout is:
				 *   [0..3]   "RIFF"
				 *   [4..7]   uint32 LE: total file size minus 8
				 *   [8..11]  "RMID"
				 *   [12..15] "data"
				 *   [16..19] uint32 LE: SMF payload size
				 *   [20..N]  standard SMF starting with "MThd"
				 * The inner SMF can be parsed by the existing code as-is, we just need to start the
				 * stream past the 20-byte wrapper. We use seekg() to skip in place rather than
				 * allocating a substring copy of the (potentially large) buffer, and the stream reads the buffer in place
				 * where a std::istringstream would copy it whole (see IO::MemoryStreamBuffer). */
				IO::MemoryStreamBuffer memory{buffer};
				std::istream input{&memory};

				/* The RMID's own DLS bank, converted to a SoundFont, owned for this call (owner decision 2026-10-27). */
				std::unique_ptr< tsf, decltype(&tsf_close) > embeddedBank{nullptr, &tsf_close};

				if ( buffer.size() >= 20
					&& buffer.compare(0, 4, "RIFF") == 0
					&& buffer.compare(8, 4, "RMID") == 0
					&& buffer.compare(12, 4, "data") == 0 )
				{
					input.seekg(20);

					embeddedBank = loadEmbeddedBank(std::as_bytes(std::span{buffer}));

					if ( embeddedBank != nullptr )
					{
						m_soundfont = embeddedBank.get();
					}
				}

				const auto rendered = this->processIStream(input, wave);

				/* The member never outlives the bank it pointed at. */
				m_soundfont = options.soundfont;

				return rendered;
			}

			/**
			 * @brief Finds an RMID's embedded DLS bank (a RIFF 'DLS ' chunk among the RMID's chunks) and loads it as a
			 * SoundFont (DLS::convertToSoundFont(), then tsf_load_memory()), preferred over the global SoundFont.
			 * @note A malformed or unplayable bank is reported and the file renders with the global SoundFont (or the
			 * additive synthesizer): the MIDI data itself is still good.
			 * @param file The whole RMID file.
			 * @return std::unique_ptr< tsf, decltype(&tsf_close) > The loaded bank, or nullptr when there is none or it
			 * cannot be used.
			 */
			[[nodiscard]]
			static
			std::unique_ptr< tsf, decltype(&tsf_close) >
			loadEmbeddedBank (std::span< const std::byte > file) noexcept
			{
				std::unique_ptr< tsf, decltype(&tsf_close) > bank{nullptr, &tsf_close};
				size_t offset = 12;

				/* The RMID's chunks: 'data' (the SMF), optional 'LIST' INFO, and the bank as a nested RIFF 'DLS '. */
				while ( offset <= file.size() && file.size() - offset >= 12 )
				{
					uint32_t size = 0;

					for ( size_t index = 0; index < 4; ++index )
					{
						size |= static_cast< uint32_t >(std::to_integer< uint8_t >(file[offset + 4 + index])) << (8U * index);
					}

					if ( size > file.size() - offset - 8 )
					{
						break;
					}

					const auto id = file.subspan(offset, 4);
					const auto form = file.subspan(offset + 8, 4);
					const auto isTag = [] (std::span< const std::byte > bytes, std::string_view tag) {
						return std::ranges::equal(bytes, tag, [] (std::byte byte, char character) { return static_cast< char >(byte) == character; });
					};

					if ( isTag(id, "RIFF") && isTag(form, "DLS ") )
					{
						const auto soundFont = DLS::convertToSoundFont(file.subspan(offset, 8 + static_cast< size_t >(size)));

						if ( !soundFont.has_value() || soundFont->size() > static_cast< size_t >(std::numeric_limits< int >::max()) )
						{
							Logging::warning("WaveFactory::FileFormatMIDI", "readStream(), the RMID's embedded DLS bank cannot be used: the global SoundFont plays it.");

							return bank;
						}

						bank.reset(tsf_load_memory(soundFont->data(), static_cast< int >(soundFont->size())));

						if ( bank == nullptr )
						{
							Logging::warning("WaveFactory::FileFormatMIDI", "readStream(), the SoundFont converted from the RMID's DLS bank does not load: the global SoundFont plays it.");
						}
						else
						{
							Logging::info("WaveFactory::FileFormatMIDI", "readStream(), the RMID plays with its embedded DLS bank.");
						}

						return bank;
					}

					offset += 8 + static_cast< size_t >(size) + (size & 1U);
				}

				return bank;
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
			 * @brief MIDI file header structure.
			 */
			struct MIDIHeader
			{
				uint16_t format{0};
				uint16_t trackCount{0};
				uint16_t division{480};		/* Ticks per quarter note. */
			};

			/**
			 * @brief Represents a tempo change event in the MIDI file.
			 */
			struct TempoEvent
			{
				uint32_t tick{0};			/* Tick position of the tempo change. */
				uint32_t tempo{500000};		/* Microseconds per quarter note. */
				size_t sequence{0};			/* Parse order (track, then position in it): the tie on one tick. */
			};

			/**
			 * @brief Represents a parsed MIDI note with timing.
			 * @note endTick is always beyond startTick (closeNote()).
			 */
			struct MIDINote
			{
				uint32_t startTick{0};
				uint32_t endTick{0};
				uint8_t noteNumber{0};
				uint8_t velocity{0};
				uint8_t channel{0};
			};

			/**
			 * @brief Represents a MIDI channel event other than a note, with timing.
			 */
			struct ControlEvent
			{
				/**
				 * @brief Type of control event.
				 */
				enum class Type : uint8_t
				{
					Controller,		 /* Control change: `controller` is its number. */
					ProgramChange,
					ChannelPressure, /* Aftertouch affecting the whole channel. */
					PitchBend		 /* -8192 to +8191. */
				};

				uint32_t tick{0};		/* Event time in ticks. */
				uint8_t channel{0};		/* MIDI channel (0-15). */
				Type type{Type::Controller};
				uint8_t controller{0};	/* The CC number, for a Controller. */
				int16_t value{0};		/* Event value. */
				size_t sequence{0};		/* Parse order (track, then position in it): the tie on one tick. */
			};

			/** @brief The control change numbers the renderers know. */
			struct Controller
			{
				static constexpr uint8_t BankSelect{0};
				static constexpr uint8_t Modulation{1};
				static constexpr uint8_t PortamentoTime{5};
				static constexpr uint8_t DataEntry{6};
				static constexpr uint8_t Volume{7};
				static constexpr uint8_t Pan{10};
				static constexpr uint8_t Expression{11};
				static constexpr uint8_t BankSelectLSB{32};
				static constexpr uint8_t DataEntryLSB{38};
				static constexpr uint8_t SustainPedal{64};
				static constexpr uint8_t PortamentoSwitch{65};
				static constexpr uint8_t FilterResonance{71};
				static constexpr uint8_t FilterCutoff{74};
				static constexpr uint8_t TremoloDepth{92};
				static constexpr uint8_t NonRegisteredLSB{98};
				static constexpr uint8_t NonRegisteredMSB{99};
				static constexpr uint8_t RegisteredLSB{100};
				static constexpr uint8_t RegisteredMSB{101};
				static constexpr uint8_t AllSoundOff{120};
				static constexpr uint8_t ResetAllControllers{121};
				static constexpr uint8_t AllNotesOff{123};
			};

			/**
			 * @brief The state of one MIDI channel at one moment: its events applied one after the other, from the General
			 * MIDI power-on values.
			 * @note Both renderers walk it along the song. It used to be the state at the END of the file for the program, the
			 * pan and the portamento: every note of a channel played with its last instrument (2026-12-30).
			 */
			struct ChannelState
			{
				/** @brief No registered parameter selected: a data entry changes nothing. */
				static constexpr uint16_t NullParameter{0x3FFF};

				float pitchBendRange{2.0F};	 /* In semitones (RPN 0). */
				float fineTuning{0.0F};		 /* In semitones (RPN 1). */
				float coarseTuning{0.0F};	 /* In semitones (RPN 2). */
				int16_t pitchBend{0};		 /* -8192 to +8191. */
				uint16_t parameter{NullParameter}; /* The registered parameter selected (CC#101, CC#100). */
				uint16_t dataEntry{0};		 /* 14 bits (CC#6, CC#38). */
				uint8_t program{0};			 /* Acoustic Grand Piano. */
				uint8_t volume{100};		 /* CC#7. */
				uint8_t expression{127};	 /* CC#11. */
				uint8_t pan{64};			 /* CC#10: 0 left, 64 center, 127 right. */
				uint8_t modulation{0};		 /* CC#1. */
				uint8_t pressure{0};		 /* Channel aftertouch. */
				uint8_t portamentoTime{0};	 /* CC#5. */
				uint8_t filterCutoff{127};	 /* CC#74, fully open. */
				uint8_t filterResonance{0};	 /* CC#71. */
				uint8_t tremoloDepth{0};	 /* CC#92. */
				bool sustainPedal{false};	 /* CC#64. */
				bool portamentoOn{false};	 /* CC#65. */

				/**
				 * @brief Applies one event of this channel.
				 * @param event The event.
				 */
				void
				apply (const ControlEvent & event) noexcept
				{
					switch ( event.type )
					{
						case ControlEvent::Type::Controller :
							this->applyController(event);
							break;

						case ControlEvent::Type::ProgramChange :
							program = static_cast< uint8_t >(event.value);
							break;

						case ControlEvent::Type::ChannelPressure :
							pressure = static_cast< uint8_t >(event.value);
							break;

						case ControlEvent::Type::PitchBend :
							pitchBend = event.value;
							break;
					}
				}

				/**
				 * @brief Returns the gain of the channel: its volume scaled by its expression.
				 * @return float From 0.0 to 1.0.
				 */
				[[nodiscard]]
				float
				gain () const noexcept
				{
					return (static_cast< float >(volume) / 127.0F) * (static_cast< float >(expression) / 127.0F);
				}

				/**
				 * @brief Returns the depth of the vibrato: the modulation wheel and the channel pressure added, as the default
				 * modulators of a SoundFont do (SoundFont 2.04 specification, 8.4.2 and 8.4.4: both drive the vibrato).
				 * @return float From 0.0 to 1.0.
				 */
				[[nodiscard]]
				float
				vibratoDepth () const noexcept
				{
					return static_cast< float >(std::min(127, modulation + pressure)) / 127.0F;
				}

				/**
				 * @brief Returns how far the channel plays from the written pitch: the bend within its range, and the tuning.
				 * @return float In semitones.
				 */
				[[nodiscard]]
				float
				pitchOffset () const noexcept
				{
					return ((static_cast< float >(pitchBend) / 8192.0F) * pitchBendRange) + coarseTuning + fineTuning;
				}

				private:

					/**
					 * @brief Applies a control change.
					 * @param event The event, its value from 0 to 127.
					 */
					void
					applyController (const ControlEvent & event) noexcept
					{
						const auto value = static_cast< uint8_t >(event.value);

						switch ( event.controller )
						{
							case Controller::Modulation :
								modulation = value;
								break;

							case Controller::PortamentoTime :
								portamentoTime = value;
								break;

							case Controller::DataEntry :
								dataEntry = static_cast< uint16_t >((dataEntry & 0x7FU) | (static_cast< unsigned int >(value) << 7U));
								this->applyDataEntry();
								break;

							case Controller::DataEntryLSB :
								dataEntry = static_cast< uint16_t >((dataEntry & 0x3F80U) | value);
								this->applyDataEntry();
								break;

							case Controller::Volume :
								volume = value;
								break;

							case Controller::Pan :
								pan = value;
								break;

							case Controller::Expression :
								expression = value;
								break;

							case Controller::SustainPedal :
								sustainPedal = value >= 64;
								break;

							case Controller::PortamentoSwitch :
								portamentoOn = value >= 64;
								break;

							case Controller::FilterResonance :
								filterResonance = value;
								break;

							case Controller::FilterCutoff :
								filterCutoff = value;
								break;

							case Controller::TremoloDepth :
								tremoloDepth = value;
								break;

							case Controller::NonRegisteredLSB :
							case Controller::NonRegisteredMSB :
								parameter = NullParameter;
								break;

							case Controller::RegisteredLSB :
								parameter = static_cast< uint16_t >((parameter & 0x3F80U) | value);
								break;

							case Controller::RegisteredMSB :
								parameter = static_cast< uint16_t >((parameter & 0x7FU) | (static_cast< unsigned int >(value) << 7U));
								break;

							case Controller::ResetAllControllers :
								this->resetControllers();
								break;

							default :
								break;
						}
					}

					/**
					 * @brief Gives the data entry to the registered parameter selected.
					 */
					void
					applyDataEntry () noexcept
					{
						switch ( parameter )
						{
							case 0 :
								pitchBendRange = static_cast< float >(dataEntry >> 7U) + (0.01F * static_cast< float >(dataEntry & 0x7FU));
								break;

							case 1 :
								fineTuning = (static_cast< float >(dataEntry) - 8192.0F) / 8192.0F;
								break;

							case 2 :
								coarseTuning = static_cast< float >(dataEntry >> 7U) - 64.0F;
								break;

							default :
								break;
						}
					}

					/**
					 * @brief Resets the controllers CC#121 resets, and no other: the volume, the pan, the program and the bank
					 * stay (MIDI Manufacturers Association, RP-015 "Response to Reset All Controllers").
					 */
					void
					resetControllers () noexcept
					{
						modulation = 0;
						pressure = 0;
						expression = 127;
						sustainPedal = false;
						portamentoOn = false;
						pitchBend = 0;
						parameter = NullParameter;
					}
			};

			/** @brief Alias to Synthesizer types for convenience. */
			using Synth = Synthesizer< precision_t >;
			using InstrumentFamily = Synth::InstrumentFamily;
			using FilterState = Synth::FilterState;

			/** @brief The channel of the percussion in General MIDI. */
			static constexpr uint8_t PercussionChannel{9};

			/**
			 * @brief One value for each of the 16 MIDI channels.
			 * @tparam value_t The type of the value.
			 */
			template< typename value_t >
			class PerChannel final
			{
				public:

					/** @brief The number of MIDI channels. */
					static constexpr uint8_t Count{16};

					/**
					 * @brief Returns the value of a channel.
					 * @param channel The channel. Its 4 low bits, as in a status byte.
					 * @return value_t &
					 */
					[[nodiscard]]
					value_t &
					operator[] (uint8_t channel) noexcept
					{
						return std::span< value_t, Count >{m_values}[channel & 0x0FU];
					}

					/**
					 * @brief Returns the value of a channel.
					 * @param channel The channel. Its 4 low bits, as in a status byte.
					 * @return const value_t &
					 */
					[[nodiscard]]
					const value_t &
					operator[] (uint8_t channel) const noexcept
					{
						return std::span< const value_t, Count >{m_values}[channel & 0x0FU];
					}

				private:

					std::array< value_t, Count > m_values{};
			};

			/**
			 * @brief The time of every tick: the tempo changes, each with the time elapsed before it.
			 * @note A position is computed from the tempo change before it, never added up from event to event: the
			 * SoundFont renderer truncated each gap between two events to whole samples and ran ahead, by 142 ms at the
			 * end of a 5 minute song (2026-12-30).
			 */
			class TempoMap final
			{
				public:

					/**
					 * @brief Constructs the map.
					 * @param tempoEvents The tempo events, sorted by tick. Before the first one, 120 beats per minute.
					 * @param division Ticks per quarter note.
					 * @pre division is not 0 (parseHeader()).
					 */
					TempoMap (const std::vector< TempoEvent > & tempoEvents, uint16_t division) noexcept
						: m_microsecondsDivisor{static_cast< double >(division) * 1000000.0}
					{
						m_segments.reserve(tempoEvents.size() + 1);
						m_segments.emplace_back();

						for ( const auto & event : tempoEvents )
						{
							m_segments.push_back({.seconds = this->secondsAt(event.tick), .tick = event.tick, .tempo = event.tempo});
						}
					}

					/**
					 * @brief Converts a tick to a sample position, saturated.
					 * @param tick The tick.
					 * @param sampleRate The sample rate in Hz.
					 * @return uint32_t
					 */
					[[nodiscard]]
					uint32_t
					samplesAt (uint32_t tick, uint32_t sampleRate) const noexcept
					{
						return saturatedUInt32(this->secondsAt(tick) * static_cast< double >(sampleRate));
					}

				private:

					/** @brief A stretch of the song at one tempo. */
					struct Segment
					{
						double seconds{0.0};	/* The time at its first tick. */
						uint32_t tick{0};		/* Its first tick. */
						uint32_t tempo{500000};	/* Microseconds per quarter note. */
					};

					/**
					 * @brief Converts a tick to a time.
					 * @param tick The tick.
					 * @return double In seconds.
					 */
					[[nodiscard]]
					double
					secondsAt (uint32_t tick) const noexcept
					{
						/* The last segment starting at or before the tick: the first one starts at 0, there is always one. */
						const auto next = std::upper_bound(m_segments.cbegin(), m_segments.cend(), tick, [] (uint32_t value, const Segment & segment) {
							return value < segment.tick;
						});
						const auto & segment = *std::prev(next);

						return segment.seconds + ((static_cast< double >(tick - segment.tick) * static_cast< double >(segment.tempo)) / m_microsecondsDivisor);
					}

					std::vector< Segment > m_segments;
					double m_microsecondsDivisor;
			};

			/**
			 * @brief What the tracks of a file hold, each list filled track after track, then sorted by time.
			 */
			struct Song
			{
				std::vector< MIDINote > notes;
				std::vector< ControlEvent > controlEvents;
				std::vector< TempoEvent > tempoEvents;
			};

			/** @brief The notes sounding in a track, by channel and note number.
			 * NOTE: An ordered map: the notes still active at the end of the track are closed in the order of their key
			 * (channel, then note number), never a hash table's, so the notes and the stable sort after them are the same
			 * with every standard library. */
			using ActiveNotes = std::map< uint16_t, MIDINote >;

			/**
			 * @brief Core MIDI processing from an std::istream.
			 * @note Parses header, tracks, and renders to wave using the stored m_frequency and m_soundfont. A damaged file
			 * plays the tracks it holds, with a warning (owner decision 2026-12-30): a chunk of another type is skipped,
			 * fewer tracks than declared are accepted.
			 * @param input A reference to the input stream (positioned at MIDI data start).
			 * @param wave A reference to the destination wave.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			processIStream (std::istream & input, Wave< precision_t > & wave) noexcept
			{
				/* Parse MIDI header. */
				MIDIHeader header;

				if ( !this->parseHeader(input, header) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "processIStream(), invalid MIDI header !");

					return false;
				}

				/* Parse all tracks and collect notes, control events, and tempo events. */
				Song song;

				/* Reserve hints derive from the untrusted track count (uint16, up to 65535). Clamp
				 * them so a malformed header cannot trigger a large speculative allocation before the
				 * per-track parse (which stops on a missing MTrk chunk) gets a chance to run. */
				const size_t reserveTracks = std::min< size_t >(header.trackCount, 256);

				song.notes.reserve(reserveTracks * 100);
				song.controlEvents.reserve(reserveTracks * 50);
				song.tempoEvents.reserve(16);

				uint16_t trackCount = 0;

				while ( trackCount < header.trackCount && parseNextTrack(input, song) )
				{
					++trackCount;
				}

				if ( trackCount == 0 )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "processIStream(), no track found !");

					return false;
				}

				if ( song.notes.empty() )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "processIStream(), no notes found !");

					return false;
				}

				if ( trackCount < header.trackCount )
				{
					Logging::warning("WaveFactory::FileFormatMIDI", "processIStream(), the file declares " + std::to_string(header.trackCount) + " tracks and holds " + std::to_string(trackCount) + ": these are played.");
				}

				sortByTime(song);

				/* Render notes to wave. */
				if ( !this->renderToWave(wave, song, TempoMap{song.tempoEvents, header.division}, header.division) )
				{
					/* NOTE: A rendering given up on a requested stop is not a failure: the renderer said "stopped"
					 * (an information), the caller still gets false. Each cancelled rendering used to add an error
					 * line here — one per track still loading when an application shuts down. */
					if ( !m_stopToken.stop_requested() )
					{
						Logging::error("WaveFactory::FileFormatMIDI", "processIStream(), failed to render audio !");
					}

					return false;
				}

				return true;
			}

			/**
			 * @brief Sorts the events of a song by time.
			 * @note Events on one tick keep the FILE order (owner decision 2026-12-20), as FluidSynth and the SMF readers do:
			 * the lists were filled track after track, each in its own order, so the position before the sort is the parse
			 * sequence. A tick alone left equal ticks in the order of the standard library's std::sort (two tempo changes on
			 * one tick: a different final tempo per OS).
			 * @param song The song. The notes are sorted by start, stably.
			 */
			static
			void
			sortByTime (Song & song) noexcept
			{
				const auto sortEvents = [] (auto & events) {
					for ( size_t index = 0; index < events.size(); ++index )
					{
						events[index].sequence = index;
					}

					std::sort(events.begin(), events.end(), [] (const auto & a, const auto & b) {
						return a.tick != b.tick ? a.tick < b.tick : a.sequence < b.sequence;
					});
				};

				sortEvents(song.tempoEvents);
				sortEvents(song.controlEvents);

				std::stable_sort(song.notes.begin(), song.notes.end(), [] (const MIDINote & a, const MIDINote & b) {
					return a.startTick < b.startTick;
				});
			}

			/**
			 * @brief Reads a big-endian 16-bit value from stream.
			 * @param stream The input stream.
			 * @return uint16_t
			 */
			[[nodiscard]]
			static uint16_t
			readUInt16BE (std::istream & stream) noexcept
			{
				/* A short read yields EOF bytes (masked): a defined value, the stream left failed for the caller to check. */
				const auto high = static_cast< uint32_t >(stream.get()) & 0xFFU;
				const auto low = static_cast< uint32_t >(stream.get()) & 0xFFU;

				return static_cast< uint16_t >((high << 8U) | low);
			}

			/**
			 * @brief Reads a big-endian 32-bit value from stream.
			 * @param stream The input stream.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t
			readUInt32BE (std::istream & stream) noexcept
			{
				/* A short read yields EOF bytes (masked): a defined value, the stream left failed for the caller to check. */
				uint32_t value = 0;

				for ( int index = 0; index < 4; ++index )
				{
					value = (value << 8U) | (static_cast< uint32_t >(stream.get()) & 0xFFU);
				}

				return value;
			}

			/**
			 * @brief Reads a MIDI variable-length quantity.
			 * @param stream The input stream.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t
			readVariableLength (std::istream & stream) noexcept
			{
				uint32_t value = 0;
				uint8_t byte;

				do
				{
					const int rawByte = stream.get();

					/* Handle EOF to prevent infinite loop on truncated files. */
					if ( rawByte == std::istream::traits_type::eof() || !stream.good() ) [[unlikely]]
					{
						break;
					}

					byte = static_cast< uint8_t >(rawByte);
					value = (value << 7) | (byte & 0x7F);
				}
				while ( byte & 0x80 );

				return value;
			}

			/**
			 * @brief Reads one data byte of a channel event: 7 bits, whatever a damaged file holds.
			 * @param stream The input stream.
			 * @return uint8_t From 0 to 127.
			 */
			[[nodiscard]]
			static uint8_t
			readDataByte (std::istream & stream) noexcept
			{
				return static_cast< uint8_t >(static_cast< uint32_t >(stream.get()) & 0x7FU);
			}

			/**
			 * @brief Parses the MIDI file header.
			 * @param stream The input stream.
			 * @param header The header structure to fill.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			parseHeader (std::istream & stream, MIDIHeader & header) noexcept
			{
				/* Read chunk type (should be "MThd"). */
				std::array< char, 4 > magic{};
				stream.read(magic.data(), 4);

				if ( !stream.good() || std::strncmp(magic.data(), "MThd", 4) != 0 )
				{
					return false;
				}

				/* Read header length: 6, or more for a later revision (the Standard MIDI File specification: "honour the
				 * length, even if it is longer", the bytes in excess are skipped below). */
				const auto length = readUInt32BE(stream);

				if ( length < 6 )
				{
					Logging::error("WaveFactory::FileFormatMIDI", std::string{"parseHeader(), unexpected header length: "} + std::to_string(length) + " !");

					return false;
				}

				/* Read header data. */
				header.format = readUInt16BE(stream);
				header.trackCount = readUInt16BE(stream);
				header.division = readUInt16BE(stream);

				if ( !stream.good() )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "parseHeader(), truncated header !");

					return false;
				}

				/* Check for SMPTE time division (not supported). */
				if ( header.division & 0x8000 )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "parseHeader(), SMPTE time division not supported !");

					return false;
				}

				/* A zero division (ticks-per-quarter-note) is malformed: it is the divisor in the
				 * tick->sample tempo conversion. Left unchecked it yields +inf and the cast to a
				 * uint32_t sample count is undefined behaviour. Reject it — cancel the load. */
				if ( header.division == 0 )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "parseHeader(), zero time division is invalid !");

					return false;
				}

				/* A length beyond the file leaves the stream failed: no track is found after it. */
				stream.seekg(static_cast< std::streamoff >(length) - 6, std::ios::cur);

				return true;
			}

			/**
			 * @brief Finds the next track and parses it, then moves to the end of its chunk.
			 * @note A chunk of another type is skipped (the Standard MIDI File specification: "expect alien chunks and treat
			 * them as if they weren't there"). The length of the chunk says where the next one starts, not the End of Track
			 * event: some files leave bytes after it.
			 * @param stream The input stream, positioned on a chunk.
			 * @param song The song to append to.
			 * @return bool False when the file holds no other track.
			 */
			[[nodiscard]]
			static
			bool
			parseNextTrack (std::istream & stream, Song & song) noexcept
			{
				while ( true )
				{
					std::array< char, 4 > magic{};
					stream.read(magic.data(), 4);

					const auto length = static_cast< std::streamoff >(readUInt32BE(stream));

					if ( !stream.good() )
					{
						return false;
					}

					if ( std::strncmp(magic.data(), "MTrk", 4) == 0 )
					{
						const auto trackEnd = static_cast< std::streamoff >(stream.tellg()) + length;

						parseTrack(stream, trackEnd, song);

						/* An end beyond the file is refused and leaves the stream failed: this track was the last one. */
						stream.clear();
						stream.seekg(trackEnd, std::ios::beg);

						return true;
					}

					stream.seekg(length, std::ios::cur);
				}
			}

			/**
			 * @brief Parses the events of a track.
			 * @param stream The input stream, positioned on the first event.
			 * @param trackEnd The position of the end of the track.
			 * @param song The song to append to.
			 */
			static
			void
			parseTrack (std::istream & stream, std::streamoff trackEnd, Song & song) noexcept
			{
				ActiveNotes activeNotes;
				uint32_t currentTick = 0;
				uint8_t runningStatus = 0;

				while ( stream.good() && static_cast< std::streamoff >(stream.tellg()) < trackEnd )
				{
					/* Read delta time. The tick saturates instead of wrapping. */
					const auto deltaTime = readVariableLength(stream);
					currentTick += std::min(deltaTime, std::numeric_limits< uint32_t >::max() - currentTick);

					/* Read event. */
					auto status = static_cast< uint8_t >(stream.peek());

					if ( !stream.good() )
					{
						break;
					}

					/* Handle running status (common in MIDI files). NOTE: It outlives a meta event or a SysEx: the
					 * specification cancels it, some files rely on it, and a data byte there has no other meaning. */
					if ( status < 0x80 ) [[likely]]
					{
						status = runningStatus;
					}
					else
					{
						stream.get();

						if ( status < 0xF0 )
						{
							runningStatus = status;
						}
					}

					if ( status >= 0xF0 )
					{
						if ( !parseSystemEvent(stream, status, song, currentTick) )
						{
							break;
						}
					}
					else if ( status >= 0x80 )
					{
						parseChannelEvent(stream, status, activeNotes, song, currentTick);
					}
				}

				/* Close any remaining active notes at track end. */
				for ( const auto & [key, note] : activeNotes )
				{
					closeNote(note, currentTick, song.notes);
				}
			}

			/**
			 * @brief Parses a meta event or a SysEx, its status already read.
			 * @param stream The input stream.
			 * @param status The status byte, 0xF0 or above.
			 * @param song The song to append to.
			 * @param currentTick The time of the event.
			 * @return bool False on the End of Track event.
			 */
			[[nodiscard]]
			static
			bool
			parseSystemEvent (std::istream & stream, uint8_t status, Song & song, uint32_t currentTick) noexcept
			{
				if ( status == 0xFF )
				{
					const auto metaType = stream.get();
					const auto metaLength = readVariableLength(stream);

					if ( metaType == 0x2F )
					{
						return false;
					}

					if ( metaType == 0x51 && metaLength == 3 )
					{
						/* Tempo change - store as event for accurate timing. */
						uint32_t tempo = 0;

						for ( int index = 0; index < 3; ++index )
						{
							tempo = (tempo << 8U) | (static_cast< uint32_t >(stream.get()) & 0xFFU);
						}

						/* A truncated tempo is not stored (the stream fails, the track loop ends). */
						if ( stream.good() )
						{
							song.tempoEvents.push_back({currentTick, tempo, 0});
						}
					}
					else
					{
						/* Skip other meta events. */
						stream.seekg(metaLength, std::ios::cur);
					}
				}
				else if ( status == 0xF0 || status == 0xF7 )
				{
					/* SysEx event. */
					const auto sysexLength = readVariableLength(stream);
					stream.seekg(sysexLength, std::ios::cur);
				}

				return true;
			}

			/**
			 * @brief Parses a channel event, its status already read. A truncated one is not stored.
			 * @param stream The input stream.
			 * @param status The status byte, 0x80 to 0xEF.
			 * @param activeNotes The notes sounding in the track.
			 * @param song The song to append to.
			 * @param currentTick The time of the event.
			 */
			static
			void
			parseChannelEvent (std::istream & stream, uint8_t status, ActiveNotes & activeNotes, Song & song, uint32_t currentTick) noexcept
			{
				const auto eventType = static_cast< uint8_t >(status & 0xF0U);
				const auto channel = static_cast< uint8_t >(status & 0x0FU);
				const bool hasSecondByte = eventType != 0xC0 && eventType != 0xD0;
				const auto first = readDataByte(stream);
				const auto second = hasSecondByte ? readDataByte(stream) : uint8_t{0};

				if ( !stream.good() )
				{
					return;
				}

				using Type = ControlEvent::Type;

				switch ( eventType )
				{
					case 0x80 : /* Note Off (its velocity is ignored). */
						endNote(noteKey(channel, first), activeNotes, currentTick, song.notes);
						break;

					case 0x90 : /* Note On. A velocity of 0 is a Note Off. */
						/* The same note again: the one sounding ends here, as on a real key (and in FluidSynth). It used to be
						 * overwritten: neither renderer ever played it (2026-12-30). */
						endNote(noteKey(channel, first), activeNotes, currentTick, song.notes);

						if ( second > 0 )
						{
							activeNotes.insert_or_assign(noteKey(channel, first), MIDINote{.startTick = currentTick, .endTick = currentTick, .noteNumber = first, .velocity = second, .channel = channel});
						}
						break;

					case 0xB0 :
						song.controlEvents.push_back({.tick = currentTick, .channel = channel, .type = Type::Controller, .controller = first, .value = second});
						break;

					case 0xC0 :
						song.controlEvents.push_back({.tick = currentTick, .channel = channel, .type = Type::ProgramChange, .value = first});
						break;

					case 0xD0 :
						song.controlEvents.push_back({.tick = currentTick, .channel = channel, .type = Type::ChannelPressure, .value = first});
						break;

					case 0xE0 : /* 14 bits, least significant first, 8192 at rest. */
						song.controlEvents.push_back({.tick = currentTick, .channel = channel, .type = Type::PitchBend, .value = static_cast< int16_t >(((second << 7) | first) - 8192)});
						break;

					default : /* 0xA0, the aftertouch of one note: no renderer has a use for it. */
						break;
				}
			}

			/**
			 * @brief Returns the key of a note in the active notes.
			 * @param channel The channel.
			 * @param noteNumber The note number.
			 * @return uint16_t
			 */
			[[nodiscard]]
			static uint16_t
			noteKey (uint8_t channel, uint8_t noteNumber) noexcept
			{
				return static_cast< uint16_t >((static_cast< unsigned int >(channel) << 8U) | noteNumber);
			}

			/**
			 * @brief Ends a note if it sounds.
			 * @param key The channel and the note number (noteKey()).
			 * @param activeNotes The notes sounding in the track.
			 * @param tick The time.
			 * @param notes The list the ended note goes to.
			 */
			static
			void
			endNote (uint16_t key, ActiveNotes & activeNotes, uint32_t tick, std::vector< MIDINote > & notes) noexcept
			{
				if ( const auto iterator = activeNotes.find(key); iterator != activeNotes.end() )
				{
					closeNote(iterator->second, tick, notes);
					activeNotes.erase(iterator);
				}
			}

			/**
			 * @brief Gives a note its end and stores it.
			 * @note One tick long at least: on one tick the renderers play the ends before the starts, so the end of a note of
			 * no length came before it and TinySoundFont held it until the end of the song.
			 * @param note The note.
			 * @param tick The time of its end.
			 * @param notes The list it goes to.
			 */
			static
			void
			closeNote (MIDINote note, uint32_t tick, std::vector< MIDINote > & notes) noexcept
			{
				if ( note.startTick == std::numeric_limits< uint32_t >::max() )
				{
					return;
				}

				note.endTick = std::max(tick, note.startTick + 1);
				notes.push_back(note);
			}

			/**
			 * @brief Gives each note the end it is heard at, for the additive renderer: the sustain pedal holds it until it
			 * goes up or until the same note is played again; CC#120 and CC#123 end it, pedal or not.
			 * @note TinySoundFont does this itself.
			 * @param song The song, sorted by time. The ends of its notes change.
			 */
			static
			void
			applyPedalAndChannelOffs (Song & song) noexcept
			{
				/** @brief The pedal of a channel changes at a tick. */
				struct PedalChange
				{
					uint32_t tick{0};
					bool isDown{false};
				};

				PerChannel< std::vector< PedalChange > > pedals{};
				PerChannel< std::vector< uint32_t > > channelOffs{};
				PerChannel< ChannelState > states{};

				for ( const auto & event : song.controlEvents )
				{
					auto & state = states[event.channel];
					const bool wasDown = state.sustainPedal;

					state.apply(event);

					if ( state.sustainPedal != wasDown )
					{
						pedals[event.channel].push_back({.tick = event.tick, .isDown = state.sustainPedal});
					}

					if ( event.type == ControlEvent::Type::Controller && (event.controller == Controller::AllSoundOff || event.controller == Controller::AllNotesOff) )
					{
						channelOffs[event.channel].push_back(event.tick);
					}
				}

				uint32_t lastTick = 0;

				for ( const auto & note : song.notes )
				{
					lastTick = std::max(lastTick, note.endTick);
				}

				/* From the last note to the first: the next start of each note of each channel. */
				std::vector< uint32_t > nextStarts(size_t{16} * 128, lastTick);

				for ( auto note = song.notes.rbegin(); note != song.notes.rend(); ++note )
				{
					const auto & pedal = pedals[note->channel];
					auto & nextStart = nextStarts[(static_cast< size_t >(note->channel) * 128) + note->noteNumber];

					/* The pedal as it stands when the note ends: the changes alternate, so the one after a pedal down is its release. */
					const auto next = std::upper_bound(pedal.cbegin(), pedal.cend(), note->endTick, [] (uint32_t tick, const PedalChange & change) {
						return tick < change.tick;
					});

					if ( next != pedal.cbegin() && std::prev(next)->isDown )
					{
						const auto pedalUp = next != pedal.cend() ? next->tick : lastTick;

						note->endTick = std::max(note->endTick, std::min(pedalUp, nextStart));
					}

					const auto & offs = channelOffs[note->channel];

					if ( const auto off = std::upper_bound(offs.cbegin(), offs.cend(), note->startTick); off != offs.cend() )
					{
						note->endTick = std::min(note->endTick, *off);
					}

					nextStart = note->startTick;
				}
			}

			/**
			 * @brief Gets the ADSR envelope parameters for an instrument family.
			 * @param family The instrument family.
			 * @param noteDuration The duration of the note in seconds.
			 * @param attack Output attack time.
			 * @param decay Output decay time.
			 * @param sustain Output sustain level.
			 * @param release Output release time.
			 */
			static void
			getADSRForFamily (InstrumentFamily family, float noteDuration, float & attack, float & decay, float & sustain, float & release) noexcept
			{
				switch ( family )
				{
					case InstrumentFamily::Piano:
					case InstrumentFamily::Guitar:
					case InstrumentFamily::Chromatic:
						/* Plucked/struck: fast attack, quick decay. */
						attack = 0.005F;
						decay = std::min(0.1F, noteDuration * 0.3F);
						sustain = 0.4F;
						release = std::min(0.2F, noteDuration * 0.3F);
						break;

					case InstrumentFamily::Organ:
					case InstrumentFamily::SynthLead:
						/* Sustained: instant attack, no decay. */
						attack = 0.005F;
						decay = 0.01F;
						sustain = 0.9F;
						release = std::min(0.05F, noteDuration * 0.1F);
						break;

					case InstrumentFamily::Strings:
					case InstrumentFamily::SynthPad:
					case InstrumentFamily::Ensemble:
						/* Smooth: slow attack, long release. */
						attack = std::min(0.1F, noteDuration * 0.2F);
						decay = std::min(0.1F, noteDuration * 0.2F);
						sustain = 0.7F;
						release = std::min(0.3F, noteDuration * 0.4F);
						break;

					case InstrumentFamily::Brass:
					case InstrumentFamily::Reed:
					case InstrumentFamily::Pipe:
						/* Wind: moderate attack. */
						attack = std::min(0.03F, noteDuration * 0.1F);
						decay = std::min(0.05F, noteDuration * 0.15F);
						sustain = 0.8F;
						release = std::min(0.1F, noteDuration * 0.2F);
						break;

					case InstrumentFamily::Bass:
						/* Bass: punchy attack, moderate sustain. */
						attack = 0.01F;
						decay = std::min(0.08F, noteDuration * 0.2F);
						sustain = 0.6F;
						release = std::min(0.15F, noteDuration * 0.25F);
						break;

					default:
						/* Default envelope. */
						attack = std::min(0.01F, noteDuration * 0.1F);
						decay = std::min(0.05F, noteDuration * 0.2F);
						sustain = 0.7F;
						release = std::min(0.1F, noteDuration * 0.3F);
						break;
				}
			}

			/**
			 * @brief Sends a control event to TinySoundFont.
			 * @note TinySoundFont keeps two volumes, the one tsf_channel_set_volume() writes and the one its own CC#7 and CC#11
			 * compute: using both, an expression erased the volume of the channel (2026-12-30). The volume, the pan and CC#121
			 * are ours (ChannelState), the notes, the bank and the registered parameters are its own.
			 * @param synthesizer The instance rendering.
			 * @param event The event.
			 * @param state The state of its channel, the event applied.
			 */
			static
			void
			sendToSoundfont (tsf * synthesizer, const ControlEvent & event, const ChannelState & state) noexcept
			{
				const int channel = event.channel;

				switch ( event.type )
				{
					case ControlEvent::Type::ProgramChange :
						/* In the bank selected, else in the bank 0; the percussion in the bank 128, else its standard kit. */
						tsf_channel_set_presetnumber(synthesizer, channel, state.program, event.channel == PercussionChannel ? 1 : 0);
						break;

					case ControlEvent::Type::PitchBend :
						tsf_channel_set_pitchwheel(synthesizer, channel, state.pitchBend + 8192);
						break;

					case ControlEvent::Type::ChannelPressure :
						/* The vibrato reads it from the state. */
						break;

					case ControlEvent::Type::Controller :
						switch ( event.controller )
						{
							case Controller::Volume :
							case Controller::Expression :
								tsf_channel_set_volume(synthesizer, channel, state.gain());
								break;

							case Controller::Pan :
								tsf_channel_set_pan(synthesizer, channel, static_cast< float >(state.pan) / 127.0F);
								break;

							case Controller::ResetAllControllers :
								tsf_channel_set_volume(synthesizer, channel, state.gain());
								tsf_channel_set_pitchwheel(synthesizer, channel, state.pitchBend + 8192);
								tsf_channel_set_sustain(synthesizer, channel, 0);
								tsf_channel_midi_control(synthesizer, channel, Controller::NonRegisteredLSB, 0);
								break;

							case Controller::BankSelect :
							case Controller::BankSelectLSB :
							case Controller::DataEntry :
							case Controller::DataEntryLSB :
							case Controller::SustainPedal :
							case Controller::NonRegisteredLSB :
							case Controller::NonRegisteredMSB :
							case Controller::RegisteredLSB :
							case Controller::RegisteredMSB :
							case Controller::AllSoundOff :
							case Controller::AllNotesOff :
								tsf_channel_midi_control(synthesizer, channel, event.controller, event.value);
								break;

							default :
								break;
						}
						break;
				}
			}

			/**
			 * @brief Gives TinySoundFont the state of every channel.
			 * @param synthesizer The instance rendering.
			 * @param states The state of each channel.
			 */
			static
			void
			initializeSoundfont (tsf * synthesizer, const PerChannel< ChannelState > & states) noexcept
			{
				for ( uint8_t channel = 0; channel < PerChannel< ChannelState >::Count; ++channel )
				{
					const auto & state = states[channel];

					tsf_channel_set_presetnumber(synthesizer, channel, state.program, channel == PercussionChannel ? 1 : 0);
					tsf_channel_set_pan(synthesizer, channel, static_cast< float >(state.pan) / 127.0F);
					tsf_channel_set_volume(synthesizer, channel, state.gain());
				}
			}

			/**
			 * @brief Renders a stretch of the song with TinySoundFont, the vibrato of each channel applied to its tuning.
			 * @param synthesizer The instance rendering.
			 * @param states The state of each channel over the stretch.
			 * @param firstSample The position of the stretch in the song.
			 * @param output The stretch, stereo interleaved.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderStretch (tsf * synthesizer, const PerChannel< ChannelState > & states, uint32_t firstSample, std::span< float > output) const noexcept
			{
				constexpr double VibratoRate = 5.5; /* Hz - typical vibrato speed. */
				constexpr float VibratoRange = 0.5F; /* 50 cents each way, the default of a SoundFont. */
				constexpr size_t VibratoChunkSize = 64;
				constexpr size_t NormalChunkSize = 4096; /* Larger chunks when no vibrato. */

				bool hasVibrato = false;

				/* The tuning the song asks for: the vibrato swings around it. */
				PerChannel< float > tunings;

				for ( uint8_t channel = 0; channel < PerChannel< float >::Count; ++channel )
				{
					hasVibrato = hasVibrato || states[channel].vibratoDepth() > 0.0F;
					tunings[channel] = tsf_channel_get_tuning(synthesizer, channel);
				}

				const size_t maxChunk = hasVibrato ? VibratoChunkSize : NormalChunkSize;
				const size_t sampleCount = output.size() / 2;

				for ( size_t offset = 0; offset < sampleCount; offset += maxChunk )
				{
					if ( m_stopToken.stop_requested() )
					{
						return false;
					}

					if ( hasVibrato )
					{
						const double time = static_cast< double >(firstSample + offset) / static_cast< double >(m_frequency.hz());
						const auto swing = static_cast< float >(Math::sine(time * VibratoRate * 2.0 * std::numbers::pi)) * VibratoRange;

						for ( uint8_t channel = 0; channel < PerChannel< float >::Count; ++channel )
						{
							tsf_channel_set_tuning(synthesizer, channel, tunings[channel] + (swing * states[channel].vibratoDepth()));
						}
					}

					const auto chunkSize = std::min(maxChunk, sampleCount - offset);

					tsf_render_float(synthesizer, output.subspan(offset * 2, chunkSize * 2).data(), static_cast< int >(chunkSize), 0);
				}

				if ( hasVibrato )
				{
					for ( uint8_t channel = 0; channel < PerChannel< float >::Count; ++channel )
					{
						tsf_channel_set_tuning(synthesizer, channel, tunings[channel]);
					}
				}

				return true;
			}

			/**
			 * @brief A note or a control event, in the order the SoundFont renderer plays them.
			 */
			struct TimelineEvent
			{
				/** @brief What happens, in the order of one tick. */
				enum class Type : uint8_t
				{
					Control,
					NoteOff,
					NoteOn
				};

				uint32_t tick{0};
				Type type{Type::Control};
				uint8_t channel{0};	   /* Of a note. */
				uint8_t noteNumber{0}; /* Of a note. */
				size_t index{0};	   /* In the notes or in the control events of the song. */
			};

			/**
			 * @brief Puts the notes and the control events of a song in one order.
			 * @note By tick; on one tick, an explicit priority (owner decision 2026-12-20): the controls (a controller applies
			 * to the note it shapes), then the note-offs before the note-ons (a retrigger of one pitch releases the old voice
			 * first). The controls keep the file order, the notes go by channel, note and position. A total order: the same
			 * rendering with every standard library. NOTE: The controls went by channel and TYPE until 2026-12-30, which put a
			 * bank select after the program change it precedes in the file.
			 * @param song The song, sorted by time.
			 * @return std::vector< TimelineEvent >
			 */
			[[nodiscard]]
			static
			std::vector< TimelineEvent >
			buildTimeline (const Song & song) noexcept
			{
				std::vector< TimelineEvent > timeline;
				timeline.reserve((song.notes.size() * 2) + song.controlEvents.size());

				for ( size_t index = 0; index < song.notes.size(); ++index )
				{
					const auto & note = song.notes[index];

					timeline.push_back({.tick = note.startTick, .type = TimelineEvent::Type::NoteOn, .channel = note.channel, .noteNumber = note.noteNumber, .index = index});
					timeline.push_back({.tick = note.endTick, .type = TimelineEvent::Type::NoteOff, .channel = note.channel, .noteNumber = note.noteNumber, .index = index});
				}

				for ( size_t index = 0; index < song.controlEvents.size(); ++index )
				{
					timeline.push_back({.tick = song.controlEvents[index].tick, .type = TimelineEvent::Type::Control, .index = index});
				}

				std::sort(timeline.begin(), timeline.end(), [] (const TimelineEvent & a, const TimelineEvent & b) {
					return std::tie(a.tick, a.type, a.channel, a.noteNumber, a.index) < std::tie(b.tick, b.type, b.channel, b.noteNumber, b.index);
				});

				return timeline;
			}

			/**
			 * @brief Renders a song from the end of what is rendered to a later position.
			 * @param synthesizer The instance rendering.
			 * @param states The state of each channel over the stretch.
			 * @param endSample The position to reach. Nothing is rendered when it is already behind.
			 * @param rendered What is rendered, stereo interleaved: it grows.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderUntil (tsf * synthesizer, const PerChannel< ChannelState > & states, uint32_t endSample, std::vector< float > & rendered) const noexcept
			{
				const auto firstValue = rendered.size();
				const auto endValue = static_cast< size_t >(endSample) * 2;

				if ( endValue <= firstValue )
				{
					return true;
				}

				rendered.resize(endValue, 0.0F);

				if ( !this->renderStretch(synthesizer, states, static_cast< uint32_t >(firstValue / 2), std::span{rendered}.subspan(firstValue)) )
				{
					Logging::info("WaveFactory::FileFormatMIDI", "renderUntil(), stopped.");

					return false;
				}

				return true;
			}

			/**
			 * @brief Plays an event of a song on TinySoundFont.
			 * @param synthesizer The instance rendering.
			 * @param states The state of each channel, the event applied to it.
			 * @param song The song.
			 * @param event The event.
			 */
			static
			void
			playEvent (tsf * synthesizer, PerChannel< ChannelState > & states, const Song & song, const TimelineEvent & event) noexcept
			{
				switch ( event.type )
				{
					case TimelineEvent::Type::Control :
					{
						const auto & control = song.controlEvents[event.index];
						auto & state = states[control.channel];

						state.apply(control);
						sendToSoundfont(synthesizer, control, state);
					}
						break;

					case TimelineEvent::Type::NoteOff :
						tsf_channel_note_off(synthesizer, event.channel, event.noteNumber);
						break;

					case TimelineEvent::Type::NoteOn :
						tsf_channel_note_on(synthesizer, event.channel, event.noteNumber, static_cast< float >(song.notes[event.index].velocity) / 127.0F);
						break;
				}
			}

			/**
			 * @brief Returns the highest absolute value of samples.
			 * @param samples The samples.
			 * @return float
			 */
			[[nodiscard]]
			static float
			peakOf (std::span< const float > samples) noexcept
			{
				float peak = 0.0F;

				for ( const float sample : samples )
				{
					peak = std::max(peak, std::abs(sample));
				}

				return peak;
			}

			/**
			 * @brief Renders what still rings after the song, until it is inaudible (RingOutFloor), for MaxRingOutSeconds at
			 * most: what is left then fades out over the last second.
			 * @note The controls written after the last note are played at their time (the pedal going up). After the last
			 * one, a pedal still down goes up: nothing would release an organ held by it. NOTE: The rendering stopped a
			 * quarter note after the last note until 2026-12-30, and cut the long releases.
			 * @param synthesizer The instance rendering.
			 * @param states The state of each channel.
			 * @param song The song.
			 * @param remaining The events of the song not played yet, all of them after its last note.
			 * @param tempoMap The time of every tick.
			 * @param rendered The song rendered, stereo interleaved: the ring-out is added to it.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderRingOut (tsf * synthesizer, PerChannel< ChannelState > & states, const Song & song, std::span< const TimelineEvent > remaining, const TempoMap & tempoMap, std::vector< float > & rendered) const noexcept
			{
				const auto sampleRate = m_frequency.hz();
				const auto songSamples = static_cast< uint32_t >(rendered.size() / 2);
				const auto longest = static_cast< uint32_t >(std::min< uint64_t >(static_cast< uint64_t >(songSamples) + (static_cast< uint64_t >(MaxRingOutSeconds) * sampleRate), std::max(songSamples, maxSampleCount(sampleRate))));
				const float floor = peakOf(rendered) * RingOutFloor;
				const auto blockSize = std::max(sampleRate / 10U, 1U);

				for ( uint32_t position = songSamples; position < longest; )
				{
					if ( remaining.empty() )
					{
						for ( uint8_t channel = 0; channel < PerChannel< ChannelState >::Count; ++channel )
						{
							tsf_channel_set_sustain(synthesizer, channel, 0);
						}
					}

					const auto blockStart = position;

					position += std::min(blockSize, longest - position);

					for ( ; !remaining.empty() && tempoMap.samplesAt(remaining.front().tick, sampleRate) < position; remaining = remaining.subspan(1) )
					{
						if ( !this->renderUntil(synthesizer, states, tempoMap.samplesAt(remaining.front().tick, sampleRate), rendered) )
						{
							return false;
						}

						playEvent(synthesizer, states, song, remaining.front());
					}

					if ( !this->renderUntil(synthesizer, states, position, rendered) )
					{
						return false;
					}

					if ( tsf_active_voice_count(synthesizer) == 0 || peakOf(std::span{rendered}.subspan(static_cast< size_t >(blockStart) * 2)) <= floor )
					{
						return true;
					}
				}

				/* Still sounding at the limit. NOTE: Not when the song itself was truncated: nothing was added to it. */
				const auto fade = std::span{rendered}.last(static_cast< size_t >(std::min(sampleRate, longest - songSamples)) * 2);

				for ( size_t index = 0; index < fade.size(); ++index )
				{
					fade[index] *= static_cast< float >(fade.size() - index) / static_cast< float >(fade.size());
				}

				return true;
			}

			/**
			 * @brief Renders a song using TinySoundFont for high-quality sample-based output.
			 * @param wave The destination wave (will be stereo).
			 * @param song The song, sorted by time.
			 * @param tempoMap The time of every tick.
			 * @param division Ticks per quarter note.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			renderWithSoundfont (Wave< precision_t > & wave, const Song & song, const TempoMap & tempoMap, uint16_t division) const noexcept
			{
				const auto sampleRate = m_frequency.hz();

				/* An instance of its own, the samples shared with the SoundFont given. NOTE: The SoundFont itself used to
				 * render: tsf_reset() only fades its voices, so the end of a song sounded at the start of the next one
				 * (2026-12-30). tsf_copy() and tsf_close() count the owners without a lock: the caller already keeps two
				 * renderings of one SoundFont apart. */
				const std::unique_ptr< tsf, decltype(&tsf_close) > synthesizer{tsf_copy(m_soundfont), &tsf_close};

				/* 256 voices should be enough for most complex MIDI files, allocated once. */
				if ( synthesizer == nullptr || tsf_set_max_voices(synthesizer.get(), 256) == 0 )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "renderWithSoundfont(), failed to create the synthesizer !");

					return false;
				}

				/* Configure TSF for stereo interleaved output. */
				tsf_set_output(synthesizer.get(), TSF_STEREO_INTERLEAVED, static_cast< int >(sampleRate), 0.0F);

				/* The channels at the General MIDI power-on values: the song changes them when it says so. */
				PerChannel< ChannelState > states{};

				initializeSoundfont(synthesizer.get(), states);

				/* The song, a quarter note after its last note: then what still rings. */
				const uint32_t songSamples = renderedSampleCount(lastEndTick(song.notes), division, tempoMap, sampleRate);
				const auto timeline = buildTimeline(song);

				/* Use a float accumulator buffer for rendering to preserve peaks before normalization. */
				std::vector< float > floatAccumulator;
				floatAccumulator.reserve((static_cast< size_t >(songSamples) + (static_cast< size_t >(MaxRingOutSeconds) * sampleRate)) * 2);

				/* Process the events in order, render the samples between them. */
				size_t played = 0;

				for ( ; played < timeline.size() && tempoMap.samplesAt(timeline[played].tick, sampleRate) <= songSamples; ++played )
				{
					if ( !this->renderUntil(synthesizer.get(), states, tempoMap.samplesAt(timeline[played].tick, sampleRate), floatAccumulator) )
					{
						return false;
					}

					playEvent(synthesizer.get(), states, song, timeline[played]);
				}

				/* Render any remaining samples after all events, then the ring-out. */
				if ( !this->renderUntil(synthesizer.get(), states, songSamples, floatAccumulator) || !this->renderRingOut(synthesizer.get(), states, song, std::span{timeline}.subspan(played), tempoMap, floatAccumulator) )
				{
					return false;
				}

				/* Initialize the wave as stereo. */
				if ( !wave.initialize(floatAccumulator.size() / 2, Channels::Stereo, m_frequency) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "renderWithSoundfont(), failed to initialize wave !");

					return false;
				}

				/* Find peak amplitude for normalization. */
				const float peakAmplitude = peakOf(floatAccumulator);

				/* Calculate normalization factor (with headroom to avoid clipping). */
				constexpr float TargetPeak = 0.95F;  /* Leave 5% headroom. */
				const float normalizationFactor = (std::isfinite(peakAmplitude) && peakAmplitude > 0.0F) ? (TargetPeak / peakAmplitude) : 1.0F;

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

			/**
			 * @brief Converts a sample or tick count computed in floating point to uint32_t, saturated.
			 * @note A plain conversion of a value beyond uint32_t is undefined behaviour, and a few bytes of delta time
			 * reach it (a 4-byte delta is 2^28 ticks). NaN and negative values give 0.
			 * @param value The value.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t
			saturatedUInt32 (double value) noexcept
			{
				constexpr auto Maximum = static_cast< double >(std::numeric_limits< uint32_t >::max());

				if ( !(value > 0.0) )
				{
					return 0;
				}

				return value >= Maximum ? std::numeric_limits< uint32_t >::max() : static_cast< uint32_t >(value);
			}

			/**
			 * @brief Returns the tick the last note ends at.
			 * @param notes The notes.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t
			lastEndTick (const std::vector< MIDINote > & notes) noexcept
			{
				uint32_t last = 0;

				for ( const auto & note : notes )
				{
					last = std::max(last, note.endTick);
				}

				return last;
			}

			/**
			 * @brief Returns the length of the longest rendering, MaxDurationSeconds, in samples.
			 * @param sampleRate The sample rate in Hz.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t
			maxSampleCount (uint32_t sampleRate) noexcept
			{
				return static_cast< uint32_t >(std::min< uint64_t >(static_cast< uint64_t >(MaxDurationSeconds) * sampleRate, std::numeric_limits< uint32_t >::max()));
			}

			/**
			 * @brief Returns the length of the rendering in samples: the last note's end plus a release tail, at most
			 * MaxDurationSeconds (beyond it the rendering is truncated, with a warning).
			 * @param lastTick The last note's end tick.
			 * @param tailTicks The release tail in ticks.
			 * @param tempoMap The time of every tick.
			 * @param sampleRate The sample rate in Hz.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t
			renderedSampleCount (uint32_t lastTick, uint32_t tailTicks, const TempoMap & tempoMap, uint32_t sampleRate) noexcept
			{
				/* The end tick saturates instead of wrapping (a last note near the uint32_t limit). */
				const auto endTick = static_cast< uint32_t >(std::min< uint64_t >(static_cast< uint64_t >(lastTick) + tailTicks, std::numeric_limits< uint32_t >::max()));
				const auto samples = tempoMap.samplesAt(endTick, sampleRate);
				const auto maxSamples = maxSampleCount(sampleRate);

				if ( samples > maxSamples )
				{
					Logging::warning("WaveFactory::FileFormatMIDI", std::string{"renderedSampleCount(), the MIDI duration exceeds the "} + std::to_string(MaxDurationSeconds) + " s limit, the rendering is truncated.");

					return maxSamples;
				}

				return samples;
			}

			/**
			 * @brief What the additive renderer reads at each sample, computed from the state of the channel when it changes.
			 */
			struct AdditiveControls
			{
				/**
				 * @brief Computes the values.
				 * @param state The state of the channel.
				 * @param sampleRate The sample rate in Hz.
				 */
				AdditiveControls (const ChannelState & state, float sampleRate) noexcept
					: bendMultiplier{std::exp2(state.pitchOffset() / 12.0F)},
					vibratoDepth{state.vibratoDepth()},
					tremoloDepth{static_cast< float >(state.tremoloDepth) / 127.0F},
					filterCutoff{Synth::filterCutoffToCoefficient(state.filterCutoff, sampleRate)},
					filterResonance{Synth::filterResonanceToFeedback(state.filterResonance)}
				{
					const float panAngle = static_cast< float >(state.pan) / 127.0F * 1.5707963F;

					leftGain = state.gain() * Math::cosine(panAngle);
					rightGain = state.gain() * Math::sine(panAngle);
				}

				float bendMultiplier;
				float vibratoDepth;
				float tremoloDepth;
				float filterCutoff;	   /* Paul Kellett's 2-pole resonant low-pass (Synthesizer::applyResonantFilterSample()). */
				float filterResonance;
				float leftGain{0.0F};  /* The pan, the volume and the expression. */
				float rightGain{0.0F};
			};

			/** @brief A control event and the sample it applies at. */
			struct TimedControl
			{
				const ControlEvent * event{nullptr}; /* In the song, which outlives the rendering. */
				uint32_t sample{0};
			};

			/** @brief What does not change during a note of the additive renderer. */
			struct AdditiveVoice
			{
				uint32_t startSample{0};
				uint32_t sampleCount{0};
				uint32_t portamentoSamples{0}; /* The length of the glide, 0 without one. */
				float baseFrequency{0.0F};
				float previousFrequency{0.0F}; /* Where the glide starts. */
				float baseAmplitude{0.0F};
				float attack{0.0F};
				float decay{0.0F};
				float sustain{0.0F};
				float release{0.0F};
				InstrumentFamily family{};

				/**
				 * @brief Returns the frequency of the note at a sample, the glide from the previous note included.
				 * @param localSample The sample, from the start of the note.
				 * @return float In Hz.
				 */
				[[nodiscard]]
				float
				frequencyAt (uint32_t localSample) const noexcept
				{
					if ( localSample >= portamentoSamples ) [[likely]]
					{
						return baseFrequency;
					}

					/* Logarithmic interpolation for musical pitch glide (both frequencies are above 0). */
					const float glideProgress = static_cast< float >(localSample) / static_cast< float >(portamentoSamples);

					return previousFrequency * std::exp2(glideProgress * std::log2(baseFrequency / previousFrequency));
				}
			};

			/**
			 * @brief Prepares a note: its pitch, its glide, its instrument and its envelope.
			 * @param note The note.
			 * @param sampleCount The length of the note in samples, not 0.
			 * @param state The state of its channel when it starts. A program change does not touch a note already sounding.
			 * @param previousFrequency The frequency of the previous note of the channel, 0 without one.
			 * @return AdditiveVoice Its startSample left to the caller.
			 */
			[[nodiscard]]
			AdditiveVoice
			prepareVoice (const MIDINote & note, uint32_t sampleCount, const ChannelState & state, float previousFrequency) const noexcept
			{
				const auto sampleRate = static_cast< float >(m_frequency.hz());
				const float duration = static_cast< float >(sampleCount) / sampleRate;

				AdditiveVoice voice;
				voice.sampleCount = sampleCount;
				voice.baseFrequency = Synth::noteToFrequency(note.noteNumber);
				voice.previousFrequency = previousFrequency;
				voice.baseAmplitude = static_cast< float >(note.velocity) / 127.0F * 0.25F;
				voice.family = Synth::getInstrumentFamily(state.program);

				getADSRForFamily(voice.family, duration, voice.attack, voice.decay, voice.sustain, voice.release);

				/* Portamento glides from the previous note's frequency to this note's frequency. */
				if ( previousFrequency > 0.0F && state.portamentoOn && state.portamentoTime > 0 )
				{
					voice.portamentoSamples = static_cast< uint32_t >(Synth::portamentoTimeToSeconds(state.portamentoTime) * sampleRate);
				}

				return voice;
			}

			/**
			 * @brief Renders a note with the additive synthesizer: its waveform, and its channel as it changes meanwhile.
			 * @param voice The note.
			 * @param state The state of its channel when it starts.
			 * @param controls The control events of the channel after that.
			 * @param output The song, stereo interleaved: the note is added to it.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderVoice (const AdditiveVoice & voice, ChannelState state, std::span< const TimedControl > controls, std::span< precision_t > output) const noexcept
			{
				/* Control update interval in samples (update controls every ~5ms). */
				constexpr uint32_t ControlUpdateInterval = 256;
				constexpr float VibratoRate = 5.5F; /* Hz - typical vibrato speed. */
				constexpr float MaxVibratoDepth = 0.02F;
				constexpr float TremoloRate = 5.0F; /* Hz - a tremolo is typically 4-7 Hz. */

				const auto sampleRate = m_frequency.hz();
				const auto sampleRateF = static_cast< float >(sampleRate);

				AdditiveControls current{state, sampleRateF};
				FilterState filterState{};

				/* The cycles of the note elapsed, never wrapped: a partial below the note, or beside it, spans several of them. */
				double cycles = 0.0;

				for ( uint32_t localSample = 0; localSample < voice.sampleCount; ++localSample )
				{
					const uint32_t globalSample = voice.startSample + localSample;

					/* Update control values periodically (not every sample); the stop is checked at the same pace. */
					if ( localSample % ControlUpdateInterval == 0 )
					{
						if ( m_stopToken.stop_requested() )
						{
							return false;
						}

						if ( applyControlsUntil(globalSample, controls, state) )
						{
							current = AdditiveControls{state, sampleRateF};
						}
					}

					const float time = static_cast< float >(localSample) / sampleRateF;

					/* Tremolo (amplitude modulation) from CC#92: between (1.0 - depth) and 1.0. */
					const float tremoloMultiplier = 1.0F - (current.tremoloDepth * 0.5F * (1.0F - Math::sine(2.0F * std::numbers::pi_v< float > * TremoloRate * time)));
					const float envelope = Synth::calculateEnvelopeSample(localSample, sampleRate, voice.sampleCount, voice.attack, voice.decay, voice.sustain, voice.release);
					const float amplitude = voice.baseAmplitude * envelope * tremoloMultiplier;

					/* The frequency: the glide, the bend and the vibrato (CC#1, channel pressure). */
					const float vibratoMultiplier = 1.0F + (MaxVibratoDepth * current.vibratoDepth * Math::sine(2.0F * std::numbers::pi_v< float > * VibratoRate * time));
					const float frequency = voice.frequencyAt(localSample) * current.bendMultiplier * vibratoMultiplier;
					const float wave = amplitude * Synth::generateWaveformSample(voice.family, cycles, frequency / (sampleRateF * 0.5F));
					const float sample = Synth::applyResonantFilterSample(wave, current.filterCutoff, current.filterResonance, filterState);

					cycles += static_cast< double >(frequency / sampleRateF);

					/* Mix into stereo output. A non-finite sample is dropped, a contribution clipped BEFORE its conversion to
					 * an integer (out of range, the conversion is undefined behaviour). */
					const size_t stereoIndex = static_cast< size_t >(globalSample) * 2;

					if ( std::isfinite(sample) && stereoIndex + 1 < output.size() ) [[likely]]
					{
						mixSample(output[stereoIndex], sample * current.leftGain);
						mixSample(output[stereoIndex + 1], sample * current.rightGain);
					}
				}

				return true;
			}

			/** @brief A hit of the percussion channel. */
			struct DrumHit
			{
				std::span< const float > sound; /* Mono, in the kit. */
				uint32_t startSample{0};
				float amplitude{0.0F};
				bool isCut{false}; /* By the next hit on its voice. */
			};

			/** @brief The number of notes of a MIDI channel. */
			static constexpr size_t NoteCount{128};

			/** @brief The sound of each percussion note a song plays (NoteCount), the others empty. */
			using DrumKit = std::vector< std::vector< float > >;

			/**
			 * @brief Generates the drums a song plays.
			 * @param notes The notes of the song.
			 * @return DrumKit
			 */
			[[nodiscard]]
			DrumKit
			buildDrumKit (const std::vector< MIDINote > & notes) const noexcept
			{
				std::vector< bool > isPlayed(NoteCount, false);
				DrumKit kit(NoteCount);

				for ( const auto & note : notes )
				{
					if ( note.channel == PercussionChannel )
					{
						isPlayed[note.noteNumber & 0x7FU] = true;
					}
				}

				for ( uint8_t note = 0; note < NoteCount; ++note )
				{
					if ( isPlayed[note] )
					{
						kit[note] = DrumSynthesizer::render(note, m_frequency.hz());
					}
				}

				return kit;
			}

			/**
			 * @brief Places the hits of the percussion channel, each one cut by the next one on its voice.
			 * @note The cut bounds the cost to the voices of the kit, whatever the number of notes.
			 * @param song The song, sorted by time.
			 * @param tempoMap The time of every tick.
			 * @param kit The drums of the song. The hits point to them.
			 * @return std::vector< DrumHit > One per note of the song, silent for a note of another channel.
			 */
			[[nodiscard]]
			std::vector< DrumHit >
			placeDrumHits (const Song & song, const TempoMap & tempoMap, const DrumKit & kit) const noexcept
			{
				std::vector< DrumHit > hits(song.notes.size());
				std::vector< uint32_t > nextStarts(NoteCount, std::numeric_limits< uint32_t >::max());

				for ( size_t index = song.notes.size(); index-- > 0; )
				{
					const auto & note = song.notes[index];

					if ( note.channel != PercussionChannel )
					{
						continue;
					}

					const std::span< const float > sound{kit[note.noteNumber & 0x7FU]};
					auto & hit = hits[index];
					auto & nextStart = nextStarts[DrumSynthesizer::voiceOf(note.noteNumber & 0x7FU)];

					hit.startSample = tempoMap.samplesAt(note.startTick, m_frequency.hz());
					hit.isCut = nextStart - hit.startSample < sound.size();
					hit.sound = sound.first(std::min< size_t >(sound.size(), nextStart - hit.startSample));
					hit.amplitude = static_cast< float >(note.velocity) / 127.0F * DrumGain;
					nextStart = hit.startSample;
				}

				return hits;
			}

			/**
			 * @brief Renders a hit of the percussion channel: its volume, its expression and its pan as they change meanwhile.
			 * @param hit The hit.
			 * @param state The state of the channel when it starts.
			 * @param controls The control events of the channel after that.
			 * @param output The song, stereo interleaved: the hit is added to it.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderDrumHit (const DrumHit & hit, ChannelState state, std::span< const TimedControl > controls, std::span< precision_t > output) const noexcept
			{
				constexpr size_t ControlUpdateInterval = 256;

				/* The fade of a hit cut by the next one: 3 ms. */
				const size_t fadeSize = hit.isCut ? std::min< size_t >(hit.sound.size(), (m_frequency.hz() * 3U) / 1000U) : 0;
				const auto sampleRate = static_cast< float >(m_frequency.hz());
				AdditiveControls current{state, sampleRate};

				for ( size_t index = 0; index < hit.sound.size(); ++index )
				{
					const size_t stereoIndex = (hit.startSample + index) * 2;

					if ( stereoIndex + 1 >= output.size() )
					{
						break;
					}

					if ( index % ControlUpdateInterval == 0 )
					{
						if ( m_stopToken.stop_requested() )
						{
							return false;
						}

						if ( applyControlsUntil(static_cast< uint32_t >(hit.startSample + index), controls, state) )
						{
							current = AdditiveControls{state, sampleRate};
						}
					}

					const size_t left = hit.sound.size() - index;
					const float fade = left < fadeSize ? static_cast< float >(left) / static_cast< float >(fadeSize) : 1.0F;
					const float sample = hit.sound[index] * hit.amplitude * fade;

					mixSample(output[stereoIndex], sample * current.leftGain);
					mixSample(output[stereoIndex + 1], sample * current.rightGain);
				}

				return true;
			}

			/**
			 * @brief Applies the control events up to a sample.
			 * @param sample The sample, in the song.
			 * @param controls The control events to come. The ones applied leave it.
			 * @param state The state of the channel.
			 * @return bool True when an event was applied.
			 */
			[[nodiscard]]
			static
			bool
			applyControlsUntil (uint32_t sample, std::span< const TimedControl > & controls, ChannelState & state) noexcept
			{
				bool isChanged = false;

				while ( !controls.empty() && controls.front().sample <= sample )
				{
					state.apply(*controls.front().event);
					controls = controls.subspan(1);
					isChanged = true;
				}

				return isChanged;
			}

			/**
			 * @brief Renders a song to a stereo Wave with full MIDI controller support.
			 * @param wave The destination wave (will be stereo).
			 * @param song The song, sorted by time. The additive renderer changes the ends of its notes.
			 * @param tempoMap The time of every tick.
			 * @param division Ticks per quarter note.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			renderToWave (Wave< precision_t > & wave, Song & song, const TempoMap & tempoMap, uint16_t division) const noexcept
			{
				/* If a SoundFont is available, use sample-based rendering. */
				if ( m_soundfont != nullptr )
				{
					return this->renderWithSoundfont(wave, song, tempoMap, division);
				}

				/* Otherwise, fall back to additive synthesis. */
				const auto sampleRate = m_frequency.hz();

				applyPedalAndChannelOffs(song);

				const auto kit = this->buildDrumKit(song.notes);
				const auto drumHits = this->placeDrumHits(song, tempoMap, kit);

				/* Add a small tail for release, or the time the last drums ring. */
				uint32_t totalSamples = renderedSampleCount(lastEndTick(song.notes), division / 2U, tempoMap, sampleRate);

				for ( const auto & hit : drumHits )
				{
					const auto end = static_cast< uint64_t >(hit.startSample) + hit.sound.size();

					totalSamples = std::max(totalSamples, static_cast< uint32_t >(std::min< uint64_t >(end, maxSampleCount(sampleRate))));
				}

				/* Initialize the wave as stereo. */
				if ( !wave.initialize(totalSamples, Channels::Stereo, m_frequency) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "renderToWave(), failed to initialize wave !");

					return false;
				}

				/* Clear the wave data. */
				std::fill(wave.data().begin(), wave.data().end(), precision_t{0});

				/* The polyphony bound (owner decision 2026-10-27): the cost is MaxAdditiveVoices × the duration at most. */
				if ( const auto stolen = stealOldestVoices(song.notes); stolen > 0 )
				{
					Logging::info("WaveFactory::FileFormatMIDI", "renderToWave(), " + std::to_string(stolen) + " note(s) cut beyond the polyphony of " + std::to_string(MaxAdditiveVoices) + " voices.");
				}

				/* The control events of each channel, with the sample each one applies at. */
				PerChannel< std::vector< TimedControl > > channelControls;

				for ( const auto & event : song.controlEvents )
				{
					channelControls[event.channel].push_back({.event = &event, .sample = tempoMap.samplesAt(event.tick, sampleRate)});
				}

				if ( !this->renderNotes(song, tempoMap, channelControls, drumHits, wave.data()) )
				{
					Logging::info("WaveFactory::FileFormatMIDI", "renderToWave(), stopped.");

					return false;
				}

				/* Normalize the stereo output. */
				Processor processor{wave};
				processor.normalize();
				processor.toWave(wave);

				return true;
			}

			/**
			 * @brief Renders every note of a song with the additive synthesizer.
			 * @param song The song, sorted by time.
			 * @param tempoMap The time of every tick.
			 * @param channelControls The control events of each channel, by time.
			 * @param drumHits The hit of each note of the percussion channel.
			 * @param output The song, stereo interleaved: the notes are added to it.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderNotes (const Song & song, const TempoMap & tempoMap, const PerChannel< std::vector< TimedControl > > & channelControls, const std::vector< DrumHit > & drumHits, std::span< precision_t > output) const noexcept
			{
				const auto sampleRate = m_frequency.hz();
				const auto totalSamples = static_cast< uint32_t >(output.size() / 2);

				/* The frequency of the last note of each channel, for the portamento. */
				PerChannel< float > lastFrequencies;

				/* Each channel as the note being rendered finds it: the notes come by start, the channels only move forward. */
				PerChannel< ChannelState > states{};
				PerChannel< size_t > nextControls{};

				for ( size_t index = 0; index < song.notes.size(); ++index )
				{
					const auto & note = song.notes[index];
					const std::span< const TimedControl > controls{channelControls[note.channel]};
					auto & state = states[note.channel];
					auto & nextControl = nextControls[note.channel];

					/* A control on the tick of the note comes first. */
					while ( nextControl < controls.size() && controls[nextControl].event->tick <= note.startTick )
					{
						state.apply(*controls[nextControl].event);
						++nextControl;
					}

					if ( note.channel == PercussionChannel )
					{
						if ( !this->renderDrumHit(drumHits[index], state, controls.subspan(nextControl), output) )
						{
							return false;
						}

						continue;
					}

					const uint32_t startSample = tempoMap.samplesAt(note.startTick, sampleRate);
					const uint32_t endSample = std::min(tempoMap.samplesAt(note.endTick, sampleRate), totalSamples);

					if ( endSample <= startSample ) [[unlikely]]
					{
						continue;
					}

					auto voice = this->prepareVoice(note, endSample - startSample, state, lastFrequencies[note.channel]);
					voice.startSample = startSample;

					lastFrequencies[note.channel] = voice.baseFrequency;

					if ( !this->renderVoice(voice, state, controls.subspan(nextControl), output) )
					{
						return false;
					}
				}

				return true;
			}

			/**
			 * @brief Adds a contribution to a sample of the output, saturated for an integer format.
			 * @param destination The sample of the output.
			 * @param contribution The contribution, finite.
			 */
			static
			void
			mixSample (precision_t & destination, float contribution) noexcept
			{
				if constexpr ( std::is_floating_point_v< precision_t > )
				{
					destination += static_cast< precision_t >(contribution);
				}
				else
				{
					constexpr auto Lowest = static_cast< int32_t >(std::numeric_limits< precision_t >::lowest());
					constexpr auto Highest = static_cast< int32_t >(std::numeric_limits< precision_t >::max());
					const auto added = static_cast< int32_t >(std::clamp(contribution, -1.0F, 1.0F) * static_cast< float >(Highest));

					destination = static_cast< precision_t >(std::clamp(static_cast< int32_t >(destination) + added, Lowest, Highest));
				}
			}

			/** @brief The longest rendering in seconds, both renderers (a 36-byte file can declare any duration;
			 * 30 minutes cost ~1.35 GB in the additive renderer at 48 kHz). */
			static constexpr uint32_t MaxDurationSeconds{30 * 60};

			/** @brief The level of the generated drums, where a note of the additive renderer has 0.25. */
			static constexpr float DrumGain{0.45F};

			/** @brief The longest time a SoundFont rings after the song, in seconds. */
			static constexpr uint32_t MaxRingOutSeconds{10};

			/** @brief The level under which it is inaudible, against the peak of the song: -80 dB. */
			static constexpr float RingOutFloor{0.0001F};

			Frequency m_frequency{Frequency::PCM48000Hz};
			tsf * m_soundfont{nullptr};
			std::stop_token m_stopToken;
	};
}
