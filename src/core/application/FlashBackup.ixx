export module ob:core.application.FlashBackup;

import std;
import foundation;

export namespace ob {

// Reads and verifies the raw flash image. A true cancellation result stops the read.
[[nodiscard]] std::vector<std::byte> readFlashBackup(const std::function<bool()>& cancelled = {});

}  // namespace ob
