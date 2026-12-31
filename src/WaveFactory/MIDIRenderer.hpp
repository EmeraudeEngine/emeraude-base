/*
 * src/WaveFactory/MIDIRenderer.hpp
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
#include <compare>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <istream>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <numbers>
#include <optional>
#include <ranges>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "tsf.h"

/* Local inclusions for usages. */
#include "DLSSoundBank.hpp"
#include "DrumSynthesizer.hpp"
#include "IO/MemoryStreamBuffer.hpp"
#include "Logging/Logging.hpp"
#include "Math/Base.hpp"
#include "InstrumentSynthesizer.hpp"
#include "SendEffects.hpp"
#include "StaticVector.hpp"
#include "Synthesizer.hpp"
#include "WaveFactory/Types.hpp"

namespace EmEn::Base::WaveFactory
{
	/**
	 * @brief Reads a MIDI song, then renders it block after block: whole at once, or while it plays.
	 * @note Two renderers, one reading of the file: a SoundFont through TinySoundFont, or the additive synthesizer when
	 * there is none. Both follow the state of each channel over time (ChannelState), never its state at the end of the file.
	 * Its messages have the name of the file format, FileFormatMIDI. One thread at a time uses an object.
	 */
	class MIDIRenderer final
	{
		public:

			/** @brief The additive renderer's polyphony (owner decision 2026-10-27, as TinySoundFont's
			 * tsf_set_max_voices(256)): beyond it, a starting note steals the oldest sounding voice. */
			static constexpr size_t MaxAdditiveVoices{256};

			/** @brief The level a song is brought to: 5 % are left. */
			static constexpr float TargetPeak{0.95F};

			/** @brief What estimate() finds. */
			struct Estimation
			{
				double seconds{0.0}; /* The length, what rings after the song included. */
				float peak{0.0F};	 /* The highest absolute value. */

				/** @brief Returns the gain that brings the song to TargetPeak. */
				[[nodiscard]]
				float
				gain () const noexcept
				{
					return peak > 0.0F ? TargetPeak / peak : 1.0F;
				}
			};

			/**
			 * @brief Constructs a renderer without a song: open() gives it one.
			 * @param options The frequency, the SoundFont (not owned: it outlives the renderer, and several renderers
			 * may use it at the same time, on their own threads) and the stop token, asked at
			 * each stretch of the song.
			 */
			explicit
			MIDIRenderer (const ReadOptions & options) noexcept
				: m_frequency{options.synthesisFrequency},
				m_soundfont{options.soundfont},
				m_stopToken{options.stopToken}
			{

			}

			/* The song being played points to the song read. */
			MIDIRenderer (const MIDIRenderer &) = delete;
			MIDIRenderer (MIDIRenderer &&) = delete;
			MIDIRenderer & operator= (const MIDIRenderer &) = delete;
			MIDIRenderer & operator= (MIDIRenderer &&) = delete;
			~MIDIRenderer () = default;

			/**
			 * @brief Reads a song and gets ready to render it from its start.
			 * @note A damaged file plays the tracks it holds, with a warning (owner decision 2026-12-30).
			 * @param file A MIDI file, or a RMID one. It is not needed any more afterwards.
			 * @return bool False, with an error, when there is nothing to play.
			 */
			[[nodiscard]]
			bool
			open (std::span< const std::byte > file) noexcept
			{
				m_additive.reset();
				m_sampled.reset();
				m_embeddedBank.reset();
				m_song = {};
				m_isPrepared = false;

				/* Detect and unwrap RMID (Resource Interchange File Format MIDI) — a Microsoft container
				 * that wraps a standard SMF inside a RIFF chunk. Layout is:
				 *   [0..3]   "RIFF"
				 *   [4..7]   uint32 LE: total file size minus 8
				 *   [8..11]  "RMID"
				 *   [12..15] "data"
				 *   [16..19] uint32 LE: SMF payload size
				 *   [20..N]  standard SMF starting with "MThd" */
				const auto hasTag = [file] (size_t offset, std::string_view tag) {
					return std::memcmp(file.subspan(offset, tag.size()).data(), tag.data(), tag.size()) == 0;
				};

				if ( file.size() >= 20 && hasTag(0, "RIFF") && hasTag(8, "RMID") && hasTag(12, "data") )
				{
					/* The RMID's own DLS bank, converted to a SoundFont (owner decision 2026-10-27). */
					m_embeddedBank = loadEmbeddedBank(file);
					file = file.subspan(20);
				}

				/* NOTE: The stream buffer reads memory it could write: a copy, a few tens of kilobytes. */
				std::string smf(file.size(), '\0');
				std::memcpy(smf.data(), file.data(), smf.size());

				IO::MemoryStreamBuffer memory{smf};
				std::istream input{&memory};

				MIDIHeader header;

				return this->readSong(input, header) && this->prepare(header.division) && this->start();
			}

			/**
			 * @brief Renders the next samples of the song, its level untouched.
			 * @param output Where, stereo interleaved.
			 * @return size_t The samples written, on each side. Fewer than asked: the song is over (isFinished()), or a stop
			 * was requested.
			 */
			[[nodiscard]]
			size_t
			render (std::span< float > output) noexcept
			{
				size_t written = 0;

				while ( output.size() - written >= 2 )
				{
					if ( m_ready.empty() && !this->renderStretch() )
					{
						break;
					}

					const auto count = std::min(m_ready.size(), (output.size() - written) / 2 * 2);

					std::ranges::copy(m_ready.first(count), output.subspan(written).begin());

					m_ready = m_ready.subspan(count);
					written += count;
				}

				return written / 2;
			}

			/**
			 * @brief Renders the next samples of the song, ready to be played.
			 * @note The gain comes from an estimation (estimate()): what is above TargetPeak bends towards 1 instead of
			 * being cut.
			 * @param output Where, stereo interleaved.
			 * @param gain The gain.
			 * @return size_t As the other one.
			 */
			[[nodiscard]]
			size_t
			render (std::span< int16_t > output, float gain) noexcept
			{
				std::array< float, MixBus::MaxFrames * 2 > block{};
				size_t written = 0;

				while ( output.size() / 2 > written )
				{
					const auto wanted = std::min(MixBus::MaxFrames, (output.size() / 2) - written);
					const auto frames = this->render(std::span{block}.first(wanted * 2));

					std::ranges::transform(std::span{block}.first(frames * 2), output.subspan(written * 2).begin(), [gain] (float sample) {
						return static_cast< int16_t >(limit(sample * gain) * static_cast< float >(std::numeric_limits< int16_t >::max()));
					});

					written += frames;

					if ( frames < wanted )
					{
						break;
					}
				}

				return written;
			}

			/**
			 * @brief Goes to a position of the song.
			 * @note The song is rendered again from PreRollSeconds before it, for nothing: what sounds there has started, and the
			 * reverb is in it. A note held for longer starts there.
			 * @param frame The position, in samples. Beyond the end of the song, its end.
			 * @return bool False when a stop was requested, or without a song.
			 */
			[[nodiscard]]
			bool
			seek (uint32_t frame) noexcept
			{
				if ( !this->start() )
				{
					return false;
				}

				const auto target = std::min(frame, m_songFrames);
				const auto preRoll = PreRollSeconds * m_frequency.hz();

				/* On the grid of the additive renderer (nextStretch()). */
				this->skipTo(target > preRoll ? (target - preRoll) / static_cast< uint32_t >(InstrumentSynthesizer::BlockSize) * static_cast< uint32_t >(InstrumentSynthesizer::BlockSize) : 0);

				std::array< float, MixBus::MaxFrames * 2 > lost{};

				while ( this->position() < target )
				{
					const auto wanted = std::min< size_t >(MixBus::MaxFrames, target - this->position());

					if ( this->render(std::span{lost}.first(wanted * 2)) < wanted )
					{
						return m_isFinished;
					}
				}

				return true;
			}

			/** @brief Returns the position of the next sample rendered. */
			[[nodiscard]]
			uint32_t
			position () const noexcept
			{
				return m_position - static_cast< uint32_t >(m_ready.size() / 2);
			}

			/** @brief Returns the length of the song in samples, without what rings after it. */
			[[nodiscard]]
			uint32_t
			songFrames () const noexcept
			{
				return m_songFrames;
			}

			/** @brief Returns the position after which nothing was heard, so far. */
			[[nodiscard]]
			uint32_t
			heardFrames () const noexcept
			{
				return m_heardFrames;
			}

			/** @brief Returns the highest absolute value rendered so far. */
			[[nodiscard]]
			float
			peak () const noexcept
			{
				return m_peak;
			}

			/** @brief Returns whether the song was rendered to its end. */
			[[nodiscard]]
			bool
			isFinished () const noexcept
			{
				return m_isFinished && m_ready.empty();
			}

			/**
			 * @brief Finds the level and the length of a song without rendering it in full quality: at 11 025 Hz.
			 * @note The peak is within 2 dB, for a fifth of the time (measured on 63 songs, both renderers, 2026-12-31).
			 * @param file The file.
			 * @param options The options its rendering will have.
			 * @return std::optional< Estimation > Nothing when there is nothing to play, or when a stop was requested.
			 */
			[[nodiscard]]
			static
			std::optional< Estimation >
			estimate (std::span< const std::byte > file, const ReadOptions & options) noexcept
			{
				auto quickOptions = options;

				quickOptions.synthesisFrequency = Frequency::PCM11025Hz;

				MIDIRenderer renderer{quickOptions};

				if ( !renderer.open(file) )
				{
					return std::nullopt;
				}

				std::array< float, MixBus::MaxFrames * 2 > lost{};

				while ( renderer.render(lost) == MixBus::MaxFrames )
				{
				}

				if ( !renderer.isFinished() )
				{
					return std::nullopt;
				}

				return Estimation{
					.seconds = static_cast< double >(std::max(renderer.songFrames(), renderer.heardFrames())) / static_cast< double >(quickOptions.synthesisFrequency.hz()),
					.peak = renderer.peak()
				};
			}

			/**
			 * @brief Bounds the polyphony of a note list to MaxAdditiveVoices: a note that starts while MaxAdditiveVoices
			 * notes sound cuts the OLDEST of them (the earliest start) at its own start.
			 * @note Why (2026-10-27): the additive renderer synthesizes every note sample by sample, so its cost is the sum
			 * of the notes' durations — a 4 KB file of ~1 000 notes held 30 minutes cost ~50 minutes of CPU. A stolen
			 * note fades over its last 3 ms. The cost is then bounded by MaxAdditiveVoices × the rendered duration.
			 * @pre The notes are sorted by start (a stable sort: equal starts keep their order, the same on every OS).
			 * @tparam note_t A note with `startSample` and `endSample`, the time it takes to die away included.
			 * @param notes The notes, sorted by start; a stolen note's endSample is lowered.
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
					const auto start = notes[index].startSample;

					sounding.erase(std::remove_if(sounding.begin(), sounding.end(), [&notes, start] (size_t voice) {
						return notes[voice].endSample <= start;
					}), sounding.end());

					if ( sounding.full() )
					{
						notes[sounding.front()].endSample = start;
						sounding.erase(sounding.begin());

						++stolen;
					}

					sounding.push_back(index);
				}

				return stolen;
			}

		private:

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
				static constexpr uint8_t ReverbSend{91};
				static constexpr uint8_t TremoloDepth{92};
				static constexpr uint8_t ChorusSend{93};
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
				uint8_t reverbSend{40};		 /* CC#91, the power-on value of General MIDI 2. */
				uint8_t chorusSend{0};		 /* CC#93, the same. */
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

							case Controller::ReverbSend :
								reverbSend = value;
								break;

							case Controller::ChorusSend :
								chorusSend = value;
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
			using Synth = Synthesizer< float >;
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
						const auto next = std::ranges::upper_bound(m_segments, tick, {}, &Segment::tick);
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

				std::ranges::stable_sort(song.notes, {}, &MIDINote::startTick);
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

				while ( true )
				{
					const int rawByte = stream.get();

					/* Handle EOF to prevent infinite loop on truncated files. */
					if ( rawByte == std::istream::traits_type::eof() || !stream.good() ) [[unlikely]]
					{
						break;
					}

					value = (value << 7U) | (static_cast< uint32_t >(rawByte) & 0x7FU);

					/* The last byte has no high bit. */
					if ( (static_cast< uint32_t >(rawByte) & 0x80U) == 0 )
					{
						break;
					}
				}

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
			static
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
				if ( (header.division & 0x8000U) != 0 )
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

				for ( auto & note : song.notes | std::views::reverse )
				{
					const auto & pedal = pedals[note.channel];
					auto & nextStart = nextStarts[(static_cast< size_t >(note.channel) * 128) + note.noteNumber];

					/* The pedal as it stands when the note ends: the changes alternate, so the one after a pedal down is its release. */
					const auto next = std::ranges::upper_bound(pedal, note.endTick, {}, &PedalChange::tick);

					if ( next != pedal.cbegin() && std::prev(next)->isDown )
					{
						const auto pedalUp = next != pedal.cend() ? next->tick : lastTick;

						note.endTick = std::max(note.endTick, std::min(pedalUp, nextStart));
					}

					const auto & offs = channelOffs[note.channel];

					if ( const auto off = std::ranges::upper_bound(offs, note.startTick); off != offs.cend() )
					{
						note.endTick = std::min(note.endTick, *off);
					}

					nextStart = note.startTick;
				}
			}

			/** @brief A sample, on both sides. */
			struct StereoSample
			{
				float left{0.0F};
				float right{0.0F};
			};

			/** @brief What a sample sends to the effects. */
			struct SentSample
			{
				float reverb{0.0F};
				float chorus{0.0F};
			};

			/** @brief A short stretch of a song being mixed: what is heard, and what the channels send to the effects. */
			class MixBus final
			{
				public:

					/** @brief The longest stretch, in samples: the controls of the channels are read once for each. */
					static constexpr size_t MaxFrames{256};

					/** @param sampleRate The sample rate in Hz. */
					explicit
					MixBus (uint32_t sampleRate) noexcept
						: m_effects{sampleRate}
					{

					}

					/**
					 * @brief Adds a sample to the stretch.
					 * @param frame Its position in the stretch, below MaxFrames.
					 * @param sample The sample.
					 */
					void
					add (size_t frame, const StereoSample & sample) noexcept
					{
						const std::span< float > dry{m_dry};

						dry[frame * 2] += sample.left;
						dry[(frame * 2) + 1] += sample.right;
					}

					/**
					 * @brief Sends a sample to the effects.
					 * @param frame Its position in the stretch, below MaxFrames.
					 * @param sample The sample.
					 */
					void
					send (size_t frame, const SentSample & sample) noexcept
					{
						std::span{m_reverbSend}[frame] += sample.reverb;
						std::span{m_chorusSend}[frame] += sample.chorus;
					}

					/**
					 * @brief Ends the stretch: its effects are added, and the next one starts silent.
					 * @param output Where it is written, stereo interleaved, MaxFrames samples at most. A non-finite sample is silence.
					 * @return float The highest absolute value written.
					 */
					float
					finish (std::span< float > output) noexcept
					{
						const auto frames = output.size() / 2;
						const auto dry = std::span{m_dry}.first(output.size());
						const auto reverb = std::span{m_reverbSend}.first(frames);
						const auto chorus = std::span{m_chorusSend}.first(frames);
						float peak = 0.0F;

						m_effects.process(reverb, chorus, dry);

						for ( size_t index = 0; index < output.size(); ++index )
						{
							output[index] = std::isfinite(dry[index]) ? dry[index] : 0.0F;
							peak = std::max(peak, std::abs(output[index]));
						}

						std::ranges::fill(dry, 0.0F);
						std::ranges::fill(reverb, 0.0F);
						std::ranges::fill(chorus, 0.0F);

						return peak;
					}

				private:

					SendEffects m_effects;
					std::array< float, MaxFrames * 2 > m_dry{};
					std::array< float, MaxFrames > m_reverbSend{};
					std::array< float, MaxFrames > m_chorusSend{};
			};

			/**
			 * @brief Returns the lock of the copies of the SoundFonts.
			 * @note tsf_copy() and tsf_close() count the owners of the samples without a lock. It is all that two copies
			 * share and write: they render at the same time.
			 */
			[[nodiscard]]
			static
			std::mutex &
			soundfontAccess () noexcept
			{
				static std::mutex access;

				return access;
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

			/** @brief Closes an instance of TinySoundFont. */
			struct SoundfontCloser
			{
				void
				operator() (tsf * synthesizer) const noexcept
				{
					const std::scoped_lock lock{soundfontAccess()};

					tsf_close(synthesizer);
				}
			};

			/**
			 * @brief A song being played by TinySoundFont: an instance for each channel, the samples shared.
			 * @note TinySoundFont mixes its channels, and a channel sends its own part to the effects. An instance uses only the
			 * channel it is there for.
			 */
			struct SoundfontPlayback
			{
				PerChannel< std::unique_ptr< tsf, SoundfontCloser > > synthesizers;
				PerChannel< ChannelState > states{};
				std::span< const TimelineEvent > events; /* The ones to come. */
				MixBus bus;
			};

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
			 * @brief Creates the instances of TinySoundFont a song needs, their channels at the General MIDI power-on values.
			 * @param playback The song.
			 * @return bool False when one could not be created.
			 */
			[[nodiscard]]
			bool
			createSynthesizers (SoundfontPlayback & playback) const noexcept
			{
				for ( uint8_t channel = 0; channel < PerChannel< ChannelState >::Count; ++channel )
				{
					/* An instance of its own, the samples shared with the SoundFont given. NOTE: The SoundFont itself used to
					 * render: tsf_reset() only fades its voices, so the end of a song sounded at the start of the next one
					 * (2026-12-30). */
					auto & synthesizer = playback.synthesizers[channel];
					const auto & state = playback.states[channel];

					{
						const std::scoped_lock lock{soundfontAccess()};

						synthesizer.reset(tsf_copy(this->bank()));
					}

					/* The voices grow with the notes (makeRoomForNote()). */
					if ( synthesizer == nullptr || tsf_set_max_voices(synthesizer.get(), SoundfontVoiceStep) == 0 )
					{
						return false;
					}

					tsf_set_output(synthesizer.get(), TSF_STEREO_INTERLEAVED, static_cast< int >(m_frequency.hz()), 0.0F);
					tsf_channel_set_presetnumber(synthesizer.get(), channel, state.program, channel == PercussionChannel ? 1 : 0);
					tsf_channel_set_pan(synthesizer.get(), channel, static_cast< float >(state.pan) / 127.0F);
					tsf_channel_set_volume(synthesizer.get(), channel, state.gain());
				}

				return true;
			}

			/**
			 * @brief Mixes the next samples of a channel, and sends them to the effects.
			 * @param playback The song.
			 * @param channel The channel.
			 * @param samples Where TinySoundFont writes them, stereo interleaved, MixBus::MaxFrames samples at most.
			 * @param swing Where the vibrato is, in semitones.
			 */
			static
			void
			mixChannel (SoundfontPlayback & playback, uint8_t channel, std::span< float > samples, float swing) noexcept
			{
				auto * synthesizer = playback.synthesizers[channel].get();
				const auto & state = playback.states[channel];

				if ( tsf_active_voice_count(synthesizer) == 0 )
				{
					return;
				}

				const auto frames = samples.size() / 2;

				if ( state.vibratoDepth() > 0.0F )
				{
					/* The tuning the song asks for: the vibrato swings around it. */
					const float tuning = tsf_channel_get_tuning(synthesizer, channel);

					tsf_channel_set_tuning(synthesizer, channel, tuning + (swing * state.vibratoDepth()));
					tsf_render_float(synthesizer, samples.data(), static_cast< int >(frames), 0);
					tsf_channel_set_tuning(synthesizer, channel, tuning);
				}
				else
				{
					tsf_render_float(synthesizer, samples.data(), static_cast< int >(frames), 0);
				}

				const float reverb = static_cast< float >(state.reverbSend) / 127.0F * 0.5F;
				const float chorus = static_cast< float >(state.chorusSend) / 127.0F * 0.5F;

				for ( size_t frame = 0; frame < frames; ++frame )
				{
					const float left = samples[frame * 2];
					const float right = samples[(frame * 2) + 1];

					playback.bus.add(frame, {.left = left, .right = right});
					playback.bus.send(frame, {.reverb = (left + right) * reverb, .chorus = (left + right) * chorus});
				}
			}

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

				std::ranges::sort(timeline, [] (const TimelineEvent & a, const TimelineEvent & b) {
					return std::tie(a.tick, a.type, a.channel, a.noteNumber, a.index) < std::tie(b.tick, b.type, b.channel, b.noteNumber, b.index);
				});

				return timeline;
			}

			/**
			 * @brief Gives a channel the voices of its next note, as long as the song sounds fewer than MaxSoundfontVoices.
			 * @note Beyond, the note takes a voice of its channel that is dying away, as TinySoundFont does. An instance goes
			 * through all its voices at each stretch, the silent ones too: with 256 voices for each of the 16 channels, a song
			 * took twice the time to render (2026-12-31).
			 * @param playback The song.
			 * @param channel The channel.
			 */
			static
			void
			makeRoomForNote (SoundfontPlayback & playback, uint8_t channel) noexcept
			{
				int sounding = 0;

				for ( uint8_t other = 0; other < PerChannel< ChannelState >::Count; ++other )
				{
					sounding += tsf_active_voice_count(playback.synthesizers[other].get());
				}

				if ( sounding >= MaxSoundfontVoices )
				{
					return;
				}

				auto * synthesizer = playback.synthesizers[channel].get();

				/* NOTE: It never takes voices away. Refused, the instance keeps the ones it has. */
				if ( tsf_set_max_voices(synthesizer, tsf_active_voice_count(synthesizer) + SoundfontVoiceStep) == 0 )
				{
					Logging::warning("WaveFactory::FileFormatMIDI", "makeRoomForNote(), no memory for more voices.");
				}
			}

			/**
			 * @brief Plays an event of a song on TinySoundFont.
			 * @param playback Where. The event is applied to the state of its channel.
			 * @param song The song.
			 * @param event The event.
			 */
			static
			void
			playEvent (SoundfontPlayback & playback, const Song & song, const TimelineEvent & event) noexcept
			{
				switch ( event.type )
				{
					case TimelineEvent::Type::Control :
					{
						const auto & control = song.controlEvents[event.index];
						auto & state = playback.states[control.channel];

						state.apply(control);
						sendToSoundfont(playback.synthesizers[control.channel].get(), control, state);
					}
						break;

					case TimelineEvent::Type::NoteOff :
						tsf_channel_note_off(playback.synthesizers[event.channel].get(), event.channel, event.noteNumber);
						break;

					case TimelineEvent::Type::NoteOn :
						makeRoomForNote(playback, event.channel);
						tsf_channel_note_on(playback.synthesizers[event.channel].get(), event.channel, event.noteNumber, static_cast< float >(song.notes[event.index].velocity) / 127.0F);
						break;
				}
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

					/* NOTE: The effects get the sound before its pan, as loud as in the middle. */
					const float sendGain = state.gain() * std::numbers::sqrt2_v< float > * 0.5F / 127.0F;

					leftGain = state.gain() * Math::cosine(panAngle);
					rightGain = state.gain() * Math::sine(panAngle);
					reverbGain = sendGain * static_cast< float >(state.reverbSend);
					chorusGain = sendGain * static_cast< float >(state.chorusSend);
				}

				float bendMultiplier;
				float vibratoDepth;
				float tremoloDepth;
				float filterCutoff;	   /* Paul Kellett's 2-pole resonant low-pass (Synthesizer::applyResonantFilterSample()). */
				float filterResonance;
				float leftGain{0.0F};  /* The pan, the volume and the expression. */
				float rightGain{0.0F};
				float reverbGain{0.0F}; /* The volume, the expression and the sends. */
				float chorusGain{0.0F};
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
				InstrumentSynthesizer::Note note{};
				uint32_t startSample{0};
				uint32_t endSample{0};		   /* The time it takes to die away included. */
				uint32_t portamentoSamples{0}; /* The length of the glide, 0 without one. */
				float previousFrequency{0.0F}; /* Where the glide starts. */
				uint8_t channel{0};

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
						return note.frequency;
					}

					/* Logarithmic interpolation for musical pitch glide (both frequencies are above 0). */
					const float glideProgress = static_cast< float >(localSample) / static_cast< float >(portamentoSamples);

					return previousFrequency * std::exp2(glideProgress * std::log2(note.frequency / previousFrequency));
				}
			};

			/**
			 * @brief Prepares the notes of a song, the percussion channel left out: their instrument, their pitch, their
			 * glide, and the time they take to die away.
			 * @param song The song, sorted by time.
			 * @param tempoMap The time of every tick.
			 * @return std::vector< AdditiveVoice > Sorted by start.
			 */
			[[nodiscard]]
			std::vector< AdditiveVoice >
			prepareVoices (const Song & song, const TempoMap & tempoMap) const noexcept
			{
				const auto sampleRate = m_frequency.hz();
				const auto lastSample = maxSampleCount(sampleRate);
				std::vector< AdditiveVoice > voices;
				std::span< const ControlEvent > controls{song.controlEvents};
				PerChannel< ChannelState > states{};

				/* The frequency of the last note of each channel, for the portamento. */
				PerChannel< float > lastFrequencies;

				voices.reserve(song.notes.size());

				for ( const auto & note : song.notes )
				{
					/* A control on the tick of the note comes first. */
					for ( ; !controls.empty() && controls.front().tick <= note.startTick; controls = controls.subspan(1) )
					{
						states[controls.front().channel].apply(controls.front());
					}

					if ( note.channel == PercussionChannel )
					{
						continue;
					}

					const uint32_t startSample = tempoMap.samplesAt(note.startTick, sampleRate);
					const uint32_t endSample = std::min(tempoMap.samplesAt(note.endTick, sampleRate), lastSample);

					if ( endSample <= startSample ) [[unlikely]]
					{
						continue;
					}

					AdditiveVoice voice;
					const auto & state = states[note.channel];

					voice.channel = note.channel;
					voice.startSample = startSample;

					/* NOTE: A program change does not touch a note already sounding. */
					voice.note = {
						.program = state.program,
						.frequency = Synth::noteToFrequency(note.noteNumber),
						.velocity = static_cast< float >(note.velocity) / 127.0F,
						.heldSamples = endSample - startSample,
						.sampleRate = sampleRate
					};
					voice.endSample = startSample + std::min(InstrumentSynthesizer::sampleCount(voice.note), lastSample - startSample);

					/* Portamento glides from the previous note's frequency to this note's frequency. */
					auto & lastFrequency = lastFrequencies[note.channel];

					if ( lastFrequency > 0.0F && state.portamentoOn && state.portamentoTime > 0 )
					{
						voice.previousFrequency = lastFrequency;
						voice.portamentoSamples = static_cast< uint32_t >(Synth::portamentoTimeToSeconds(state.portamentoTime) * static_cast< float >(sampleRate));
					}

					lastFrequency = voice.note.frequency;

					voices.push_back(voice);
				}

				return voices;
			}

			/** @brief A note of the additive renderer while it sounds. */
			struct SoundingVoice
			{
				AdditiveVoice voice{};
				InstrumentSynthesizer instrument;
				FilterState filterState{};
			};

			/**
			 * @brief Mixes the part of a note that falls in a stretch of the song.
			 * @param sounding The note.
			 * @param controls The state of its channel over the stretch.
			 * @param firstSample The position of the stretch in the song.
			 * @param frames The length of the stretch.
			 * @param bus The stretch.
			 */
			void
			mixVoice (SoundingVoice & sounding, const AdditiveControls & controls, uint32_t firstSample, uint32_t frames, MixBus & bus) const noexcept
			{
				constexpr float VibratoRate = 5.5F; /* Hz - typical vibrato speed. */
				constexpr float MaxVibratoDepth = 0.02F;
				constexpr float TremoloRate = 5.0F; /* Hz - a tremolo is typically 4-7 Hz. */

				const auto & voice = sounding.voice;
				const auto sampleRate = static_cast< float >(m_frequency.hz());
				const float fadeSize = sampleRate * 0.003F; /* 3 ms. */
				const float baseAmplitude = voice.note.velocity * VoiceGain;
				const uint32_t endSample = std::min(voice.endSample, firstSample + frames);
				std::array< float, InstrumentSynthesizer::BlockSize > samples{};

				for ( uint32_t blockStart = std::max(voice.startSample, firstSample); blockStart < endSample; )
				{
					const uint32_t localSample = blockStart - voice.startSample;
					const auto block = std::span{samples}.first(std::min< size_t >(samples.size(), endSample - blockStart));
					const float time = static_cast< float >(localSample) / sampleRate;

					/* Tremolo (amplitude modulation) from CC#92: between (1.0 - depth) and 1.0. */
					const float tremoloMultiplier = 1.0F - (controls.tremoloDepth * 0.5F * (1.0F - Math::sine(2.0F * std::numbers::pi_v< float > * TremoloRate * time)));

					/* The frequency: the glide, the bend and the vibrato (CC#1, channel pressure). */
					const float vibratoMultiplier = 1.0F + (MaxVibratoDepth * controls.vibratoDepth * Math::sine(2.0F * std::numbers::pi_v< float > * VibratoRate * time));

					sounding.instrument.render(voice.frequencyAt(localSample) * controls.bendMultiplier * vibratoMultiplier, block);

					for ( size_t index = 0; index < block.size(); ++index )
					{
						const float left = static_cast< float >(voice.endSample - blockStart) - static_cast< float >(index);
						const float fade = std::min(left / fadeSize, 1.0F);
						const float sample = Synth::applyResonantFilterSample(block[index] * baseAmplitude * tremoloMultiplier * fade, controls.filterCutoff, controls.filterResonance, sounding.filterState);

						mixSample(bus, (blockStart - firstSample) + index, sample, controls);
					}

					blockStart += static_cast< uint32_t >(block.size());
				}
			}

			/**
			 * @brief Mixes a sample of a channel, and sends it to the effects.
			 * @param bus The stretch.
			 * @param frame The position of the sample in it.
			 * @param sample The sample, dropped when it is not finite.
			 * @param controls The state of the channel.
			 */
			static
			void
			mixSample (MixBus & bus, size_t frame, float sample, const AdditiveControls & controls) noexcept
			{
				if ( std::isfinite(sample) ) [[likely]]
				{
					bus.add(frame, {.left = sample * controls.leftGain, .right = sample * controls.rightGain});
					bus.send(frame, {.reverb = sample * controls.reverbGain, .chorus = sample * controls.chorusGain});
				}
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
			 * @return std::vector< DrumHit > Sorted by start.
			 */
			[[nodiscard]]
			std::vector< DrumHit >
			placeDrumHits (const Song & song, const TempoMap & tempoMap, const DrumKit & kit) const noexcept
			{
				std::vector< DrumHit > hits;
				std::vector< uint32_t > nextStarts(NoteCount, std::numeric_limits< uint32_t >::max());

				for ( size_t index = song.notes.size(); index-- > 0; )
				{
					const auto & note = song.notes[index];

					if ( note.channel != PercussionChannel )
					{
						continue;
					}

					const std::span< const float > sound{kit[note.noteNumber & 0x7FU]};
					auto & nextStart = nextStarts[DrumSynthesizer::voiceOf(note.noteNumber & 0x7FU)];
					const auto startSample = tempoMap.samplesAt(note.startTick, m_frequency.hz());
					const auto isCut = nextStart - startSample < sound.size();

					hits.push_back({
						.sound = sound.first(std::min< size_t >(sound.size(), nextStart - startSample)),
						.startSample = startSample,
						.amplitude = static_cast< float >(note.velocity) / 127.0F * DrumGain,
						.isCut = isCut
					});
					nextStart = startSample;
				}

				std::ranges::reverse(hits);

				return hits;
			}

			/**
			 * @brief Mixes the part of a hit of the percussion channel that falls in a stretch of the song.
			 * @param hit The hit.
			 * @param controls The state of the channel over the stretch.
			 * @param firstSample The position of the stretch in the song.
			 * @param frames The length of the stretch.
			 * @param bus The stretch.
			 */
			void
			mixDrumHit (const DrumHit & hit, const AdditiveControls & controls, uint32_t firstSample, uint32_t frames, MixBus & bus) const noexcept
			{
				/* The fade of a hit cut by the next one: 3 ms. */
				const size_t fadeSize = hit.isCut ? std::min< size_t >(hit.sound.size(), (m_frequency.hz() * 3U) / 1000U) : 0;
				const uint32_t start = std::max(hit.startSample, firstSample);
				const size_t end = std::min< size_t >(static_cast< size_t >(hit.startSample) + hit.sound.size(), static_cast< size_t >(firstSample) + frames);

				for ( size_t position = start; position < end; ++position )
				{
					const size_t index = position - hit.startSample;
					const size_t left = hit.sound.size() - index;
					const float fade = left < fadeSize ? static_cast< float >(left) / static_cast< float >(fadeSize) : 1.0F;

					mixSample(bus, position - firstSample, hit.sound[index] * hit.amplitude * fade, controls);
				}
			}

			/** @brief A song being played by the additive renderer, stretch after stretch. */
			struct AdditivePlayback
			{
				std::span< const AdditiveVoice > voices; /* The ones to come, sorted by start. */
				std::span< const DrumHit > hits;		 /* The same. */
				std::span< const TimedControl > controls; /* The same, of every channel. */
				std::vector< SoundingVoice > soundingVoices;
				std::vector< DrumHit > soundingHits;
				PerChannel< ChannelState > states;
				std::vector< AdditiveControls > current; /* One per channel. */
				MixBus bus;
			};

			/**
			 * @brief Applies the control events of a song up to a sample.
			 * @param sample The sample, excluded.
			 * @param playback The song. The events applied leave it.
			 */
			void
			applyControlsBefore (uint32_t sample, AdditivePlayback & playback) const noexcept
			{
				for ( ; !playback.controls.empty() && playback.controls.front().sample < sample; playback.controls = playback.controls.subspan(1) )
				{
					const auto & event = *playback.controls.front().event;
					auto & state = playback.states[event.channel];

					state.apply(event);
					playback.current[event.channel & 0x0FU] = AdditiveControls{state, static_cast< float >(m_frequency.hz())};
				}
			}

			/**
			 * @brief Returns the length of the next stretch: it ends where a control event comes.
			 * @note On a grid of 16 samples (a third of a millisecond): an event may be early by that much, and a song full of
			 * events does not cut the notes to single samples.
			 * @param position The start of the stretch, on the grid.
			 * @param playback The song.
			 * @return uint32_t In samples, MixBus::MaxFrames at most.
			 */
			[[nodiscard]]
			static
			uint32_t
			nextStretch (uint32_t position, const AdditivePlayback & playback) noexcept
			{
				constexpr auto Grid = static_cast< uint32_t >(InstrumentSynthesizer::BlockSize);
				constexpr auto Longest = static_cast< uint32_t >(MixBus::MaxFrames);

				static_assert(Longest % Grid == 0);

				if ( playback.controls.empty() )
				{
					return Longest;
				}

				/* NOTE: The events before the next point of the grid are applied: this one is at it, or after. */
				return std::clamp((playback.controls.front().sample - position) / Grid * Grid, Grid, Longest);
			}

			/**
			 * @brief Mixes a stretch of a song: the notes and the drums sounding.
			 * @param position The start of the stretch.
			 * @param frames Its length.
			 * @param playback The song.
			 */
			void
			mixStretch (uint32_t position, uint32_t frames, AdditivePlayback & playback) const noexcept
			{
				const uint32_t end = position + frames;

				for ( ; !playback.voices.empty() && playback.voices.front().startSample < end; playback.voices = playback.voices.subspan(1) )
				{
					const auto & voice = playback.voices.front();

					playback.soundingVoices.push_back({.voice = voice, .instrument = InstrumentSynthesizer{voice.note}});
				}

				for ( ; !playback.hits.empty() && playback.hits.front().startSample < end; playback.hits = playback.hits.subspan(1) )
				{
					playback.soundingHits.push_back(playback.hits.front());
				}

				for ( auto & sounding : playback.soundingVoices )
				{
					this->mixVoice(sounding, playback.current[sounding.voice.channel & 0x0FU], position, frames, playback.bus);
				}

				for ( const auto & hit : playback.soundingHits )
				{
					this->mixDrumHit(hit, playback.current[PercussionChannel], position, frames, playback.bus);
				}

				std::erase_if(playback.soundingVoices, [end] (const SoundingVoice & sounding) {
					return sounding.voice.endSample <= end;
				});
				std::erase_if(playback.soundingHits, [end] (const DrumHit & hit) {
					return static_cast< size_t >(hit.startSample) + hit.sound.size() <= end;
				});
			}

			/**
			 * @brief Reads the header and the tracks of a song.
			 * @note A chunk of another type is skipped, fewer tracks than declared are accepted.
			 * @param input The file, at its header.
			 * @param header The header.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			readSong (std::istream & input, MIDIHeader & header) noexcept
			{
				if ( !parseHeader(input, header) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "readSong(), invalid MIDI header !");

					return false;
				}

				/* Reserve hints derive from the untrusted track count (uint16, up to 65535). Clamp
				 * them so a malformed header cannot trigger a large speculative allocation before the
				 * per-track parse (which stops on a missing MTrk chunk) gets a chance to run. */
				const size_t reserveTracks = std::min< size_t >(header.trackCount, 256);

				m_song.notes.reserve(reserveTracks * 100);
				m_song.controlEvents.reserve(reserveTracks * 50);
				m_song.tempoEvents.reserve(16);

				uint16_t trackCount = 0;

				while ( trackCount < header.trackCount && parseNextTrack(input, m_song) )
				{
					++trackCount;
				}

				if ( trackCount == 0 )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "readSong(), no track found !");

					return false;
				}

				if ( m_song.notes.empty() )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "readSong(), no notes found !");

					return false;
				}

				if ( trackCount < header.trackCount )
				{
					Logging::warning("WaveFactory::FileFormatMIDI", "readSong(), the file declares " + std::to_string(header.trackCount) + " tracks and holds " + std::to_string(trackCount) + ": these are played.");
				}

				sortByTime(m_song);

				return true;
			}

			/**
			 * @brief Prepares what does not change while the song plays: the time of its events, its notes, its drums.
			 * @param division Ticks per quarter note.
			 * @return bool False when a stop was requested.
			 */
			[[nodiscard]]
			bool
			prepare (uint16_t division) noexcept
			{
				const auto sampleRate = m_frequency.hz();

				if ( this->isStopped() )
				{
					return false;
				}

				m_tempoMap = TempoMap{m_song.tempoEvents, division};
				m_isPrepared = true;

				if ( this->bank() != nullptr )
				{
					/* The song, a quarter note after its last note: then what still rings. */
					m_songFrames = renderedSampleCount(lastEndTick(m_song.notes), division, m_tempoMap, sampleRate);
					m_timeline = buildTimeline(m_song);

					return true;
				}

				applyPedalAndChannelOffs(m_song);

				m_kit = this->buildDrumKit(m_song.notes);
				m_drumHits = this->placeDrumHits(m_song, m_tempoMap, m_kit);
				m_voices = this->prepareVoices(m_song, m_tempoMap);

				/* The polyphony bound (owner decision 2026-10-27): the cost is MaxAdditiveVoices × the duration at most. */
				if ( const auto stolen = stealOldestVoices(m_voices); stolen > 0 )
				{
					Logging::info("WaveFactory::FileFormatMIDI", "prepare(), " + std::to_string(stolen) + " note(s) cut beyond the polyphony of " + std::to_string(MaxAdditiveVoices) + " voices.");
				}

				/* The song lasts until the last note has died away, and the last drum. */
				m_songFrames = renderedSampleCount(lastEndTick(m_song.notes), division / 2U, m_tempoMap, sampleRate);

				for ( const auto & hit : m_drumHits )
				{
					const auto end = static_cast< uint64_t >(hit.startSample) + hit.sound.size();

					m_songFrames = std::max(m_songFrames, static_cast< uint32_t >(std::min< uint64_t >(end, maxSampleCount(sampleRate))));
				}

				for ( const auto & voice : m_voices )
				{
					m_songFrames = std::max(m_songFrames, voice.endSample);
				}

				/* The control events, with the sample each one applies at. */
				m_controls.clear();
				m_controls.reserve(m_song.controlEvents.size());

				for ( const auto & event : m_song.controlEvents )
				{
					m_controls.push_back({.event = &event, .sample = m_tempoMap.samplesAt(event.tick, sampleRate)});
				}

				return true;
			}

			/**
			 * @brief Goes back to the start of the song. The highest value rendered is kept.
			 * @return bool False without a song, or when TinySoundFont refused.
			 */
			[[nodiscard]]
			bool
			start () noexcept
			{
				const auto sampleRate = m_frequency.hz();

				m_ready = {};
				m_position = 0;
				m_heardFrames = 0;
				m_isFinished = false;

				if ( !m_isPrepared )
				{
					return false;
				}

				m_longest = static_cast< uint32_t >(std::min< uint64_t >(static_cast< uint64_t >(m_songFrames) + (static_cast< uint64_t >(MaxRingOutSeconds) * sampleRate), std::max(m_songFrames, maxSampleCount(sampleRate))));

				if ( this->bank() == nullptr )
				{
					m_additive = std::make_unique< AdditivePlayback >(AdditivePlayback{
						.voices = m_voices,
						.hits = m_drumHits,
						.controls = m_controls,
						.soundingVoices = {},
						.soundingHits = {},
						.states = {},
						.current = std::vector< AdditiveControls >(PerChannel< ChannelState >::Count, AdditiveControls{ChannelState{}, static_cast< float >(sampleRate)}),
						.bus = MixBus{sampleRate}
					});

					return true;
				}

				m_sampled = std::make_unique< SoundfontPlayback >(SoundfontPlayback{.synthesizers = {}, .states = {}, .events = m_timeline, .bus = MixBus{sampleRate}});

				/* The song changes the state of the channels when it says so. */
				if ( !this->createSynthesizers(*m_sampled) )
				{
					Logging::error("WaveFactory::FileFormatMIDI", "start(), failed to create the synthesizer !");

					return false;
				}

				return true;
			}

			/** @brief Returns whether a stop was requested, and says it. */
			[[nodiscard]]
			bool
			isStopped () const noexcept
			{
				if ( !m_stopToken.stop_requested() )
				{
					return false;
				}

				Logging::info("WaveFactory::FileFormatMIDI", "isStopped(), stopped.");

				return true;
			}

			/** @brief Returns the SoundFont of the song: its own one, else the one given. Null for the additive synthesizer. */
			[[nodiscard]]
			tsf *
			bank () const noexcept
			{
				return m_embeddedBank != nullptr ? m_embeddedBank.get() : m_soundfont;
			}

			/**
			 * @brief Goes forward without a sound: the control events apply, the notes that still sound there start there.
			 * @pre The song is at its start.
			 * @param frame The position, on the grid of the additive renderer.
			 */
			void
			skipTo (uint32_t frame) noexcept
			{
				const auto sampleRate = m_frequency.hz();

				m_position = frame;

				if ( m_sampled != nullptr )
				{
					auto & events = m_sampled->events;

					for ( ; !events.empty() && m_tempoMap.samplesAt(events.front().tick, sampleRate) < frame; events = events.subspan(1) )
					{
						const auto & event = events.front();
						const bool isHeld = event.type == TimelineEvent::Type::NoteOn && m_tempoMap.samplesAt(m_song.notes[event.index].endTick, sampleRate) > frame;

						if ( isHeld || event.type == TimelineEvent::Type::Control )
						{
							playEvent(*m_sampled, m_song, event);
						}
					}

					return;
				}

				for ( ; !m_additive->voices.empty() && m_additive->voices.front().startSample < frame; m_additive->voices = m_additive->voices.subspan(1) )
				{
					auto voice = m_additive->voices.front();
					const auto elapsed = frame - voice.startSample;

					if ( voice.endSample <= frame || voice.note.heldSamples <= elapsed )
					{
						continue;
					}

					voice.note.heldSamples -= elapsed;
					voice.startSample = frame;
					voice.portamentoSamples = 0;

					m_additive->soundingVoices.push_back({.voice = voice, .instrument = InstrumentSynthesizer{voice.note}});
				}

				while ( !m_additive->hits.empty() && m_additive->hits.front().startSample < frame )
				{
					m_additive->hits = m_additive->hits.subspan(1);
				}
			}

			/**
			 * @brief Renders the next stretch of the song into the block (m_ready).
			 * @note The song goes on until nothing is heard any more (RingOutFloor), MaxRingOutSeconds at most: what is left
			 * then fades over the last second. NOTE: The rendering stopped a quarter note after the last note until
			 * 2026-12-30, and cut the long releases.
			 * @return bool False at the end of the song, or when a stop was requested.
			 */
			[[nodiscard]]
			bool
			renderStretch () noexcept
			{
				if ( (m_additive == nullptr && m_sampled == nullptr) || m_isFinished )
				{
					return false;
				}

				if ( this->isStopped() )
				{
					return false;
				}

				const auto sampleRate = m_frequency.hz();

				if ( m_position >= m_longest || (m_position >= m_songFrames && m_position - m_heardFrames >= std::max(sampleRate / 10U, 1U)) )
				{
					m_isFinished = true;

					return false;
				}

				const auto frames = m_sampled != nullptr ? this->mixSampledStretch() : this->mixAdditiveStretch();
				const auto output = std::span{m_block}.first(static_cast< size_t >(frames) * 2);
				const float stretchPeak = (m_sampled != nullptr ? m_sampled->bus : m_additive->bus).finish(output);

				/* Still sounding near the limit. NOTE: Not when the song itself was truncated: nothing is added to it. */
				if ( m_longest > m_songFrames && m_position + frames > m_longest - std::min(sampleRate, m_longest - m_songFrames) )
				{
					this->fadeOut(output);
				}

				m_position += frames;
				m_peak = std::max(m_peak, stretchPeak);

				if ( stretchPeak > m_peak * RingOutFloor )
				{
					m_heardFrames = m_position;
				}

				m_ready = output;

				return true;
			}

			/**
			 * @brief Fades a stretch of the last second a song may ring.
			 * @param output The stretch, stereo interleaved, at m_position.
			 */
			void
			fadeOut (std::span< float > output) const noexcept
			{
				const auto length = std::min(m_frequency.hz(), m_longest - m_songFrames);

				for ( size_t index = 0; index < output.size(); ++index )
				{
					const auto left = m_longest - m_position - static_cast< uint32_t >(index / 2);

					output[index] *= std::min(static_cast< float >(left) / static_cast< float >(length), 1.0F);
				}
			}

			/**
			 * @brief Mixes the next stretch of the song with the additive synthesizer.
			 * @return uint32_t Its length in samples.
			 */
			[[nodiscard]]
			uint32_t
			mixAdditiveStretch () noexcept
			{
				this->applyControlsBefore(m_position + static_cast< uint32_t >(InstrumentSynthesizer::BlockSize), *m_additive);

				const auto frames = std::min(nextStretch(m_position, *m_additive), m_longest - m_position);

				this->mixStretch(m_position, frames, *m_additive);

				return frames;
			}

			/**
			 * @brief Plays the events due, then mixes the next stretch of the song with TinySoundFont.
			 * @return uint32_t Its length in samples.
			 */
			[[nodiscard]]
			uint32_t
			mixSampledStretch () noexcept
			{
				constexpr double VibratoRate = 5.5; /* Hz - typical vibrato speed. */
				constexpr float VibratoRange = 0.5F; /* 50 cents each way, the default of a SoundFont. */
				constexpr uint32_t VibratoChunkSize = 64;

				const auto sampleRate = m_frequency.hz();
				auto & playback = *m_sampled;
				uint32_t next = m_position < m_songFrames ? m_songFrames : m_longest;

				for ( ; !playback.events.empty(); playback.events = playback.events.subspan(1) )
				{
					const auto sample = m_tempoMap.samplesAt(playback.events.front().tick, sampleRate);

					if ( sample > m_position )
					{
						next = std::min(next, sample);

						break;
					}

					playEvent(playback, m_song, playback.events.front());
				}

				/* After the last event, a pedal still down goes up: nothing would release an organ held by it. */
				if ( playback.events.empty() && m_position >= m_songFrames )
				{
					for ( uint8_t channel = 0; channel < PerChannel< ChannelState >::Count; ++channel )
					{
						tsf_channel_set_sustain(playback.synthesizers[channel].get(), channel, 0);
					}
				}

				bool hasVibrato = false;

				for ( uint8_t channel = 0; channel < PerChannel< ChannelState >::Count; ++channel )
				{
					hasVibrato = hasVibrato || playback.states[channel].vibratoDepth() > 0.0F;
				}

				const auto frames = std::min(hasVibrato ? VibratoChunkSize : static_cast< uint32_t >(MixBus::MaxFrames), next - m_position);
				const double time = static_cast< double >(m_position) / static_cast< double >(sampleRate);
				const float swing = hasVibrato ? static_cast< float >(Math::sine(time * VibratoRate * 2.0 * std::numbers::pi)) * VibratoRange : 0.0F;
				std::array< float, MixBus::MaxFrames * 2 > buffer{};

				for ( uint8_t channel = 0; channel < PerChannel< ChannelState >::Count; ++channel )
				{
					mixChannel(playback, channel, std::span{buffer}.first(static_cast< size_t >(frames) * 2), swing);
				}

				return frames;
			}

			/**
			 * @brief Bends what is above TargetPeak towards 1.
			 * @param sample The sample. Finite (MixBus::finish()).
			 * @return float From -1 to 1.
			 */
			[[nodiscard]]
			static
			float
			limit (float sample) noexcept
			{
				constexpr float Room = 1.0F - TargetPeak;

				const float level = std::abs(sample);

				return level <= TargetPeak ? sample : std::copysign(TargetPeak + (Room * Math::hyperbolicTangent((level - TargetPeak) / Room)), sample);
			}

			/** @brief What seek() renders for nothing before the position asked, in seconds. */
			static constexpr uint32_t PreRollSeconds{5};

			/** @brief The longest rendering in seconds, both renderers (a 36-byte file can declare any duration;
			 * 30 minutes cost ~1.35 GB in the additive renderer at 48 kHz). */
			static constexpr uint32_t MaxDurationSeconds{30 * 60};

			/** @brief The level of a note of the additive renderer. */
			static constexpr float VoiceGain{0.25F};

			/** @brief The level of the generated drums, beside VoiceGain. */
			static constexpr float DrumGain{0.45F};

			/** @brief The voices of TinySoundFont a song sounds before a note has to take one from another. */
			static constexpr int MaxSoundfontVoices{256};

			/** @brief The voices a channel has ready for its next note: a note takes one for each region of its preset. */
			static constexpr int SoundfontVoiceStep{16};

			/** @brief The longest time a song rings after its last note, in seconds. */
			static constexpr uint32_t MaxRingOutSeconds{10};

			/** @brief The level under which it is inaudible, against the peak of the song: -80 dB. */
			static constexpr float RingOutFloor{0.0001F};

			Frequency m_frequency;
			tsf * m_soundfont;
			std::stop_token m_stopToken;
			std::unique_ptr< tsf, decltype(&tsf_close) > m_embeddedBank{nullptr, &tsf_close};
			Song m_song;
			TempoMap m_tempoMap{{}, 1};
			std::vector< TimelineEvent > m_timeline; /* With a SoundFont. */
			DrumKit m_kit;							 /* The next ones, with the additive synthesizer. */
			std::vector< DrumHit > m_drumHits;
			std::vector< AdditiveVoice > m_voices;
			std::vector< TimedControl > m_controls;
			std::unique_ptr< AdditivePlayback > m_additive; /* One of the two. */
			std::unique_ptr< SoundfontPlayback > m_sampled;
			std::array< float, MixBus::MaxFrames * 2 > m_block{};
			std::span< const float > m_ready; /* What is left of the block. */
			uint32_t m_songFrames{0};
			uint32_t m_longest{0};	   /* The song, and the longest time it may ring. */
			uint32_t m_position{0};	   /* The samples rendered, the ones left in the block included. */
			uint32_t m_heardFrames{0};
			float m_peak{0.0F};
			bool m_isPrepared{false};
			bool m_isFinished{false};
	};
}
