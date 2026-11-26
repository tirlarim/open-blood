export module ob.cli:CpiProfileOutput;

import std;
import foundation;
import ob;

export namespace ob {

[[nodiscard]] std::string formatRawCpiProfile(const SavedCpiProfile& profile);
[[nodiscard]] std::string formatCpiProfileStatus(const CpiProfileStatus& status);

}  // namespace ob
