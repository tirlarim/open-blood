#pragma once

#include <string>

namespace ob {

struct SavedCpiProfile;
struct CpiProfileStatus;

[[nodiscard]] std::string formatSavedCpiProfile(const SavedCpiProfile& profile, bool showRaw);
[[nodiscard]] std::string formatCpiProfileStatus(const CpiProfileStatus& status);

}  // namespace ob
