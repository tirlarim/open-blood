module;

#include <cerrno>
#include <cstdio>
#if defined(__linux__)
#include <fcntl.h>
#endif

module ob;

namespace ob {

std::error_code renameNoReplace(const fs::path& from, const fs::path& to) {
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
}

}  // namespace ob
