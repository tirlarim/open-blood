#include "pch.h"

#include "App.hpp"

i32 main(const i32 argc, char* argv[]) try {
#ifdef DEBUG
  Logger::setLevel(Logger::Level::Trace);
#endif
  return bloody_a70::App{}.run(argc, argv);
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
