/*
 * src/Testing/test_ZipArchive.cpp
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
 */

/* Project configuration. */
#include "emeraude_platform.hpp"

/* Third-party inclusions. */
#include <gtest/gtest.h>

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <ranges>
#include <string>
#include <system_error>
#include <vector>

/* Third-party inclusions. */
#include <zconf.h>
#include <zlib.h>

/* Local inclusions. */
#include "DiagnosticsCapture.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"
#include "TemporaryPath.hpp"
#include "IO/ZipReader.hpp"
#include "IO/ZipWriter.hpp"

/* Ave robustus! (A.4 — RAII): ZipReader/ZipWriter own their libzip handle through a
 * std::unique_ptr<zip_t, decltype(&zip_close)>. These tests exercise a full write→read
 * round-trip and, critically, the abandon-without-close path: under ASan/UBSan the
 * destructor-driven release proves the owning handle never leaks. */

using namespace EmEn::Base::IO;

namespace
{
	std::filesystem::path
	freshTempDir (const char * leaf) noexcept
	{
		std::error_code errorCode;
		auto dir = EmEn::Base::Testing::uniqueTemporaryPath(leaf);
		std::filesystem::remove_all(dir, errorCode);
		std::filesystem::create_directories(dir, errorCode);

		return dir;
	}

	/**
	 * @brief Removes a test directory and CHECKS it is gone. Windows cannot delete a file a handle still holds: a
	 * ZipReader alive at that point left its directory in %TEMP% silently (Windows peer, 2026-10-08). Every reader is
	 * scoped so it is destroyed first.
	 */
	void
	expectTempDirRemoved (const std::filesystem::path & dir)
	{
		std::error_code errorCode;

		std::filesystem::remove_all(dir, errorCode);

		EXPECT_FALSE(errorCode) << "cannot remove " << EmEn::Base::IO::toU8String(dir) << ": " << errorCode.message();
		EXPECT_FALSE(std::filesystem::exists(dir, errorCode)) << EmEn::Base::IO::toU8String(dir) << " is still there";
	}

	void
	writeFile (const std::filesystem::path & path, const std::string & payload) noexcept
	{
		std::ofstream out{path, std::ios::binary | std::ios::trunc};
		out.write(payload.data(), static_cast< std::streamsize >(payload.size()));
	}
}

TEST(ZipArchive, roundTripWriteThenRead)
{
	const auto dir = freshTempDir("emeraude_zip_roundtrip");
	const auto source = dir / "hello.txt";
	const std::string payload = "Ave robustus! Zip round-trip payload.";

	writeFile(source, payload);

	const auto archive = dir / "archive.zip";

	{
		ZipWriter writer{archive};
		ASSERT_TRUE(writer.addFilepathToSources(source, "hello.txt"));
		ASSERT_TRUE(writer.create());
	}

	ASSERT_TRUE(std::filesystem::exists(archive));
	EXPECT_TRUE(ZipReader::isArchiveFile(archive));

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());
		ASSERT_EQ(reader.entries().size(), 1U);
		EXPECT_EQ(reader.entries().front(), "hello.txt");

		std::vector< char > buffer;
		ASSERT_TRUE(reader.extract("hello.txt", buffer));
		EXPECT_EQ(std::string(buffer.begin(), buffer.end()), payload);
	}

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, addDirectoryToSourcesCreatesArchive)
{
	const auto dir = freshTempDir("emeraude_zip_directory");

	/* A small directory tree to zip, with a nested sub-directory to exercise the
	 * recursive walk and the relative-path entry naming. */
	const auto sourceRoot = dir / "to_zip";
	std::error_code errorCode;
	std::filesystem::create_directories(sourceRoot / "nested", errorCode);

	const std::string rootPayload = "Root file payload.";
	const std::string nestedPayload = "Nested file payload.";

	writeFile(sourceRoot / "root.txt", rootPayload);
	writeFile(sourceRoot / "nested" / "deep.txt", nestedPayload);

	const auto archive = dir / "archive.zip";

	{
		ZipWriter writer{archive};
		ASSERT_TRUE(writer.addDirectoryToSources(sourceRoot));
		ASSERT_TRUE(writer.create());
	}

	/* Primary goal: the archive file must have been created on disk. */
	ASSERT_TRUE(std::filesystem::exists(archive));
	EXPECT_GT(std::filesystem::file_size(archive, errorCode), 0U);
	EXPECT_TRUE(ZipReader::isArchiveFile(archive));

	/* Entries are named relative to the directory, with generic '/' separators,
	 * and the nested file keeps its sub-path. */
	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());

		const auto & entries = reader.entries();
		ASSERT_EQ(entries.size(), 2U);
		EXPECT_NE(std::ranges::find(entries, "root.txt"), entries.end());
		EXPECT_NE(std::ranges::find(entries, "nested/deep.txt"), entries.end());

		std::vector< char > buffer;
		ASSERT_TRUE(reader.extract("root.txt", buffer));
		EXPECT_EQ(std::string(buffer.begin(), buffer.end()), rootPayload);

		ASSERT_TRUE(reader.extract("nested/deep.txt", buffer));
		EXPECT_EQ(std::string(buffer.begin(), buffer.end()), nestedPayload);
	}

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, readerDestructorReleasesHandleWithoutExplicitClose)
{
	const auto dir = freshTempDir("emeraude_zip_dtor");
	const auto source = dir / "data.bin";

	writeFile(source, "payload-bytes");

	const auto archive = dir / "archive.zip";

	{
		ZipWriter writer{archive};
		ASSERT_TRUE(writer.addFilepathToSources(source, "data.bin"));
		ASSERT_TRUE(writer.create());
	}

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());
		EXPECT_TRUE(reader.isOpen());
		/* No reader.close() — the unique_ptr deleter must release the handle at scope exit.
		 * Leak-checked under ASan. */
	}

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, writerAbandonedAfterAddDoesNotLeak)
{
	const auto dir = freshTempDir("emeraude_zip_writer_dtor");
	const auto source = dir / "entry.txt";

	writeFile(source, "entry-content");

	{
		ZipWriter writer{dir / "never-created.zip"};
		ASSERT_TRUE(writer.addFilepathToSources(source, "entry.txt"));
		/* Intentionally never call create(): the writer never opens a handle here, but the
		 * destructor path must stay clean (no dangling owning pointer). */
	}

	expectTempDirRemoved(dir);
}
TEST(ZipArchive, sourcesRefuseTheWrongKindOfPath)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	const auto dir = freshTempDir("emeraude_zip_kinds");
	writeFile(dir / "file.txt", "payload");

	{
		ZipWriter writer{dir / "archive.zip"};

		/* A directory is not a file, a file is not a directory ("&&" used to accept both), a missing path is neither. */
		EXPECT_FALSE(writer.addFilepathToSources(dir, "dir"));
		EXPECT_FALSE(writer.addDirectoryToSources(dir / "file.txt"));
		EXPECT_FALSE(writer.addFilepathToSources(dir / "missing.txt", "missing.txt"));
		EXPECT_FALSE(writer.addDirectoryToSources(dir / "missing"));
		EXPECT_TRUE(writer.addFilepathToSources(dir / "file.txt", "file.txt"));
	}

	expectTempDirRemoved(dir);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "IO::ZipWriter"), 4U);
	EXPECT_EQ(captured.countWithoutDebug(), 4U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(ZipArchive, extractionRefusesEntriesThatLeaveTheDestination)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	const auto dir = freshTempDir("emeraude_zip_slip");
	writeFile(dir / "payload.txt", "evil");

	const auto archive = dir / "slip.zip";

	{
		/* "Zip Slip": entry names written by whoever built the archive. */
		ZipWriter writer{archive};
		ASSERT_TRUE(writer.addFilepathToSources(dir / "payload.txt", "../escaped.txt"));
		ASSERT_TRUE(writer.create());
	}

	const auto destination = dir / "out";

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());
		ASSERT_EQ(reader.entries().size(), 1U);

		EXPECT_FALSE(reader.extract("../escaped.txt", destination));
		EXPECT_FALSE(reader.extractAll(destination));
	}

	std::error_code errorCode;
	EXPECT_FALSE(std::filesystem::exists(dir / "escaped.txt", errorCode));

	expectTempDirRemoved(dir);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "IO::ZipReader"), 2U);
	EXPECT_EQ(captured.countWithoutDebug(), 2U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

/* The coverage pass (2026-10-17): archives built byte by byte, for the cases a ZipWriter never produces — an empty entry
 * and a directory entry, an unknown compression method, an encrypted entry, corrupted data, a declared size the payload
 * cannot back. */
namespace
{
	/* One stored entry of a hand-built archive; the overrides forge what a ZipWriter never writes. */
	struct ZipEntrySpec
	{
		std::string name;
		std::string data;
		uint16_t method{0};
		uint16_t flags{0};
		bool corruptCRC{false};
		uint64_t declaredSize{0}; /* 0 = the data size; otherwise written in a Zip64 extra field of the central directory. */
	};

	void
	putU16 (std::string & out, uint32_t value)
	{
		out.push_back(static_cast< char >(value & 0xFFU));
		out.push_back(static_cast< char >((value >> 8U) & 0xFFU));
	}

	void
	putU32 (std::string & out, uint32_t value)
	{
		putU16(out, value & 0xFFFFU);
		putU16(out, value >> 16U);
	}

	void
	putU64 (std::string & out, uint64_t value)
	{
		putU32(out, static_cast< uint32_t >(value & 0xFFFFFFFFU));
		putU32(out, static_cast< uint32_t >(value >> 32U));
	}

	/* A ZIP archive (local headers, data, central directory, end record) written to a file. */
	void
	writeZip (const std::filesystem::path & path, const std::vector< ZipEntrySpec > & entries)
	{
		std::string archive;
		std::string central;

		for ( const auto & entry : entries )
		{
			const std::vector< Bytef > bytes(entry.data.cbegin(), entry.data.cend());
			auto crc = static_cast< uint32_t >(::crc32(0, bytes.data(), static_cast< uInt >(bytes.size())));

			if ( entry.corruptCRC )
			{
				crc ^= 0xFFFFFFFFU;
			}

			const auto size = static_cast< uint32_t >(entry.data.size());
			const auto offset = static_cast< uint32_t >(archive.size());

			putU32(archive, 0x04034B50U);
			putU16(archive, 20);
			putU16(archive, entry.flags);
			putU16(archive, entry.method);
			putU16(archive, 0);
			putU16(archive, 0x21);
			putU32(archive, crc);
			putU32(archive, size);
			putU32(archive, size);
			putU16(archive, static_cast< uint32_t >(entry.name.size()));
			putU16(archive, 0);
			archive += entry.name;
			archive += entry.data;

			const bool zip64 = entry.declaredSize != 0;

			putU32(central, 0x02014B50U);
			putU16(central, zip64 ? 45 : 20);
			putU16(central, zip64 ? 45 : 20);
			putU16(central, entry.flags);
			putU16(central, entry.method);
			putU16(central, 0);
			putU16(central, 0x21);
			putU32(central, crc);
			putU32(central, size);
			putU32(central, zip64 ? 0xFFFFFFFFU : size);
			putU16(central, static_cast< uint32_t >(entry.name.size()));
			putU16(central, zip64 ? 12 : 0);
			putU16(central, 0);
			putU16(central, 0);
			putU16(central, 0);
			putU32(central, entry.name.ends_with('/') ? 0x10U : 0U);
			putU32(central, offset);
			central += entry.name;

			if ( zip64 )
			{
				putU16(central, 0x0001);
				putU16(central, 8);
				putU64(central, entry.declaredSize);
			}
		}

		const auto centralOffset = static_cast< uint32_t >(archive.size());

		archive += central;
		putU32(archive, 0x06054B50U);
		putU16(archive, 0);
		putU16(archive, 0);
		putU16(archive, static_cast< uint32_t >(entries.size()));
		putU16(archive, static_cast< uint32_t >(entries.size()));
		putU32(archive, static_cast< uint32_t >(central.size()));
		putU32(archive, centralOffset);
		putU16(archive, 0);

		writeFile(path, archive);
	}
}

TEST(ZipArchive, emptyEntriesAndDirectoryEntriesExtract)
{
	const auto dir = freshTempDir("emeraude_zip_empty");
	const auto archive = dir / "empty.zip";

	writeZip(archive, {{.name = "empty.txt", .data = ""}, {.name = "folder/", .data = ""}, {.name = "folder/a.txt", .data = "abc"}});

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());
		ASSERT_EQ(reader.entries().size(), 3U);

		std::vector< char > buffer{'x'};
		EXPECT_TRUE(reader.extract("empty.txt", buffer));
		EXPECT_TRUE(buffer.empty());

		const auto destination = dir / "out";
		EXPECT_TRUE(reader.extractAll(destination));

		std::error_code errorCode;
		EXPECT_TRUE(std::filesystem::is_directory(destination / "folder", errorCode));
		EXPECT_EQ(std::filesystem::file_size(destination / "empty.txt", errorCode), 0U);
		EXPECT_EQ(std::filesystem::file_size(destination / "folder" / "a.txt", errorCode), 3U);
	}

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, entriesThatCannotBeReadAreRefused)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	const auto dir = freshTempDir("emeraude_zip_unreadable");
	const auto archive = dir / "unreadable.zip";

	writeZip(archive, {
		{.name = "unknown-method.bin", .data = "payload", .method = 17},
		{.name = "encrypted.bin", .data = "payload", .flags = 1},
		{.name = "corrupted.bin", .data = "payload", .corruptCRC = true},
		{.name = "good.txt", .data = "fine"}
	});

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());

		std::vector< char > buffer;
		EXPECT_FALSE(reader.extract("unknown-method.bin", buffer));
		EXPECT_FALSE(reader.extract("encrypted.bin", buffer));
		EXPECT_FALSE(reader.extract("corrupted.bin", buffer));

		/* A failed extraction leaves no file behind. */
		EXPECT_FALSE(reader.extract("corrupted.bin", dir / "out"));
		std::error_code errorCode;
		EXPECT_FALSE(std::filesystem::exists(dir / "out" / "corrupted.bin", errorCode));

		ASSERT_TRUE(reader.extract("good.txt", buffer));
		EXPECT_EQ(std::string(buffer.begin(), buffer.end()), "fine");
	}

	expectTempDirRemoved(dir);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "IO::ZipReader"), 5U);
	EXPECT_EQ(captured.countWithoutDebug(), 5U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(ZipArchive, declaredSizeThePayloadCannotBackIsRefused)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	/* The central directory declares 1 TiB for 7 stored bytes: the buffer used to be resized to the declared size
	 * (std::bad_alloc -> abort under -fno-exceptions). */
	const auto dir = freshTempDir("emeraude_zip_declared_size");
	const auto archive = dir / "bomb.zip";

	writeZip(archive, {{.name = "bomb.bin", .data = "payload", .declaredSize = uint64_t{1} << 40U}});

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());

		std::vector< char > buffer;
		EXPECT_FALSE(reader.extract("bomb.bin", buffer));
	}

	expectTempDirRemoved(dir);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "IO::ZipReader"), 1U);
	EXPECT_EQ(captured.countWithoutDebug(), 1U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(ZipArchive, reopeningListsEachEntryOnceAndAnEmptyArchiveOpens)
{
	/* A second open() read the entry list again on top of itself; a valid empty archive answered false while staying
	 * open (owner decision: it opens). */
	const auto dir = freshTempDir("emeraude_zip_reopen");
	const auto archive = dir / "one.zip";
	const auto empty = dir / "empty.zip";

	writeZip(archive, {{.name = "a.txt", .data = "hello"}});
	writeZip(empty, {});

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());
		ASSERT_TRUE(reader.open());
		EXPECT_EQ(reader.entries().size(), 1U);

		ZipReader emptyReader{empty};
		EXPECT_TRUE(ZipReader::isArchiveFile(empty));
		EXPECT_TRUE(emptyReader.open());
		EXPECT_TRUE(emptyReader.isOpen());
		EXPECT_TRUE(emptyReader.entries().empty());
		EXPECT_TRUE(emptyReader.extractAll(dir / "out", false));
	}

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, aFailedCreationLeavesNoArchiveAndNamesAreUnique)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	/* zip_close() — the deleter — WROTE the archive: a source that vanished left a partial archive while create()
	 * answered false, and a commit that failed answered true. Two sources under one entry name kept the last one
	 * silently (owner decision: refused). */
	const auto dir = freshTempDir("emeraude_zip_failed_creation");

	writeFile(dir / "a.txt", "first");
	writeFile(dir / "b.txt", "second");
	writeFile(dir / "gone.txt", "vanishes");

	{
		ZipWriter writer{dir / "partial.zip"};
		ASSERT_TRUE(writer.addFilepathToSources(dir / "a.txt", "a.txt"));
		ASSERT_TRUE(writer.addFilepathToSources(dir / "gone.txt", "gone.txt"));

		std::error_code errorCode;
		std::filesystem::remove(dir / "gone.txt", errorCode);

		EXPECT_FALSE(writer.create());
		EXPECT_FALSE(std::filesystem::exists(dir / "partial.zip", errorCode));
	}

	{
		/* The commit cannot create its file: a directory that does not exist. */
		ZipWriter writer{dir / "missing" / "out.zip"};
		ASSERT_TRUE(writer.addFilepathToSources(dir / "a.txt", "a.txt"));

		std::error_code errorCode;
		EXPECT_FALSE(writer.create());
		EXPECT_FALSE(std::filesystem::exists(dir / "missing" / "out.zip", errorCode));
	}

	{
		ZipWriter writer{dir / "unique.zip"};
		ASSERT_TRUE(writer.addFilepathToSources(dir / "a.txt", "same.txt"));
		EXPECT_FALSE(writer.addFilepathToSources(dir / "b.txt", "same.txt"));
		ASSERT_TRUE(writer.create());

		ZipReader reader{dir / "unique.zip"};
		ASSERT_TRUE(reader.open());
		ASSERT_EQ(reader.entries().size(), 1U);

		std::vector< char > buffer;
		ASSERT_TRUE(reader.extract("same.txt", buffer));
		EXPECT_EQ(std::string(buffer.begin(), buffer.end()), "first");
	}

	expectTempDirRemoved(dir);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	/* NOTE: The archive in a missing directory: POSIX zip_open(ZIP_CREATE) succeeds and only the commit fails (one
	 * message); the Windows source (zip_source_win32w_create) refuses at once and create() reports it too (two). The
	 * Windows count was observed by Windows-PA (2026-11-09), the reason read in the code. */
	constexpr auto ExpectedErrors{IS_WINDOWS ? 4U : 3U};
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "IO::ZipWriter"), ExpectedErrors);
	EXPECT_EQ(captured.countWithoutDebug(), ExpectedErrors);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

TEST(ZipArchive, aNonASCIIPathAndEntryNameRoundTrip)
{
	/* The wide-char branches (zip_source_win32w for the sources, zip_source_win32w_create for the archive) are only
	 * exercised by a name outside the ANSI code page (Windows peer, 2026-10-18). */
	const auto dir = freshTempDir("emeraude_zip_\xCE\xA9_\xE6\x97\xA5");
	const auto source = dir / EmEn::Base::IO::u8path("donn\xC3\xA9" "es-\xCE\xA9.txt");
	const auto archive = dir / EmEn::Base::IO::u8path("archive-\xE6\x97\xA5.zip");
	const std::string entryName{"dossier-\xCE\xA9/fichier-\xE6\x97\xA5.txt"};

	writeFile(source, "contenu");

	{
		ZipWriter writer{archive};
		ASSERT_TRUE(writer.addFilepathToSources(source, entryName));
		ASSERT_TRUE(writer.create());
	}

	{
		ZipReader reader{archive};
		ASSERT_TRUE(reader.open());
		ASSERT_EQ(reader.entries().size(), 1U);
		EXPECT_EQ(reader.entries().front(), entryName);

		std::vector< char > buffer;
		ASSERT_TRUE(reader.extract(entryName, buffer));
		EXPECT_EQ(std::string(buffer.begin(), buffer.end()), "contenu");

		ASSERT_TRUE(reader.extractAll(dir / EmEn::Base::IO::u8path("sortie-\xCE\xA9"), false));
		EXPECT_TRUE(EmEn::Base::IO::fileExists(dir / EmEn::Base::IO::u8path("sortie-\xCE\xA9") / EmEn::Base::IO::u8path(entryName)));
	}

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, extractionRefusalsLeaveTheDestinationAlone)
{
	EmEn::Base::Testing::DiagnosticsCapture diagnosticsCapture;

	/* The coverage pass (2026-10-18): the extraction refusals an archive or a destination can trigger. */
	const auto dir = freshTempDir("emeraude_zip_extraction_refusals");

	writeZip(dir / "two.zip", {{.name = "a.txt", .data = "first"}, {.name = "sub/b.txt", .data = "second"}});

	{
		const ZipReader closed{dir / "two.zip"};
		std::vector< char > buffer;
		EXPECT_FALSE(closed.extract("a.txt", buffer));

		ZipReader reader{dir / "two.zip"};
		ASSERT_TRUE(reader.open());

		/* An entry that is not in the archive. */
		EXPECT_FALSE(reader.extract("missing.txt", buffer));
		EXPECT_FALSE(reader.extract("missing.txt", dir / "out", false));

		/* A destination that is a FILE. */
		writeFile(dir / "occupied", "a file");
		EXPECT_FALSE(reader.extractAll(dir / "occupied", false));

		/* A FILE where the entry's directory should be. */
		std::error_code errorCode;
		std::filesystem::create_directories(dir / "blocked", errorCode);
		writeFile(dir / "blocked" / "sub", "a file");
		EXPECT_FALSE(reader.extract("sub/b.txt", dir / "blocked", false));

		/* An existing file is kept without overwrite, replaced with it. */
		std::filesystem::create_directories(dir / "kept", errorCode);
		writeFile(dir / "kept" / "a.txt", "older");
		EXPECT_FALSE(reader.extract("a.txt", dir / "kept", false));

		std::string content;
		ASSERT_TRUE(EmEn::Base::IO::fileGetContents(dir / "kept" / "a.txt", content));
		EXPECT_EQ(content, "older");

		EXPECT_TRUE(reader.extract("a.txt", dir / "kept", true));
		ASSERT_TRUE(EmEn::Base::IO::fileGetContents(dir / "kept" / "a.txt", content));
		EXPECT_EQ(content, "first");
	}

	expectTempDirRemoved(dir);

	/* What the body logs (the suite's guard fails a test on any uncaptured diagnostic, 2026-11-09). */
	const auto captured = diagnosticsCapture.snapshot();
	EXPECT_EQ(captured.count(EmEn::Base::Severity::Error, "IO::ZipReader"), 5U);
	EXPECT_EQ(captured.countWithoutDebug(), 5U);
	EXPECT_TRUE(captured.standardError.empty()) << captured.standardError;
}

namespace
{
	/** A compressible payload whose deflate size differs between levels: words drawn by a fixed LCG. */
	std::string
	wordsPayload (std::size_t length) noexcept
	{
		static constexpr std::array< const char *, 12 > Words{"layer", "resin", "exposure", "lift", "support", "raft", "pixel", "mask", "cure", "peel", "speed", "height"};

		std::string payload;
		payload.reserve(length + 16);

		uint32_t state = 12345U;

		while ( payload.size() < length )
		{
			state = (state * 1664525U) + 1013904223U;
			payload += Words.at((state >> 16U) % Words.size());
			payload += ((state >> 8U) % 7U) == 0U ? '\n' : ' ';
			payload += std::to_string((state >> 20U) % 1000U);
		}

		return payload;
	}

	/** The raw deflate size of a payload with libzip's stream parameters (zip_algorithm_deflate.c: -MAX_WBITS,
	 * MAX_MEM_LEVEL, Z_DEFAULT_STRATEGY), at a given level. 0 when zlib refuses. */
	uLong
	rawDeflateSize (const std::string & payload, int level) noexcept
	{
		z_stream stream{};

		if ( deflateInit2(&stream, level, Z_DEFLATED, -MAX_WBITS, MAX_MEM_LEVEL, Z_DEFAULT_STRATEGY) != Z_OK )
		{
			return 0;
		}

		std::vector< Bytef > input(payload.begin(), payload.end());
		std::vector< Bytef > output(deflateBound(&stream, static_cast< uLong >(input.size())));

		stream.next_in = input.data();
		stream.avail_in = static_cast< uInt >(input.size());
		stream.next_out = output.data();
		stream.avail_out = static_cast< uInt >(output.size());

		const auto result = deflate(&stream, Z_FINISH);
		const auto size = stream.total_out;

		deflateEnd(&stream);

		return result == Z_STREAM_END ? size : 0;
	}

	/** How libzip stored one entry of an archive. */
	struct EntryCompression
	{
		zip_uint64_t compressedSize{0};
		zip_uint16_t method{0};
		bool found{false};
	};

	EntryCompression
	readEntryCompression (const std::filesystem::path & archivePath, const char * entryName) noexcept
	{
		int errorCode = 0;
		const std::unique_ptr< zip_t, decltype(&zip_discard) > archive{zip_open(EmEn::Base::IO::toU8String(archivePath).c_str(), ZIP_RDONLY, &errorCode), &zip_discard};

		if ( archive == nullptr )
		{
			return {};
		}

		zip_stat_t stat;
		zip_stat_init(&stat);

		if ( zip_stat(archive.get(), entryName, 0, &stat) != 0 )
		{
			return {};
		}

		return {.compressedSize = stat.comp_size, .method = stat.comp_method, .found = true};
	}

	/** Writes a payload under `count` names and adds each as a source. False when one is refused. */
	bool
	addPayloadCopies (ZipWriter & writer, const std::filesystem::path & dir, const std::string & payload, int count) noexcept
	{
		for ( int file = 0; file < count; ++file )
		{
			const auto name = "layer" + std::to_string(file) + ".txt";

			writeFile(dir / name, payload);

			if ( !writer.addFilepathToSources(dir / name, name) )
			{
				return false;
			}
		}

		return true;
	}

	/** Counts the ratios outside [0, 1] and the ones that go backwards. */
	std::size_t
	countRatioDefects (const std::vector< float > & ratios) noexcept
	{
		std::size_t defects = 0;
		float previous = 0.0F;

		for ( const auto ratio : ratios )
		{
			if ( ratio < 0.0F || ratio > 1.0F || ratio < previous )
			{
				++defects;
			}

			previous = ratio;
		}

		return defects;
	}
}

TEST(ZipArchive, entriesAreDeflatedAtTheWriterLevel)
{
	/* Before 2026-11-30 the entries kept libzip's default level, the best compression (9): zipping a downstream
	 * application's 2240 layer images took 30.9 s against 4.2 s at 6, for 43 MB against 44 MB. Its watchdog gave up
	 * after 60 s of a silent zip and the user had no file. The compressed size of an entry is the raw deflate size at
	 * the writer level: it was the size at 9. */
	const auto dir = freshTempDir("emeraude_zip_level");
	const auto payload = wordsPayload(std::size_t{512} * 1024U);

	writeFile(dir / "layer.txt", payload);

	const auto atWriterLevel = rawDeflateSize(payload, static_cast< int >(ZipWriter::DeflateLevel));
	const auto atBest = rawDeflateSize(payload, Z_BEST_COMPRESSION);

	ASSERT_NE(atWriterLevel, 0U);
	ASSERT_NE(atWriterLevel, atBest) << "the payload must tell the two levels apart";

	{
		ZipWriter writer{dir / "level.zip"};
		ASSERT_TRUE(writer.addFilepathToSources(dir / "layer.txt", "layer.txt"));
		ASSERT_TRUE(writer.create());
	}

	const auto entry = readEntryCompression(dir / "level.zip", "layer.txt");

	ASSERT_TRUE(entry.found);
	EXPECT_EQ(entry.method, ZIP_CM_DEFLATE);
	EXPECT_EQ(entry.compressedSize, static_cast< zip_uint64_t >(atWriterLevel)) << "best compression gives " << atBest;

	expectTempDirRemoved(dir);
}

TEST(ZipArchive, creationReportsItsProgress)
{
	/* The whole write happens in the final commit, one call: a caller that shows it is alive (a downstream
	 * application's slicing watchdog) follows the ratio libzip reports from inside it. */
	const auto dir = freshTempDir("emeraude_zip_progress");

	std::vector< float > ratios;

	{
		ZipWriter writer{dir / "progress.zip"};
		ASSERT_TRUE(addPayloadCopies(writer, dir, wordsPayload(std::size_t{256} * 1024U), 12));
		ASSERT_TRUE(writer.create([&ratios] (float ratio) {
			ratios.push_back(ratio);
		}));
	}

	ASSERT_GE(ratios.size(), 3U) << "a start, at least one step, an end";
	EXPECT_EQ(countRatioDefects(ratios), 0U);
	EXPECT_FLOAT_EQ(ratios.back(), 1.0F);
	EXPECT_TRUE(std::ranges::any_of(ratios, [] (float ratio) { return ratio > 0.0F && ratio < 1.0F; }));

	expectTempDirRemoved(dir);
}
