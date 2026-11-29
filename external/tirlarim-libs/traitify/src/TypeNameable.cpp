#include "traitify/TypeNameable.hpp"
#include <cstdlib>
#include <string_view>

#if TLR_HAS_RTTI
#include <typeinfo>
#endif

#if TLR_HAS_RTTI && defined(__has_include) && __has_include(<cxxabi.h>) && !defined(_MSC_VER)
#include <cxxabi.h>
#include <memory>
#define TLR_HAVE_CXA_DEMANGLE 1
#else
#define TLR_HAVE_CXA_DEMANGLE 0
#endif

namespace tlr {
namespace {
std::string stripMsvcTypeKeywords(const std::string_view typeName) {
#if defined(_MSC_VER)
  std::string readableTypeName;
  readableTypeName.reserve(typeName.size());

  for (std::size_t i = 0; i < typeName.size(); ++i) {
    auto current = typeName.substr(i);

    if (current.starts_with("enum ")) {
      i += 4;
      continue;
    }
    if (current.starts_with("class ") || current.starts_with("union ")) {
      i += 5;
      continue;
    }
    if (current.starts_with("struct ")) {
      i += 6;
      continue;
    }
    if (!current.empty() && current.front() != ' ') {
      readableTypeName.push_back(current.front());
    }
  }

  return readableTypeName;
#else
  return std::string(typeName);
#endif
}

std::string stripStdInlineNamespaces(const std::string_view typeName) {
  constexpr std::string_view stdPrefix = "std::";
  if (!typeName.starts_with(stdPrefix)) {
    return std::string(typeName);
  }

  std::string normalizedTypeName;
  normalizedTypeName.reserve(typeName.size());
  normalizedTypeName.append(stdPrefix);

  for (std::size_t i = stdPrefix.size(); i < typeName.size();) {
    if (typeName[i] == '_' && i + 1 < typeName.size() && typeName[i + 1] == '_') {
      std::size_t separator = i + 2;
      while (separator < typeName.size() && typeName[separator] != ':') {
        ++separator;
      }

      if (separator + 1 < typeName.size() && typeName[separator] == ':' && typeName[separator + 1] == ':') {
        i = separator + 2;
        continue;
      }
    }

    normalizedTypeName.push_back(typeName[i]);
    ++i;
  }

  return normalizedTypeName;
}

std::string normalizeReadableTypeName(const std::string_view typeName) {
  return stripStdInlineNamespaces(stripMsvcTypeKeywords(typeName));
}

#if TLR_HAVE_CXA_DEMANGLE
char* demangleAbiTypeName(const char* rawTypeName, int* status) {
#if defined(__GLIBCXX__)
  using ::abi::__cxa_demangle;
#elif defined(_LIBCPP_VERSION)
  using ::__cxxabiv1::__cxa_demangle;
#else
  using ::abi::__cxa_demangle;
#endif

  return __cxa_demangle(rawTypeName, nullptr, nullptr, status);
}
#endif

std::string readableTypeName(const char* rawTypeName) {
#if TLR_HAVE_CXA_DEMANGLE
  int status = 0;
  const std::unique_ptr<char, decltype(&std::free)> demangled(demangleAbiTypeName(rawTypeName, &status), &std::free);
  if (status == 0 && demangled) {
    return normalizeReadableTypeName(demangled.get());
  }
#endif
  return normalizeReadableTypeName(rawTypeName);
}
}  // namespace

std::string TypeNameable::getTypeName() const {
#if TLR_HAS_RTTI
  return readableTypeName(typeid(*this).name());
#else
  return getTypeNameNoRttiFallback();
#endif
}

std::string TypeNameable::getRawTypeName() const {
#if TLR_HAS_RTTI
  return typeid(*this).name();
#else
  return getTypeNameNoRttiFallback();
#endif
}

std::string TypeNameable::getTypeNameNoRttiFallback() const noexcept {
  return "<no-rtti-unknown>";
}
}  // namespace tlr
