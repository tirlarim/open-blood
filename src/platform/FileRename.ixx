export module ob:platform.FileRename;

import std;
import foundation;

export namespace ob {

// Atomically renames `from` to `to` unless `to` already exists.
[[nodiscard]] std::error_code renameNoReplace(const fs::path& from, const fs::path& to);

}  // namespace ob
