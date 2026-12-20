/*
 * src/VertexFactory/FileFormatMDx.hpp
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
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "FileFormatInterface.hpp"

/* Local inclusions for usages. */
#include "IO/ByteStream.hpp"
#include "IO/ByteStreamBuffer.hpp"
#include "IO/MemoryStreamBuffer.hpp"
#include "Logging/Logging.hpp"
#include "Math/Base.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "VertexFactory/Shape.hpp"
#include "VertexFactory/ShapeBuilderOptions.hpp"
#include "VertexFactory/ShapeLoadResult.hpp"
#include "VertexFactory/ShapeTriangle.hpp"
#include "VertexFactory/ShapeVertex.hpp"

/* Local inclusions for usages. */
#include "Animation/Joint.hpp"
#include "Animation/Skeleton.hpp"
#include "Animation/Skin.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TransformUtils.hpp"
#include "VertexFactory/ShapeBuilder.hpp"

namespace EmEn::Base::VertexFactory
{
	/**
	 * @brief Unified 3D format loader for ID Tech engines (MDL, MD2, MD3, MD5).
	 * @note Read-only by design: these are third-party *import* formats, so writeStream() always
	 * fails (returns false). This is a deliberate boundary, not a missing feature.
	 * @tparam vertex_data_t The precision type of vertex data. Default float.
	 * @tparam index_data_t The precision type of index data. Default uint32_t.
	 * @extends EmEn::Base::VertexFactory::FileFormatInterface
	 */
	template< typename vertex_data_t = float, typename index_data_t = uint32_t >
	requires (std::is_floating_point_v< vertex_data_t > && std::is_unsigned_v< index_data_t > )
	class FileFormatMDx final : public FileFormatInterface< vertex_data_t, index_data_t >
	{
		public:

			/**
			 * @brief Constructs a MDx file format.
			 */
			FileFormatMDx () noexcept = default;

			/** @copydoc EmEn::Base::VertexFactory::FileFormatInterface::readStream() */
			[[nodiscard]]
			bool
			readStream (IO::ByteStream & stream, ShapeLoadResult< vertex_data_t, index_data_t > & result, const ReadOptions & /*readOptions*/) noexcept override
			{
				if ( !stream.isOpen() )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), stream is not open !");

					return false;
				}

				/* NOTE: A stream that seeks is read through a window, never held whole (a 390 MB binary STL peaked at 3274
				 * MiB, the file twice, before 2026-11-26). One that cannot seek is read whole first, then in place (see
				 * IO::ByteStreamBuffer and IO::MemoryStreamBuffer). */
				IO::ByteStreamBuffer window{stream};
				std::string buffer;
				std::optional< IO::MemoryStreamBuffer > memory;
				std::streambuf * source = &window;

				if ( !window.isUsable() )
				{
					const auto dataSize = stream.size();
					buffer.resize(dataSize);

					if ( !stream.read(buffer.data(), dataSize) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "readStream(), failed to read stream data !");

						return false;
					}

					source = &memory.emplace(buffer);
				}

				std::istream input{source};

				int ident = 0;
				input.read(reinterpret_cast< char * >(&ident), sizeof(int));
				input.seekg(0, std::ios::beg); // Reset to start

				// Check magic numbers
				// MDL: "IDPO"
				if ( ident == (('O' << 24) + ('P' << 16) + ('D' << 8) + 'I') )
				{
					return this->loadMDL(input, result.shape);
				}

				// MD2: "IDP2"
				if ( ident == (('2' << 24) + ('P' << 16) + ('D' << 8) + 'I') )
				{
					return this->loadMD2(input, result.shape);
				}

				// MD3: "IDP3"
				if ( ident == (('3' << 24) + ('P' << 16) + ('D' << 8) + 'I') )
				{
					return this->loadMD3(input, result.shape);
				}

				// MD5 Check (Text based)
				// Read first line to check for "MD5Version"
				std::string line;
				std::getline(input, line);
				input.seekg(0, std::ios::beg); // Reset

				if ( line.find("MD5Version") != std::string::npos )
				{
					return this->loadMD5(input, result);
				}

				Logging::error("VertexFactory::FileFormatMDx", "readStream(), unknown format !");

				return false;
			}

			/** @copydoc EmEn::Base::VertexFactory::FileFormatInterface::writeStream() */
			[[nodiscard]]
			bool
			writeStream (IO::ByteStream & /*stream*/, const Shape< vertex_data_t, index_data_t > & /*geometry*/, const WriteOptions & /*writeOptions*/) const noexcept override
			{
				Logging::error("VertexFactory::FileFormatMDx", "writeStream(), the engine is read-only for ID Tech 3D file format.");

				return false;
			}

		private:

			/** @brief Scale factor to convert idTech unit system to engine units. idTech models are ~100x too large. */
			static constexpr auto IDTechUnitScale = static_cast< vertex_data_t >(0.01);

			/* Coarse upper bound for these read-only legacy formats (MDL/MD2/MD3/MD5): a stream of
			 * N bytes cannot legitimately describe more than N elements (each is >= 1 byte on disk).
			 * Rejecting counts above the stream size kills the huge-allocation DoS (std::length_error
			 * -> std::terminate under -fno-exceptions) on hostile/corrupt input. The goal is solely to
			 * never crash the engine: on a bad count we cancel the load. Stream position is preserved.
			 * A signed count converted to uint64_t makes a negative value huge, so it is refused too: a count
			 * that PASSED this test lies in [0, stream size] and its static_cast to std::size_t is exact. */
			static
			bool
			exceedsStream (std::istream & file, uint64_t count) noexcept
			{
				const auto current = file.tellg();
				file.seekg(0, std::ios::end);
				const auto end = file.tellg();
				file.seekg(current);

				return current < 0 || end < 0 || count > static_cast< uint64_t >(end);
			}

			// =========================================================================================================
			// MDL Section
			// =========================================================================================================
			using mdl_vec3_t = std::array< float, 3 >;

			struct mdl_header_t
			{
				int ident = 0;
				int version = 0;
				mdl_vec3_t scale{1, 1, 1};
				mdl_vec3_t translate{0, 0, 0};
				float boundingRadius = 0;
				mdl_vec3_t eyePosition{0, 0, 0};
				int num_skins = 0;
				int skinwidth = 0;
				int skinheight = 0;
				int num_verts = 0;
				int num_tris = 0;
				int num_frames = 0;
				int synctype = 0;
				int flags = 0;
				float size = 1;
			};

			struct mdl_texCoord_t
			{
				int onseam = 0;
				int s = 0;
				int t = 0;
			};

			struct mdl_triangle_t
			{
				int facesfront = 0;
				std::array< int, 3 > vertex{0, 0, 0};
			};

			struct mdl_vertex_t
			{
				std::array< unsigned char, 3 > v{0, 0, 0};
				unsigned char normalIndex = 0;
			};
			
			struct mdl_simpleframe_t
			{
				mdl_vertex_t bboxmin;
				mdl_vertex_t bboxmax;
				std::array< char, 16 > name{0};
				std::vector< mdl_vertex_t > verts{};
			};

			struct mdl_frame_t { int type = 0; mdl_simpleframe_t frame{}; };

			// Precomputed normals for MDL/MD2
			static constexpr std::array< std::array<float, 3>, 162 > s_anorms{{
				{ -0.525731F,  0.000000F,  0.850651F }, { -0.442863F,  0.238856F,  0.864188F }, { -0.295242F,  0.000000F,  0.955423F }, { -0.309017F,  0.500000F,  0.809017F },
				{ -0.162460F,  0.262866F,  0.951056F }, {  0.000000F,  0.000000F,  1.000000F }, {  0.000000F,  0.850651F,  0.525731F }, { -0.147621F,  0.716567F,  0.681718F },
				{  0.147621F,  0.716567F,  0.681718F }, {  0.000000F,  0.525731F,  0.850651F }, {  0.309017F,  0.500000F,  0.809017F }, {  0.525731F,  0.000000F,  0.850651F },
				{  0.295242F,  0.000000F,  0.955423F }, {  0.442863F,  0.238856F,  0.864188F }, {  0.162460F,  0.262866F,  0.951056F }, { -0.681718F,  0.147621F,  0.716567F },
				{ -0.809017F,  0.309017F,  0.500000F }, { -0.587785F,  0.425325F,  0.688191F }, { -0.850651F,  0.525731F,  0.000000F }, { -0.864188F,  0.442863F,  0.238856F },
				{ -0.716567F,  0.681718F,  0.147621F }, { -0.688191F,  0.587785F,  0.425325F }, { -0.500000F,  0.809017F,  0.309017F }, { -0.238856F,  0.864188F,  0.442863F },
				{ -0.425325F,  0.688191F,  0.587785F }, { -0.716567F,  0.681718F, -0.147621F }, { -0.500000F,  0.809017F, -0.309017F }, { -0.525731F,  0.850651F,  0.000000F },
				{  0.000000F,  0.850651F, -0.525731F }, { -0.238856F,  0.864188F, -0.442863F }, {  0.000000F,  0.955423F, -0.295242F }, { -0.262866F,  0.951056F, -0.162460F },
				{  0.000000F,  1.000000F,  0.000000F }, {  0.000000F,  0.955423F,  0.295242F }, { -0.262866F,  0.951056F,  0.162460F }, {  0.238856F,  0.864188F,  0.442863F },
				{  0.262866F,  0.951056F,  0.162460F }, {  0.500000F,  0.809017F,  0.309017F }, {  0.238856F,  0.864188F, -0.442863F }, {  0.262866F,  0.951056F, -0.162460F },
				{  0.500000F,  0.809017F, -0.309017F }, {  0.850651F,  0.525731F,  0.000000F }, {  0.716567F,  0.681718F,  0.147621F }, {  0.716567F,  0.681718F, -0.147621F },
				{  0.525731F,  0.850651F,  0.000000F }, {  0.425325F,  0.688191F,  0.587785F }, {  0.864188F,  0.442863F,  0.238856F }, {  0.688191F,  0.587785F,  0.425325F },
				{  0.809017F,  0.309017F,  0.500000F }, {  0.681718F,  0.147621F,  0.716567F }, {  0.587785F,  0.425325F,  0.688191F }, {  0.955423F,  0.295242F,  0.000000F },
				{  1.000000F,  0.000000F,  0.000000F }, {  0.951056F,  0.162460F,  0.262866F }, {  0.850651F, -0.525731F,  0.000000F }, {  0.955423F, -0.295242F,  0.000000F },
				{  0.864188F, -0.442863F,  0.238856F }, {  0.951056F, -0.162460F,  0.262866F }, {  0.809017F, -0.309017F,  0.500000F }, {  0.681718F, -0.147621F,  0.716567F },
				{  0.850651F,  0.000000F,  0.525731F }, {  0.864188F,  0.442863F, -0.238856F }, {  0.809017F,  0.309017F, -0.500000F }, {  0.951056F,  0.162460F, -0.262866F },
				{  0.525731F,  0.000000F, -0.850651F }, {  0.681718F,  0.147621F, -0.716567F }, {  0.681718F, -0.147621F, -0.716567F }, {  0.850651F,  0.000000F, -0.525731F },
				{  0.809017F, -0.309017F, -0.500000F }, {  0.864188F, -0.442863F, -0.238856F }, {  0.951056F, -0.162460F, -0.262866F }, {  0.147621F,  0.716567F, -0.681718F },
				{  0.309017F,  0.500000F, -0.809017F }, {  0.425325F,  0.688191F, -0.587785F }, {  0.442863F,  0.238856F, -0.864188F }, {  0.587785F,  0.425325F, -0.688191F },
				{  0.688191F,  0.587785F, -0.425325F }, { -0.147621F,  0.716567F, -0.681718F }, { -0.309017F,  0.500000F, -0.809017F }, {  0.000000F,  0.525731F, -0.850651F },
				{ -0.525731F,  0.000000F, -0.850651F }, { -0.442863F,  0.238856F, -0.864188F }, { -0.295242F,  0.000000F, -0.955423F }, { -0.162460F,  0.262866F, -0.951056F },
				{  0.000000F,  0.000000F, -1.000000F }, {  0.295242F,  0.000000F, -0.955423F }, {  0.162460F,  0.262866F, -0.951056F }, { -0.442863F, -0.238856F, -0.864188F },
				{ -0.309017F, -0.500000F, -0.809017F }, { -0.162460F, -0.262866F, -0.951056F }, {  0.000000F, -0.850651F, -0.525731F }, { -0.147621F, -0.716567F, -0.681718F },
				{  0.147621F, -0.716567F, -0.681718F }, {  0.000000F, -0.525731F, -0.850651F }, {  0.309017F, -0.500000F, -0.809017F }, {  0.442863F, -0.238856F, -0.864188F },
				{  0.162460F, -0.262866F, -0.951056F }, {  0.238856F, -0.864188F, -0.442863F }, {  0.500000F, -0.809017F, -0.309017F }, {  0.425325F, -0.688191F, -0.587785F },
				{  0.716567F, -0.681718F, -0.147621F }, {  0.688191F, -0.587785F, -0.425325F }, {  0.587785F, -0.425325F, -0.688191F }, {  0.000000F, -0.955423F, -0.295242F },
				{  0.000000F, -1.000000F,  0.000000F }, {  0.262866F, -0.951056F, -0.162460F }, {  0.000000F, -0.850651F,  0.525731F }, {  0.000000F, -0.955423F,  0.295242F },
				{  0.238856F, -0.864188F,  0.442863F }, {  0.262866F, -0.951056F,  0.162460F }, {  0.500000F, -0.809017F,  0.309017F }, {  0.716567F, -0.681718F,  0.147621F },
				{  0.525731F, -0.850651F,  0.000000F }, { -0.238856F, -0.864188F, -0.442863F }, { -0.500000F, -0.809017F, -0.309017F }, { -0.262866F, -0.951056F, -0.162460F },
				{ -0.850651F, -0.525731F,  0.000000F }, { -0.716567F, -0.681718F, -0.147621F }, { -0.716567F, -0.681718F,  0.147621F }, { -0.525731F, -0.850651F,  0.000000F },
				{ -0.500000F, -0.809017F,  0.309017F }, { -0.238856F, -0.864188F,  0.442863F }, { -0.262866F, -0.951056F,  0.162460F }, { -0.864188F, -0.442863F,  0.238856F },
				{ -0.809017F, -0.309017F,  0.500000F }, { -0.688191F, -0.587785F,  0.425325F }, { -0.681718F, -0.147621F,  0.716567F }, { -0.442863F, -0.238856F,  0.864188F },
				{ -0.587785F, -0.425325F,  0.688191F }, { -0.309017F, -0.500000F,  0.809017F }, { -0.147621F, -0.716567F,  0.681718F }, { -0.425325F, -0.688191F,  0.587785F },
				{ -0.162460F, -0.262866F,  0.951056F }, {  0.442863F, -0.238856F,  0.864188F }, {  0.162460F, -0.262866F,  0.951056F }, {  0.309017F, -0.500000F,  0.809017F },
				{  0.147621F, -0.716567F,  0.681718F }, {  0.000000F, -0.525731F,  0.850651F }, {  0.425325F, -0.688191F,  0.587785F }, {  0.587785F, -0.425325F,  0.688191F },
				{  0.688191F, -0.587785F,  0.425325F }, { -0.955423F,  0.295242F,  0.000000F }, { -0.951056F,  0.162460F,  0.262866F }, { -1.000000F,  0.000000F,  0.000000F },
				{ -0.850651F,  0.000000F,  0.525731F }, { -0.955423F, -0.295242F,  0.000000F }, { -0.951056F, -0.162460F,  0.262866F }, { -0.864188F,  0.442863F, -0.238856F },
				{ -0.951056F,  0.162460F, -0.262866F }, { -0.809017F,  0.309017F, -0.500000F }, { -0.864188F, -0.442863F, -0.238856F }, { -0.951056F, -0.162460F, -0.262866F },
				{ -0.809017F, -0.309017F, -0.500000F }, { -0.681718F,  0.147621F, -0.716567F }, { -0.681718F, -0.147621F, -0.716567F }, { -0.850651F,  0.000000F, -0.525731F },
				{ -0.688191F,  0.587785F, -0.425325F }, { -0.587785F,  0.425325F, -0.688191F }, { -0.425325F,  0.688191F, -0.587785F }, { -0.425325F, -0.688191F, -0.587785F },
				{ -0.587785F, -0.425325F, -0.688191F }, { -0.688191F, -0.587785F, -0.425325F }
			}};

			bool
			loadMDL (std::istream & file, Shape< vertex_data_t, index_data_t > & geometry)
			{
				mdl_header_t header{};
				file.read(reinterpret_cast< char * >(&header), sizeof(mdl_header_t));

				/* NOTE: The skin size divides every texture coordinate below: a zero or negative size from the (untrusted)
				 * file used to put inf / NaN into the geometry. */
				if ( !file || header.skinwidth <= 0 || header.skinheight <= 0 )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), unreadable header or a skin size that is not positive !");

					return false;
				}

				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_skins)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), skin count exceeds the stream size !");
				
					return false;
				}
				
				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_verts)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), texcoord count exceeds the stream size !");
				
					return false;
				}
				
				std::vector< mdl_texCoord_t > textureCoordinates(static_cast< std::size_t >(header.num_verts));
				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_tris)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), triangle count exceeds the stream size !");
				
					return false;
				}
				
				std::vector< mdl_triangle_t > triangles(static_cast< std::size_t >(header.num_tris));
				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_frames)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), frame count exceeds the stream size !");
				
					return false;
				}
				
				std::vector< mdl_frame_t > frames(static_cast< std::size_t >(header.num_frames));

				/* The skins are not used by the geometry: skipped. A single skin is "int group = 0; image"; a skin GROUP is
				 * "int group != 0; int count; float intervals[count]; images[count]" (Quake's modelgen.h) — it used to be
				 * read as one image, and the rest of the file shifted (2026-10-17, owner decision: read the variants). */
				const uint64_t skinSize = static_cast< uint64_t >(static_cast< uint32_t >(header.skinwidth)) * static_cast< uint64_t >(static_cast< uint32_t >(header.skinheight));

				for ( int skinIndex = 0; skinIndex < header.num_skins; ++skinIndex )
				{
					int group = 0;
					file.read(reinterpret_cast< char * >(&group), sizeof(int));

					uint64_t images = 1;

					if ( group != 0 )
					{
						int count = 0;
						file.read(reinterpret_cast< char * >(&count), sizeof(int));

						if ( !file || count <= 0 || FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(count)) )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), invalid skin group !");

							return false;
						}

						images = static_cast< uint64_t >(count);
						file.seekg(static_cast< std::streamoff >(images * sizeof(float)), std::ios::cur);
					}

					if ( !file || FileFormatMDx::exceedsStream(file, images * skinSize) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), skin size exceeds the stream size !");

						return false;
					}

					file.seekg(static_cast< std::streamoff >(images * skinSize), std::ios::cur);
				}

				file.read(reinterpret_cast< char * >(textureCoordinates.data()), static_cast< std::streamsize >(sizeof(mdl_texCoord_t) * textureCoordinates.size()));
				file.read(reinterpret_cast< char * >(triangles.data()), static_cast< std::streamsize >(sizeof(mdl_triangle_t) * triangles.size()));

				/* A simple frame: bounding box, name, vertices. */
				const auto readSimpleFrame = [&file, &header] (mdl_simpleframe_t & simpleFrame) {
					simpleFrame.verts.resize(static_cast< std::size_t >(header.num_verts));
					file.read(reinterpret_cast< char * >(&simpleFrame.bboxmin), sizeof(mdl_vertex_t));
					file.read(reinterpret_cast< char * >(&simpleFrame.bboxmax), sizeof(mdl_vertex_t));
					file.read(simpleFrame.name.data(), static_cast< std::streamsize >(simpleFrame.name.size()));
					file.read(reinterpret_cast< char * >(simpleFrame.verts.data()), static_cast< std::streamsize >(sizeof(mdl_vertex_t) * simpleFrame.verts.size()));
				};

				const uint64_t simpleFrameBytes = (2 * sizeof(mdl_vertex_t)) + 16 + (static_cast< uint64_t >(header.num_verts) * sizeof(mdl_vertex_t));

				for ( auto & frame : frames )
				{
					if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_verts)) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), vertex count exceeds the stream size !");

						return false;
					}

					file.read(reinterpret_cast< char * >(&frame.type), sizeof(int));

					if ( frame.type == 0 )
					{
						readSimpleFrame(frame.frame);

						continue;
					}

					/* A frame GROUP: "int count; bboxmin; bboxmax; float intervals[count]; simple frames[count]" (no type
					 * before each). It used to be read as one simple frame. Its FIRST frame stands for it. */
					int count = 0;
					file.read(reinterpret_cast< char * >(&count), sizeof(int));

					if ( !file || count <= 0 || FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(count)) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), invalid frame group !");

						return false;
					}

					const auto skipped = static_cast< uint64_t >(count - 1) * simpleFrameBytes;

					file.seekg(static_cast< std::streamoff >((2 * sizeof(mdl_vertex_t)) + (static_cast< uint64_t >(count) * sizeof(float))), std::ios::cur);
					readSimpleFrame(frame.frame);

					if ( !file || FileFormatMDx::exceedsStream(file, skipped) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), frame group exceeds the stream size !");

						return false;
					}

					file.seekg(static_cast< std::streamoff >(skipped), std::ios::cur);
				}

				/* A truncated file used to leave zeros in place of the missing data: refused. */
				if ( !file )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), truncated file !");

					return false;
				}

				if ( header.num_tris <= 0 )
				{
					return false;
				}

				const auto triangleCount = static_cast< uint32_t >(header.num_tris);
				const auto skinWidth = static_cast< vertex_data_t >(header.skinwidth);
				const auto skinHeight = static_cast< vertex_data_t >(header.skinheight);

				geometry.reserveData(triangleCount * 3, triangleCount * 3, 0U, triangleCount);

				ShapeBuilderOptions< vertex_data_t > options{};
				options.enableGlobalVertexColor(PixelFactory::White);

				ShapeBuilder builder{geometry, options};
				builder.beginConstruction(ConstructionMode::Triangles);

				if ( frames.empty() )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), no frame to build the geometry from !");

					return false;
				}

				const int frameIndex = 0; // Default to first frame

				for ( uint32_t triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++ )
				{
					/* ⚠️ Reverse the vertex order (2,1,0): ID Tech stores its triangles in the opposite
					 * winding to the engine's front-face convention. MEASURED, Aug 2026: this is a FORMAT
					 * convention, NOT a compensation for the coordinate transform. It survives the Y-up
					 * flip untouched — removing it renders every ID model inside out (boss1.md2 shows its
					 * inner limb faces and a hollow head). Do not couple it to the transform's determinant. */
					for ( int vertexIndex = 2; vertexIndex >= 0; vertexIndex-- )
					{
						const auto vertexRef = triangles[triangleIndex].vertex[static_cast< std::size_t >(vertexIndex)];

						/* Index comes straight from the file: bound it against the declared vertex count
						 * before dereferencing (fuzz_mdx class of bug: OOB read / SEGV on hostile MDL). */
						if ( vertexRef < 0 || vertexRef >= header.num_verts )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), triangle vertex index out of range !");

							return false;
						}

						/* Range-checked just above: 0 <= vertexRef < num_verts. */
						const auto vertexTableIndex = static_cast< std::size_t >(vertexRef);
						const auto & vertex = frames[frameIndex].frame.verts[vertexTableIndex];

						if ( static_cast< std::size_t >(vertex.normalIndex) >= s_anorms.size() )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMDL(), normal index out of range !");

							return false;
						}

						const auto & normal = s_anorms[vertex.normalIndex];
						const auto & textureCoordinate = textureCoordinates[vertexTableIndex];

						auto s = static_cast< vertex_data_t >(textureCoordinate.s);
						auto t = static_cast< vertex_data_t >(textureCoordinate.t);

						if ( !triangles[triangleIndex].facesfront && textureCoordinate.onseam )
						{
							s += skinWidth * 0.5F;
						}

						/* ID Tech (X forward, Y left, Z up) -> engine (Y up, +Z model front): (q.y, q.z, q.x).
						 * ⚠️ This is a ROTATION (det +1), NOT a mirror. It used to be (q.y, -q.z, q.x),
						 * det -1, which is why a winding reversal accompanied it — both died with the
						 * Y-up flip and they MUST move together. */
						builder.setPosition(
							(header.scale[1] * static_cast< vertex_data_t >(vertex.v[1]) + header.translate[1]) * IDTechUnitScale,
							(header.scale[2] * static_cast< vertex_data_t >(vertex.v[2]) + header.translate[2]) * IDTechUnitScale,
							(header.scale[0] * static_cast< vertex_data_t >(vertex.v[0]) + header.translate[0]) * IDTechUnitScale
						);
						builder.setNormal(
							static_cast< vertex_data_t >(normal[1]),
							static_cast< vertex_data_t >(normal[2]),
							static_cast< vertex_data_t >(normal[0])
						);
						builder.setTextureCoordinates(
							(s + 0.5F) / skinWidth,
							(t + 0.5F) / skinHeight
						);
						builder.newVertex();
					}
				}

				builder.endConstruction();

				return true;
			}

			// =========================================================================================================
			// MD2 Section
			// =========================================================================================================
			using md2_vec3_t = std::array< float, 3 >;

			struct md2_header_t
			{
				int ident; int version; int skinwidth; int skinheight; int framesize;
				int num_skins; int num_vertices; int num_st; int num_tris; int num_glcmds; int num_frames;
				int offset_skins; int offset_st; int offset_tris; int offset_frames; int offset_glcmds; int offset_end;
			};

			struct md2_vertex_t
			{
				std::array< unsigned char, 3 > v{0, 0, 0};
				unsigned char normalIndex = 0;
			};

			struct md2_triangle_t
			{
				std::array< unsigned short, 3 > vertex{0, 0, 0};
				std::array< unsigned short, 3 > st{0, 0, 0};
			};

			struct md2_texCoord_t
			{
				short s = 0;
				short t = 0;
			};

			struct md2_frame_t
			{
				md2_vec3_t scale{};
				md2_vec3_t translate{};
				std::array< char, 16 > name{};
				std::vector< md2_vertex_t > verts;
			};

			bool
			loadMD2 (std::istream & file, Shape< vertex_data_t, index_data_t > & geometry)
			{
				md2_header_t header{};
				file.read(reinterpret_cast< char * >(&header), sizeof(md2_header_t));

				/* NOTE: The skin size divides every texture coordinate below (see loadMDL()). */
				if ( !file || header.skinwidth <= 0 || header.skinheight <= 0 )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMD2(), unreadable header or a skin size that is not positive !");

					return false;
				}

				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_st)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), texcoord count exceeds the stream size !");
				
					return false;
				}
				
				std::vector< md2_texCoord_t > textureCoordinates(static_cast< std::size_t >(header.num_st));
				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_tris)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), triangle count exceeds the stream size !");
				
					return false;
				}
				
				std::vector< md2_triangle_t > triangles(static_cast< std::size_t >(header.num_tris));
				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_frames)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), frame count exceeds the stream size !");
				
					return false;
				}
				
				std::vector< md2_frame_t > frames(static_cast< std::size_t >(header.num_frames));

				file.seekg(header.offset_st, std::ios::beg);
				file.read(reinterpret_cast< char * >(textureCoordinates.data()), static_cast< std::streamsize >(sizeof(md2_texCoord_t) * textureCoordinates.size()));

				file.seekg(header.offset_tris, std::ios::beg);
				file.read(reinterpret_cast< char * >(triangles.data()), static_cast< std::streamsize >(sizeof(md2_triangle_t) * triangles.size()));

				file.seekg(header.offset_frames, std::ios::beg);

				for ( auto & frame : frames )
				{
					if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_vertices)) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMD2(), vertex count exceeds the stream size !");
					
						return false;
					}
					
					frame.verts.resize(static_cast< std::size_t >(header.num_vertices));
					file.read(reinterpret_cast< char * >(&frame.scale), sizeof(md2_vec3_t));
					file.read(reinterpret_cast< char * >(&frame.translate), sizeof(md2_vec3_t));
					file.read(reinterpret_cast< char * >(&frame.name), sizeof(char) * 16);
					file.read(reinterpret_cast< char * >(frame.verts.data()), static_cast< std::streamsize >(sizeof(md2_vertex_t) * frame.verts.size()));
				}

				if ( header.num_tris <= 0 )
				{
					return false;
				}

				const auto triangleCount = static_cast< uint32_t >(header.num_tris);
				const auto skinWidth = static_cast< vertex_data_t >(header.skinwidth);
				const auto skinHeight = static_cast< vertex_data_t >(header.skinheight);

				geometry.reserveData(triangleCount * 3, triangleCount * 3, 0U, triangleCount);

				ShapeBuilderOptions< vertex_data_t > options{};
				options.enableGlobalVertexColor(PixelFactory::White);
				ShapeBuilder builder{geometry, options};
				builder.beginConstruction(ConstructionMode::Triangles);

				if ( frames.empty() )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMD2(), no frame to build the geometry from !");

					return false;
				}

				const int frameIndex = 0;

				for ( uint32_t triangleIndex = 0; triangleIndex < triangleCount; triangleIndex++ )
				{
					/* ⚠️ Reverse the vertex order (2,1,0): ID Tech stores its triangles in the opposite
					 * winding to the engine's front-face convention. MEASURED, Aug 2026: this is a FORMAT
					 * convention, NOT a compensation for the coordinate transform. It survives the Y-up
					 * flip untouched — removing it renders every ID model inside out (boss1.md2 shows its
					 * inner limb faces and a hollow head). Do not couple it to the transform's determinant. */
					for ( int vertexIndex = 2; vertexIndex >= 0; vertexIndex-- )
					{
						const auto vertexRef = triangles[triangleIndex].vertex[static_cast< std::size_t >(vertexIndex)];
						const auto texCoordRef = triangles[triangleIndex].st[static_cast< std::size_t >(vertexIndex)];

						/* Indices come straight from the file: bound them against the declared table sizes
						 * before dereferencing (fuzz_mdx: OOB read / SEGV on hostile MD2). */
						if ( vertexRef >= header.num_vertices || texCoordRef >= header.num_st )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMD2(), triangle vertex/texcoord index out of range !");

							return false;
						}

						const auto & frame = frames[frameIndex];
						const auto & vertex = frame.verts[vertexRef];

						if ( static_cast< std::size_t >(vertex.normalIndex) >= s_anorms.size() )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMD2(), normal index out of range !");

							return false;
						}

						const auto & normal = s_anorms[vertex.normalIndex];
						const auto & textureCoordinate = textureCoordinates[texCoordRef];

						/* ID Tech (X forward, Y left, Z up) -> engine (Y up, +Z model front): (q.y, q.z, q.x).
						 * ⚠️ This is a ROTATION (det +1), NOT a mirror. It used to be (q.y, -q.z, q.x),
						 * det -1, which is why a winding reversal accompanied it — both died with the
						 * Y-up flip and they MUST move together. */
						builder.setPosition(
							(frame.scale[1] * static_cast< vertex_data_t >(vertex.v[1]) + frame.translate[1]) * IDTechUnitScale,
							(frame.scale[2] * static_cast< vertex_data_t >(vertex.v[2]) + frame.translate[2]) * IDTechUnitScale,
							(frame.scale[0] * static_cast< vertex_data_t >(vertex.v[0]) + frame.translate[0]) * IDTechUnitScale
						);
						builder.setNormal(
							static_cast< vertex_data_t >(normal[1]),
							static_cast< vertex_data_t >(normal[2]),
							static_cast< vertex_data_t >(normal[0])
						);
						builder.setTextureCoordinates(
							static_cast< vertex_data_t >(textureCoordinate.s) / skinWidth,
							static_cast< vertex_data_t >(textureCoordinate.t) / skinHeight
						);
						builder.newVertex();
					}
				}

				builder.endConstruction();

				return true;
			}

			// =========================================================================================================
			// MD3 Section
			// =========================================================================================================
			using md3_vec3_t = std::array< float, 3 >;
			using md3_vec2_t = std::array< float, 2 >;

			struct md3_header_t
			{
				int ident; 
				int version; 
				char name[64]; 
				int flags;
				int num_frames; 
				int num_tags; 
				int num_surfaces; 
				int num_skins;
				int offset_frames; 
				int offset_tags; 
				int offset_surfaces; 
				int offset_eof;
			};

			struct md3_surface_t
			{
				int ident; 
				char name[64]; 
				int flags;
				int num_frames; 
				int num_shaders; 
				int num_verts; 
				int num_triangles;
				int offset_triangles; 
				int offset_shaders; 
				int offset_st; 
				int offset_xyzn; 
				int offset_end;
			};

			struct md3_triangle_t
			{
				int indexes[3];
			};
			
			struct md3_shader_t
			{
				char name[64]; 
				int shader_index;
			};
			
			struct md3_texCoord_t
			{
				float s; 
				float t;
			};
			
			struct md3_vertex_t
			{
				short v[3]; 
				unsigned char normal[2];
			};

			bool
			loadMD3 (std::istream & file, Shape< vertex_data_t, index_data_t > & geometry)
			{
				md3_header_t header{};
				file.read(reinterpret_cast< char * >(&header), sizeof(md3_header_t));

				/* NOTE: A short file used to leave most of the header indeterminate; only the stream's fail state made the
				 * size check below refuse it, by luck. */
				if ( !file )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMD3(), unreadable header !");

					return false;
				}

				geometry.clear();
				
				// Count total size to reserve
				uint64_t totalTriangles = 0;
				/* 64-bit: surface offsets come from the file and accumulate; summing them as int
				 * overflows on hostile input (signed overflow = UB, found by fuzz_mdx). std::streamoff
				 * is 64-bit, so seekg() takes the widened value directly. */
				int64_t currentSurfaceOffset = header.offset_surfaces;
				
				if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(header.num_surfaces)) )
				{
					Logging::error("VertexFactory::FileFormatMDx", "readStream(), surface count exceeds the stream size !");
				
					return false;
				}
				
				const auto surfaceCount = static_cast< std::size_t >(header.num_surfaces);
				std::vector< md3_surface_t > surfaces(surfaceCount);
				
				for ( std::size_t surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex )
				{
					file.seekg(currentSurfaceOffset, std::ios::beg);
					file.read(reinterpret_cast< char * >(&surfaces[surfaceIndex]), sizeof(md3_surface_t));

					if ( !file )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMD3(), unreadable surface header !");

						return false;
					}

					/* num_triangles is untrusted: reject a negative or stream-exceeding count, and keep the
					 * running total bounded so the reserveData() below cannot request gigabytes (fuzz_mdx OOM). */
					if ( surfaces[surfaceIndex].num_triangles < 0 )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMD3(), negative triangle count !");

						return false;
					}

					totalTriangles += static_cast< uint64_t >(surfaces[surfaceIndex].num_triangles);

					if ( FileFormatMDx::exceedsStream(file, totalTriangles) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMD3(), triangle total exceeds the stream size !");

						return false;
					}

					currentSurfaceOffset += surfaces[surfaceIndex].offset_end;
				}

				if ( totalTriangles == 0 )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMD3(), no triangle to build the geometry from !");

					return false;
				}

				geometry.reserveData(static_cast< uint32_t >(totalTriangles) * 3, static_cast< uint32_t >(totalTriangles) * 3, 0U, static_cast< uint32_t >(totalTriangles));

				ShapeBuilderOptions< vertex_data_t > options{};
				options.enableGlobalVertexColor(PixelFactory::White);
				
				ShapeBuilder builder{geometry, options};
				builder.beginConstruction(ConstructionMode::Triangles);

				currentSurfaceOffset = header.offset_surfaces;

				for ( std::size_t surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex )
				{
					const md3_surface_t surf = surfaces[surfaceIndex];

					// Read data for this surface
					if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(surf.num_triangles)) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "readStream(), triangle count exceeds the stream size !");
					
						return false;
					}
					
					std::vector< md3_triangle_t > tris(static_cast< std::size_t >(surf.num_triangles));
					if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(surf.num_verts)) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "readStream(), vertex count exceeds the stream size !");
					
						return false;
					}
					
					std::vector< md3_vertex_t > verts(static_cast< std::size_t >(surf.num_verts));
					if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(surf.num_verts)) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "readStream(), texcoord count exceeds the stream size !");
					
						return false;
					}
					
					std::vector< md3_texCoord_t > uvs(static_cast< std::size_t >(surf.num_verts));

					// Triangles
					file.seekg(currentSurfaceOffset + surf.offset_triangles, std::ios::beg);
					file.read(reinterpret_cast< char * >(tris.data()), static_cast< std::streamsize >(tris.size() * sizeof(md3_triangle_t)));

					// Vertices (Frame 0 only for static shape)
					file.seekg(currentSurfaceOffset + surf.offset_xyzn, std::ios::beg);
					file.read(reinterpret_cast< char * >(verts.data()), static_cast< std::streamsize >(verts.size() * sizeof(md3_vertex_t)));

					// UVs
					file.seekg(currentSurfaceOffset + surf.offset_st, std::ios::beg);
					file.read(reinterpret_cast< char * >(uvs.data()), static_cast< std::streamsize >(uvs.size() * sizeof(md3_texCoord_t)));

					// Scale factor for int16 XYZ
					constexpr float MD3_XYZ_SCALE = 1.0f / 64.0f;

					for ( const auto & tri : tris )
					{
						/* ⚠️ Reverse the vertex order (2,1,0): ID Tech stores its triangles in the opposite
						 * winding to the engine's front-face convention. MEASURED, Aug 2026: this is a FORMAT
						 * convention, NOT a compensation for the coordinate transform. It survives the Y-up
						 * flip untouched — removing it renders every ID model inside out (boss1.md2 shows its
						 * inner limb faces and a hollow head). Do not couple it to the transform's determinant. */
						for ( int k = 2; k >= 0; --k )
						{
							const int idx = tri.indexes[k];

							/* Index from the file: bound it against the surface vertex count (fuzz_mdx: OOB / SEGV on hostile MD3). */
							if ( idx < 0 || idx >= surf.num_verts )
							{
								Logging::error("VertexFactory::FileFormatMDx", "loadMD3(), triangle vertex index out of range !");

								return false;
							}

							/* Range-checked just above: 0 <= idx < num_verts. */
							const auto vertexTableIndex = static_cast< std::size_t >(idx);
							const auto & v = verts[vertexTableIndex];
							const auto & uv = uvs[vertexTableIndex];

							/* Decode the normal as Quake III's renderer does (ioquake3 tr_surface.c, LerpMeshVertexes): the file
							 * holds a little-endian short, "lat = (normal >> 8) & 0xff; lng = normal & 0xff" — byte 1 is the
							 * latitude, byte 0 the longitude, 256 steps per turn. Both were swapped (and divided by 255): on
							 * fembotbig.md3 the decoded normals agreed with the geometry at |cos| 0.53 on average (random),
							 * 0.89 decoded right (2026-10-17). */
							constexpr float StepAngle = std::numbers::pi_v< float > * 2.0F / 256.0F;
							const float lat = static_cast< float >(v.normal[1]) * StepAngle;
							const float lng = static_cast< float >(v.normal[0]) * StepAngle;
							const float nx = Math::cosine(lat) * Math::sine(lng);
							const float ny = Math::sine(lat) * Math::sine(lng);
							const float nz = Math::cosine(lng);

							/* ID Tech (X forward, Y left, Z up) -> engine (Y up, +Z model front): (q.y, q.z, q.x).
						 * ⚠️ This is a ROTATION (det +1), NOT a mirror. It used to be (q.y, -q.z, q.x),
						 * det -1, which is why a winding reversal accompanied it — both died with the
						 * Y-up flip and they MUST move together. */
							builder.setPosition(
								static_cast< vertex_data_t >(v.v[1]) * MD3_XYZ_SCALE * IDTechUnitScale,
								static_cast< vertex_data_t >(v.v[2]) * MD3_XYZ_SCALE * IDTechUnitScale,
								static_cast< vertex_data_t >(v.v[0]) * MD3_XYZ_SCALE * IDTechUnitScale
							);
							builder.setNormal(
								static_cast< vertex_data_t >(ny),
								static_cast< vertex_data_t >(nz),
								static_cast< vertex_data_t >(nx)
							);
							builder.setTextureCoordinates(
								static_cast< vertex_data_t >(uv.s),
								static_cast< vertex_data_t >(uv.t)
							);
							builder.newVertex();
						}
					}
					currentSurfaceOffset += surf.offset_end;
				}

				builder.endConstruction();

				return true;
			}

			// =========================================================================================================
			// MD5 Section
			// =========================================================================================================

			struct md5_joint_t
			{
				std::string name;
				int parent{0};
				std::array< float, 3 > pos{};
				std::array< float, 4 > orient{}; // Quaternion (x, y, z, w)
			};

			struct md5_weight_t
			{
				int jointIndex;
				float bias;
				std::array< float, 3 > pos;
			};

			struct md5_vertex_t
			{
				std::array< float, 2 > uv;
				int startWeight;
				int countWeight;
			};

			struct md5_mesh_t
			{
				std::string shader;
				std::vector< md5_vertex_t > verts;
				std::vector< std::array< int, 3 > > tris;
				std::vector< md5_weight_t > weights;
			};

			// Quaternion helpers
			static
			void
			computeW (std::array< float, 4 > & q)
			{
				const float t = 1.0f - (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);

				q[3] = (t < 0.0f) ? 0.0f : -std::sqrt(t);
			}

			static
			void
			rotatePoint (const std::array< float, 4 > & q, const std::array< float, 3 > & in, std::array< float, 3 > & out)
			{
				// Quaternion rotation P_out = Q * P_in * Q^-1
				// Optimized:
				float x = q[0], y = q[1], z = q[2], w = q[3];
				const float ix = ((w * in[0])) + ((y * in[2])) - ((z * in[1]));
				const float iy = ((w * in[1])) + ((z * in[0])) - ((x * in[2]));
				const float iz = ((w * in[2])) + ((x * in[1])) - ((y * in[0]));
				const float iw = ((-x * in[0])) - ((y * in[1])) - ((z * in[2]));

				out[0] = ix * w + iw * -x + iy * -z - iz * -y;
				out[1] = iy * w + iw * -y + iz * -x - ix * -z;
				out[2] = iz * w + iw * -z + ix * -y - iy * -x;
			}

			/**
			 * @brief Converts an MD5 position vector from ID Tech coordinate space to engine space.
			 * @note MD5 uses right-handed Z-up; the engine is Y-up. Combined transform:
			 * (md5.y, md5.z, md5.x) * IDTechUnitScale — a ROTATION (det +1), not a mirror.
			 * @param md5Pos The position in MD5 coordinate space.
			 * @return Math::Vector< 3, vertex_data_t >
			 */
			static
			Math::Vector< 3, vertex_data_t >
			md5ToEnginePosition (const std::array< float, 3 > & md5Pos) noexcept
			{
				return {
					static_cast< vertex_data_t >(md5Pos[1]) * IDTechUnitScale,
					static_cast< vertex_data_t >(md5Pos[2]) * IDTechUnitScale,
					static_cast< vertex_data_t >(md5Pos[0]) * IDTechUnitScale
				};
			}

			/**
			 * @brief Converts an MD5 quaternion from ID Tech coordinate space to engine space.
			 * @note Uses the rotation matrix path: quat → matrix → coordinate transform → matrix → quat.
			 * The coordinate change matrix M maps (x,y,z)_md5 → (y,z,x)_engine — a ROTATION (det +1).
			 * R_engine = M * R_md5 * M^T.
			 * ⚠️⚠️ M MUST stay identical to the one md5ToEnginePosition() applies. They were split
			 * at the Y-up flip — positions converted, orientations left on the old (y,-z,x) mirror —
			 * and a skinned MD5 then renders UPSIDE DOWN while every other ID format is upright,
			 * because the vertices are built from joint orientations, not from raw positions.
			 * @param md5Orient The quaternion in MD5 coordinate space (x, y, z, w).
			 * @return Math::Quaternion< vertex_data_t >
			 */
			static
			Math::Quaternion< vertex_data_t >
			md5ToEngineRotation (const std::array< float, 4 > & md5Orient) noexcept
			{
				/* Build the MD5 quaternion. */
				const Math::Quaternion< vertex_data_t > qMD5{
					static_cast< vertex_data_t >(md5Orient[0]),
					static_cast< vertex_data_t >(md5Orient[1]),
					static_cast< vertex_data_t >(md5Orient[2]),
					static_cast< vertex_data_t >(md5Orient[3])
				};

				/* Get proper column-major rotation matrix from MD5 quaternion. */
				const auto rotMD5 = qMD5.toRotationMatrix4();

				/* Coordinate change matrix M: engine = (md5.y, md5.z, md5.x).
				 * Using row-major constructor: row0=(0,1,0,0), row1=(0,0,1,0), row2=(1,0,0,0), row3=(0,0,0,1). */
				constexpr auto Zero = static_cast< vertex_data_t >(0);
				constexpr auto One = static_cast< vertex_data_t >(1);

				const Math::Matrix< 4, vertex_data_t > M{
					Zero, One,  Zero, Zero,
					Zero, Zero, One,  Zero,
					One,  Zero, Zero, Zero,
					Zero, Zero, Zero, One
				};

				/* M^T (transpose). M is orthogonal, so this is also its inverse. */
				const Math::Matrix< 4, vertex_data_t > MT{
					Zero, Zero, One,  Zero,
					One,  Zero, Zero, Zero,
					Zero, One,  Zero, Zero,
					Zero, Zero, Zero, One
				};

				/* R_engine = M * R_md5 * M^T */
				const auto rotEngine = M * rotMD5 * MT;

				return Math::Quaternion< vertex_data_t >{rotEngine};
			}

			bool
			loadMD5 (std::istream & file, ShapeLoadResult< vertex_data_t, index_data_t > & result)
			{
				auto & geometry = result.shape;
				std::string line;
				std::vector< md5_joint_t > joints;
				std::vector< md5_mesh_t > meshes;

				int numJoints = 0;
				int numMeshes = 0;

				/* ---- Phase 1: Parse MD5 file ---- */
				while ( std::getline(file, line) )
				{
					if ( line.find("numJoints") != std::string::npos )
					{
						std::stringstream(line) >> line >> numJoints;
					}
					else if ( line.find("numMeshes") != std::string::npos )
					{
						std::stringstream(line) >> line >> numMeshes;
					}
					else if ( line.find("joints {") != std::string::npos )
					{
						if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(numJoints)) )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), joint count exceeds the stream size !");
						
							return false;
						}
						
						joints.resize(static_cast< std::size_t >(numJoints));

						for ( auto & joint : joints )
						{
							/* NOTE: A block holding fewer lines than its declared count used to read the closing brace and the
							 * next blocks as entries: refused (no joint line contains a '}'). */
							if ( !std::getline(file, line) || line.find('}') != std::string::npos )
							{
								Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), fewer joint lines than declared !");

								return false;
							}

							const size_t startQuote = line.find('"');
							const size_t endQuote = line.find('"', startQuote + 1);
							joint.name = line.substr(startQuote + 1, endQuote - startQuote - 1);

							std::stringstream ss(line.substr(endQuote + 1));

							char trash;

							ss >> joint.parent >> trash
							   >> joint.pos[0] >> joint.pos[1] >> joint.pos[2] >> trash >> trash
							   >> joint.orient[0] >> joint.orient[1] >> joint.orient[2];

							computeW(joint.orient);
						}
					}
					else if ( line.find("mesh {") != std::string::npos )
					{
						md5_mesh_t mesh;

						while ( std::getline(file, line) && line.find("}") == std::string::npos )
						{
							if ( line.find("shader") != std::string::npos )
							{
								const size_t start = line.find('"');
								const size_t end = line.find('"', start + 1);
								mesh.shader = line.substr(start + 1, end - start - 1);
							}
							else if ( line.find("numverts") != std::string::npos )
							{
								int num; std::stringstream(line) >> line >> num;

								if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(num)) )
								{
									Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), vertex count exceeds the stream size !");
								
									return false;
								}
								
								mesh.verts.resize(static_cast< std::size_t >(num));

								for ( auto & vert : mesh.verts )
								{
									/* NOTE: A block holding fewer lines than its declared count used to read the closing brace and the
									 * next blocks as entries: refused (no vertex line contains a '}'). */
									if ( !std::getline(file, line) || line.find('}') != std::string::npos )
									{
										Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), fewer vertex lines than declared !");

										return false;
									}
									std::stringstream ss(line);
									std::string temp; char trash;

									ss >> temp >> temp >> trash >> vert.uv[0] >> vert.uv[1] >> trash >> vert.startWeight >> vert.countWeight;
								}
							}
							else if ( line.find("numtris") != std::string::npos )
							{
								int num; std::stringstream(line) >> line >> num;

								if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(num)) )
								{
									Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), triangle count exceeds the stream size !");
								
									return false;
								}
								
								mesh.tris.resize(static_cast< std::size_t >(num));

								for ( auto & tri : mesh.tris )
								{
									/* NOTE: A block holding fewer lines than its declared count used to read the closing brace and the
									 * next blocks as entries: refused (no triangle line contains a '}'). */
									if ( !std::getline(file, line) || line.find('}') != std::string::npos )
									{
										Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), fewer triangle lines than declared !");

										return false;
									}
									std::stringstream ss(line);
									std::string temp;

									ss >> temp >> temp >> tri[0] >> tri[1] >> tri[2];
								}
							}
							else if ( line.find("numweights") != std::string::npos )
							{
								int num; std::stringstream(line) >> line >> num;
								if ( FileFormatMDx::exceedsStream(file, static_cast< uint64_t >(num)) )
								{
									Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), weight count exceeds the stream size !");
								
									return false;
								}
								
								mesh.weights.resize(static_cast< std::size_t >(num));

								for ( auto & weight : mesh.weights )
								{
									/* NOTE: A block holding fewer lines than its declared count used to read the closing brace and the
									 * next blocks as entries: refused (no weight line contains a '}'). */
									if ( !std::getline(file, line) || line.find('}') != std::string::npos )
									{
										Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), fewer weight lines than declared !");

										return false;
									}
									std::stringstream ss(line);
									std::string temp; char trash;

									ss >> temp >> temp >> weight.jointIndex >> weight.bias >> trash >> weight.pos[0] >> weight.pos[1] >> weight.pos[2];
								}
							}
						}

						meshes.push_back(mesh);
					}
				}

				/* A blob that merely CONTAINS the "MD5Version" token is dispatched here, and the parser
				 * is tolerant by design: it skips whatever it does not recognise. Without this check it
				 * would walk hostile input to the end, build an EMPTY shape and report SUCCESS — an
				 * empty resource then travels down the pipeline as if it were a model. Cancelling here
				 * also spares the caller the misleading "geometry data is empty !" TBN warnings.
				 * A real MD5 always carries a skeleton and at least one mesh. */
				if ( joints.empty() || meshes.empty() )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), no joint or no mesh was parsed !");

					return false;
				}

				/* ---- Phase 2: Build Skeleton in engine coordinates ---- */
				/* Derive the joint count from the vector actually parsed, NOT from the declared
				 * numJoints header: a file that declares "numJoints N" but omits the "joints {" block
				 * leaves joints empty while numJoints > 0, so indexing joints[i] up to numJoints would
				 * dereference an empty vector (fuzz_mdx null-deref at loadMD5). */
				const auto jointCount = joints.size();

				/* Validate every cross-reference parsed from the (untrusted) MD5 text BEFORE building: joint
				 * parents, per-vertex weight ranges, weight->joint indices and triangle->vertex indices. An
				 * out-of-range reference would index an empty/short vector (fuzz_mdx: null-deref / OOB in
				 * loadMD5). On any inconsistency the load is cancelled. */
				for ( size_t i = 0; i < jointCount; ++i )
				{
					const int parent = joints[i].parent;

					if ( parent != Animation::NoParent && ( parent < 0 || static_cast< size_t >(parent) >= jointCount ) )
					{
						Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), joint parent index out of range !");

						return false;
					}
				}

				for ( const auto & mesh : meshes )
				{
					for ( const auto & weight : mesh.weights )
					{
						if ( weight.jointIndex < 0 || static_cast< size_t >(weight.jointIndex) >= jointCount )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), weight joint index out of range !");

							return false;
						}
					}

					for ( const auto & vert : mesh.verts )
					{
						if ( vert.startWeight < 0 || vert.countWeight < 0 || static_cast< size_t >(vert.startWeight) + static_cast< size_t >(vert.countWeight) > mesh.weights.size() )
						{
							Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), vertex weight range out of bounds !");

							return false;
						}
					}

					for ( const auto & tri : mesh.tris )
					{
						for ( const int index : tri )
						{
							if ( index < 0 || static_cast< size_t >(index) >= mesh.verts.size() )
							{
								Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), triangle vertex index out of range !");

								return false;
							}
						}
					}
				}

				/* Compute world-space transforms for each joint in engine coordinates. */
				std::vector< Math::Matrix< 4, vertex_data_t > > jointWorldTransforms(jointCount);
				std::vector< Math::Matrix< 4, vertex_data_t > > inverseBindMatrices(jointCount);

				for ( size_t i = 0; i < jointCount; ++i )
				{
					const auto pos = md5ToEnginePosition(joints[i].pos);
					const auto rot = md5ToEngineRotation(joints[i].orient);

					/* MD5 joints are in world space (not parent-relative). */
					jointWorldTransforms[i] = Math::composeTRS(
						pos, rot, Math::Vector< 3, vertex_data_t >{1, 1, 1}
					);

					inverseBindMatrices[i] = jointWorldTransforms[i].inverse();
				}

				/* Compute parent-relative local transforms and build Joint structs. */
				std::vector< Animation::Joint< vertex_data_t > > engineJoints(jointCount);

				for ( size_t i = 0; i < jointCount; ++i )
				{
					engineJoints[i].name = joints[i].name;
					engineJoints[i].parentIndex = joints[i].parent;
					engineJoints[i].inverseBindMatrix = inverseBindMatrices[i];

					Math::Matrix< 4, vertex_data_t > localTransform;

					if ( joints[i].parent == Animation::NoParent )
					{
						localTransform = jointWorldTransforms[i];
					}
					else
					{
						localTransform = jointWorldTransforms[static_cast< size_t >(joints[i].parent)].inverse() * jointWorldTransforms[i];
					}

					const auto trs = Math::decomposeTRS(localTransform);
					engineJoints[i].translation = trs.translation;
					engineJoints[i].rotation = trs.rotation;
					engineJoints[i].scale = trs.scale;
				}

				Animation::Skeleton< vertex_data_t > skeleton{std::move(engineJoints)};

				/* ---- Phase 3: Build geometry directly into Shape (2-pass, shared vertices) ----
				 * Pass 1: Create all vertices (one per MD5 vert, shared between triangles).
				 * Pass 2: Create triangles referencing shared vertex indices.
				 * This matches the id Tech 4 approach (Model_md5.cpp). */
				auto & vertices = geometry.vertices();
				auto & triangles = geometry.triangles();

				/* Count totals across all MD5 sub-meshes for reservation. */
				size_t totalVertices = 0;
				size_t totalTriangles = 0;

				for ( const auto & mesh : meshes )
				{
					totalVertices += mesh.verts.size();
					totalTriangles += mesh.tris.size();
				}

				vertices.reserve(totalVertices);
				triangles.reserve(totalTriangles);

				for ( const auto & mesh : meshes )
				{
					/* Track the vertex offset for this sub-mesh within the global vertex array. */
					const auto vertexOffset = static_cast< index_data_t >(vertices.size());

					/* Pass 1: Build all vertices for this sub-mesh. */
					for ( const auto & vert : mesh.verts )
					{
						/* Validated in phase 2: startWeight and countWeight are non-negative and their sum
						 * stays within mesh.weights; every weight's jointIndex is within joints. */
						const auto firstWeight = static_cast< std::size_t >(vert.startWeight);
						const auto weightCount = static_cast< std::size_t >(vert.countWeight);

						/* Calculate bind-pose position in MD5 world space. */
						std::array< float, 3 > finalPos = {0, 0, 0};

						for ( std::size_t w = 0; w < weightCount; ++w )
						{
							const auto & weight = mesh.weights[firstWeight + w];
							const auto & joint = joints[static_cast< std::size_t >(weight.jointIndex)];

							std::array< float, 3 > rotPos;
							rotatePoint(joint.orient, weight.pos, rotPos);

							finalPos[0] += (joint.pos[0] + rotPos[0]) * weight.bias;
							finalPos[1] += (joint.pos[1] + rotPos[1]) * weight.bias;
							finalPos[2] += (joint.pos[2] + rotPos[2]) * weight.bias;
						}

						/* ⚠️ Go through md5ToEnginePosition() — do NOT inline the conversion again.
						 * This site used to carry its own copy of the (y,-z,x) transform, and it is
						 * the one that builds the VISIBLE mesh: when the Y-up flip updated the two
						 * named helpers and missed this duplicate, every other ID format came out
						 * upright while the skinned MD5 alone stayed upside down. */
						ShapeVertex< vertex_data_t > vertex{
							md5ToEnginePosition(finalPos),
							{}
						};

						vertex.setTextureCoordinates(Math::Vector< 2, vertex_data_t >{
							static_cast< vertex_data_t >(vert.uv[0]),
							static_cast< vertex_data_t >(vert.uv[1])
						});

						/* Compute top-4 bone influences sorted by weight (descending); the shape's skinning table
						 * receives them once the vertex is in (Shape::setVertexSkinning()). */
						Math::Vector< 4, int32_t > skinInfluences{-1, -1, -1, -1};
						Math::Vector< 4, vertex_data_t > skinWeights{0, 0, 0, 0};

						if ( weightCount <= 4 )
						{
							const auto slotCount = std::min(weightCount, std::size_t{4});
							Math::Vector< 4, int32_t > boneIndices{-1, -1, -1, -1};
							Math::Vector< 4, vertex_data_t > boneWeights{0, 0, 0, 0};

							for ( std::size_t w = 0; w < slotCount; ++w )
							{
								const auto & weight = mesh.weights[firstWeight + w];
								boneIndices[w] = weight.jointIndex;
								boneWeights[w] = static_cast< vertex_data_t >(weight.bias);
							}

							skinInfluences = boneIndices;
							skinWeights = boneWeights;
						}
						else
						{
							/* More than 4 weights: pick the 4 largest by bias. */
							struct WeightEntry { int jointIndex; float bias; };

							/* NOTE: No stream guard here. 'vert.countWeight' is an ALREADY PARSED, in-memory
							 * count, and the validation phase above has proven that
							 * startWeight + countWeight <= mesh.weights.size() — which is the real invariant
							 * this allocation and the loop below depend on. Testing it against the stream was
							 * both redundant and WRONG: by this point the file is fully read, so tellg() on the
							 * eof-flagged stream returns -1 and exceedsStream() answered "exceeds" for EVERY
							 * mesh reaching this branch. It rejected every MD5 model having a vertex with more
							 * than 4 weights (cyberdemon.md5mesh). exceedsStream() is a pre-READ sanity bound —
							 * only valid where a count is about to drive a read, as in the parsing phase. */
							std::vector< WeightEntry > allWeights(weightCount);

							for ( std::size_t w = 0; w < weightCount; ++w )
							{
								const auto & weight = mesh.weights[firstWeight + w];
								allWeights[w] = {weight.jointIndex, weight.bias};
							}

							/* NOTE: Of two weights as strong, the lower joint first (owner decision 2026-12-20): a total
							 * order, so equal biases (hand-authored meshes have them) keep the same four joints with every
							 * standard library. Two entries equal on both are the same influence. */
							std::partial_sort(allWeights.begin(), allWeights.begin() + 4, allWeights.end(),
								[] (const WeightEntry & a, const WeightEntry & b) {
									if ( a.bias > b.bias )
									{
										return true;
									}

									if ( b.bias > a.bias )
									{
										return false;
									}

									return a.jointIndex < b.jointIndex;
								});

							float totalBias = 0;

							for ( std::size_t w = 0; w < 4; ++w )
							{
								totalBias += allWeights[w].bias;
							}

							if ( totalBias > 0 )
							{
								skinInfluences = {allWeights[0].jointIndex, allWeights[1].jointIndex, allWeights[2].jointIndex, allWeights[3].jointIndex};
								skinWeights = {
									static_cast< vertex_data_t >(allWeights[0].bias / totalBias),
									static_cast< vertex_data_t >(allWeights[1].bias / totalBias),
									static_cast< vertex_data_t >(allWeights[2].bias / totalBias),
									static_cast< vertex_data_t >(allWeights[3].bias / totalBias)
								};
							}
						}

						vertices.emplace_back(vertex);
						geometry.setVertexSkinning(static_cast< index_data_t >(vertices.size() - 1), skinInfluences, skinWeights);
					}

					/* Pass 2: Build triangles referencing the shared vertices.
					 * ⚠️ Reverse the winding (2,1,0): ID Tech's triangle order is opposite to the
					 * engine's front-face convention. A FORMAT convention, independent of the
					 * coordinate transform — it survives the Y-up flip untouched. */
					for ( const auto & tri : mesh.tris )
					{
						ShapeTriangle< vertex_data_t > triangle{};

						triangle.setVertexIndex(0, vertexOffset + static_cast< index_data_t >(tri[2]));
						triangle.setVertexIndex(1, vertexOffset + static_cast< index_data_t >(tri[1]));
						triangle.setVertexIndex(2, vertexOffset + static_cast< index_data_t >(tri[0]));

						triangles.emplace_back(triangle);
					}
				}

				/* Signal that texture coordinates are available (set directly on vertices,
				 * not via saveVertex which auto-declares them). */
				geometry.declareTextureCoordinatesAvailable();

				/* Compute the full TBN space (normal + tangent + binormal)
				 * from shared triangle geometry + UVs. Smooth normals via vertex sharing. */
				geometry.computeTriangleTBNSpace();
				geometry.computeVertexTBNSpace();

				/* ⚠️ NO normal negation here. The MD5 -> engine conversion used to be (y,-z,x), a
				 * REFLECTION (determinant -1), which inverted the cross product behind
				 * computeVertexTBNSpace() and had to be undone by flipping every normal. It is now
				 * (y,z,x), a rotation (determinant +1), so the cross product comes out right and
				 * negating would light the whole model from the inside. This block and the
				 * determinant of md5ToEnginePosition() move together, always. */

				geometry.updateProperties();

				/* ---- Phase 5: Build Skin and attach to Shape ---- */
				/* MD5 uses direct joint indexing (skin-local == skeleton-global). */
				/* NOTE: Same story as the weight branch above — no stream guard here. 'jointCount' is
				 * joints.size(), a vector ALREADY allocated (and already guarded against the stream, at
				 * parse time, where that test is meaningful). Re-testing it here, with the file fully
				 * consumed, made tellg() return -1 and rejected EVERY MD5 file carrying a skeleton. */
				std::vector< int32_t > skinJointIndices(jointCount);
				for ( size_t i = 0; i < jointCount; ++i )
				{
					skinJointIndices[i] = static_cast< int32_t >(i);
				}

				Animation::Skin< vertex_data_t > skin{std::move(skinJointIndices), std::move(inverseBindMatrices)};

				/* Post-condition: meshes may have parsed and still have yielded no triangle (empty or
				 * malformed blocks). Reporting success on an empty shape is a FALSE success — fail. */
				if ( geometry.empty() )
				{
					Logging::error("VertexFactory::FileFormatMDx", "loadMD5(), the resulting geometry has no triangle !");

					return false;
				}

				result.skeleton = std::move(skeleton);
				result.skin = std::move(skin);

				return true;
			}

	};
}
