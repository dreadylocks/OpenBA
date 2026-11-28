// src/platform/common/update_names.cpp -- NOT RETAIL. Names platform_update.h's twins share
// (update_names.h).
#include "platform/common/update_names.h"

namespace Platform {
namespace Update {

std::string InPlaceStagingName(const std::string& programFileName) {
    std::string stem = programFileName;
    const size_t dot = stem.find_last_of('.');
    if (dot != std::string::npos && dot > 0) stem.resize(dot);
    if (stem.empty()) stem = "OpenBA";
    return stem + "-update";
}

}  // namespace Update
}  // namespace Platform
