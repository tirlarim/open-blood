// MSVC does not let importers of tlr reach the ExceptionChain formatter from its
// global module fragment, so this unit includes it.
#include <backtrace/errors/formatter.hpp>

import std;
import foundation;
import ob;
import ob.cli;

i32 main(const i32 argc, char** argv) try {
  ob::initLogging("bloody");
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
