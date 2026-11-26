#pragma once

#include <string>

namespace ob {

struct SavedCpiProfile;
struct CpiProfileStatus;

[[nodiscard]] std::string formatRawCpiProfile(const SavedCpiProfile& profile);
[[nodiscard]] std::string formatCpiProfileStatus(const CpiProfileStatus& status);

}  // namespace ob
