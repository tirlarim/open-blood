#pragma once
#include <string>

// clang-format off

#if !defined(TLR_HAS_RTTI)
  #if defined(_MSC_VER)
    #if defined(_CPPRTTI)
      #define TLR_HAS_RTTI 1
    #else
      #define TLR_HAS_RTTI 0
    #endif
  #elif defined(__clang__)
    #if defined(__has_feature)
      #define TLR_HAS_RTTI __has_feature(cxx_rtti)
    #elif defined(__GXX_RTTI)
      #define TLR_HAS_RTTI 1
    #else
      #define TLR_HAS_RTTI 0
    #endif
  #elif defined(__GNUC__)
    #if defined(__GXX_RTTI)
      #define TLR_HAS_RTTI 1
    #else
      #define TLR_HAS_RTTI 0
    #endif
  #else
    #define TLR_HAS_RTTI 1
  #endif
#endif

// clang-format on

namespace tlr {
class TypeNameable {
public:
  TypeNameable() = default;
  TypeNameable(const TypeNameable&) = default;
  TypeNameable(TypeNameable&&) noexcept = default;
  TypeNameable& operator=(const TypeNameable&) = default;
  TypeNameable& operator=(TypeNameable&&) noexcept = default;
  virtual ~TypeNameable() = default;

  virtual std::string getTypeName() const;
  virtual std::string getRawTypeName() const;

protected:
  virtual std::string getTypeNameNoRttiFallback() const noexcept;
};
}  // namespace tlr
