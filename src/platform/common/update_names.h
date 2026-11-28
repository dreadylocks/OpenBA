#pragma once
// ============================================================================
// src/platform/common/update_names.h -- NOT RETAIL. Names platform_update.h's twins share
// ============================================================================
// Pure: no OS header (tests/unit/auto_update_test.cpp). ext.auto_update (docs/fork/AUTO_UPDATE.md §6).
// ============================================================================

#include <string>

namespace Platform {
namespace Update {

// InPlace: the staging folder's name beside a program file, one per program so that two copies in
// one folder (OpenBA.exe and a renamed OpenBA-towns.exe, each its own version) never share their
// update state: the file name without its last extension, then "-update".
//   "OpenBA.exe" -> "OpenBA-update"   "OpenBA-towns.exe" -> "OpenBA-towns-update"   "OpenBA" -> "OpenBA-update"
// An empty name gives "OpenBA-update".
std::string InPlaceStagingName(const std::string& programFileName);

}  // namespace Update
}  // namespace Platform
