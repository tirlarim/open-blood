// Console interruption, input, and file publishing for the CLI on each platform.
export module ob.cli:Console;

import std;
import foundation;

export namespace ob {

// Routes Ctrl+C and termination requests to isConsoleInterrupted() while it exists,
// then restores the previous handlers. Nested instances keep the outermost handlers.
class InterruptHandlers : private NonCopyable {
public:
  InterruptHandlers();
  ~InterruptHandlers();
};

[[nodiscard]] bool isConsoleInterrupted();

// Waits for Enter during sensor calibration. Throws if input closes or the console is interrupted.
void waitForCalibrationEnter();

// Publishes a flash backup through a synced temporary file next to it. Fails if `path` exists.
void writeBackupFile(const std::string& path, std::span<const std::byte> image, const std::function<void()>& checkInterruption);

}  // namespace ob
