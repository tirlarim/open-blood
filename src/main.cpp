#include "pch.h"

#include "App.hpp"

i32 main(const i32 argc, char* argv[]) try {
#ifdef DEBUG
  Logger::setLevel(Logger::Level::Trace);
#endif
  const auto app = std::make_unique<App>();
  return app->run(std::views::counted(std::next(argv), argc - 1) | std::ranges::to<std::vector<std::string_view>>());
} catch (const TracedBaseError& error) {
  Logger::critical("{}", getExceptionChain(error));
  return 1;
} catch (const std::exception& exception) {
  Logger::critical("Exception happened :: {}", exception.what());
  return 1;
} catch (...) {
  Logger::critical("Unknown Exception happened, exit.");
  return 1;
}
