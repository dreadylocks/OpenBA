#pragma once
// ============================================================================
// tests/unit/package_file_fake.h -- a file of a test's own behind the FileSystem fake
// ============================================================================
// package_file_read_test.cpp defines the host build's IO::FileSystem::OpenFile / ReadFile /
// CloseFile as a fake over one in-memory file (the real filesystem_openfile.cpp does not link:
// one binary holds one definition). This fork's package_header_test.cpp reads real .pkm files,
// some larger than 1 GiB, through the same fake: while Current() is set, OpenFile reports its
// size and ReadFile reads through it at the stream's cursor; null (the default) is the fake's
// own in-memory file.
// ============================================================================
#include <cstdint>

namespace PackageFileFake {

struct Source {
    int32_t size = 0;                                              // the file's length, as FileInfo::size
    bool (*read)(void* ctx, int32_t at, int32_t n, void* dst) = nullptr;   // false: a short read
    void* ctx = nullptr;
};

// The source the fake reads, or null for its in-memory file. Defined in package_file_read_test.cpp.
Source*& Current();

}  // namespace PackageFileFake
