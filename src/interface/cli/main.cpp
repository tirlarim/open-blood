// MSVC does not let importers of tlr reach the ExceptionChain formatter from its
// global module fragment, so this unit includes it.
#include <backtrace/errors/formatter.hpp>
#include <absl/cleanup/cleanup.h>
#include <fmt/format.h>

import std;
import foundation;
import ob;
import ob.cli;

namespace {

// OPEN_BLOOD_HID_TRACE=1 saves the HID traffic of the command, also when it fails.
void saveRequestedTrace() noexcept {
  try {
    if (const auto path = ob::saveRequestedHidTrace()) {
      fmt::println(stderr, "Saved the HID trace to {}", path->string());
    }
  } catch (const TracedBaseError& error) {
    Logger::warning("{}", getExceptionChain(error));
  } catch (...) {
    Logger::warning("Could not save the HID trace.");
  }
}

}  // namespace

i32 main(const i32 argc, char** argv) try {
  ob::initLogging("bloody");
  const absl::Cleanup saveTrace = saveRequestedTrace;
#ifdef DEBUG
  Logger::setLevel(Logger::Level::Trace);
#endif
  return ob::App{}.run(argc, argv);
} catch (const TracedBaseError& error) {
  Logger::critical("{}", getExceptionChain(error));
  return 1;
} catch (const std::exception& error) {
  Logger::critical("Unexpected exception: {}", error.what());
  return 1;
} catch (...) {
  Logger::critical("Unknown exception.");
  return 1;
}
