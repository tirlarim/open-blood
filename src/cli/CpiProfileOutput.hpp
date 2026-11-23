#pragma once

#include <string>

namespace ob {

struct SavedCpiProfile;

[[nodiscard]] std::string formatSavedCpiProfile(const SavedCpiProfile& profile, bool showRaw);

}  // namespace ob
