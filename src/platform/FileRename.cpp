module;

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <cerrno>
#include <cstdio>
#endif
#if defined(__linux__)
#include <fcntl.h>
#endif

module ob;

namespace ob {

std::error_code renameNoReplace(const fs::path& from, const fs::path& to) {
#if defined(_WIN32)
  // Without MOVEFILE_REPLACE_EXISTING, the move fails if the destination exists.
  if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH)) {
    return {static_cast<i32>(GetLastError()), std::system_category()};
  }
  return {};
#else
#if defined(__APPLE__)
  const auto result = renamex_np(from.c_str(), to.c_str(), RENAME_EXCL);
#elif defined(__linux__)
  const auto result = renameat2(AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE);
#else
#error "renameNoReplace is not implemented for this platform."
#endif
  if (result != 0) {
    return {errno, std::generic_category()};
  }
  return {};
#endif
}

}  // namespace ob
