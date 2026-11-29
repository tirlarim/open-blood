#pragma once

/// @file
/// @brief Defines the non-copyable, movable policy mixin.
///
/// @defgroup traitify_copy_move Copy/move policy mixins
/// Tiny base classes that document and enforce copy/move policies.

/// @ingroup traitify_copy_move
/// @brief Strictly disables copying for the base subobject while keeping moves enabled.
///
/// Inheriting from `NonCopyable` makes the compiler-generated copy constructor and
/// copy assignment operator of the derived class unavailable, because the base
/// copy operations are deleted.
///
/// The deleted operations are `private`, so derived classes cannot call or
/// expose the base copy operation as part of their own implementation. A derived
/// class can still write a completely custom copy operation in C++ if it
/// constructs the policy base from scratch; doing so is an explicit escape hatch
/// and should be treated as a conscious violation of the strict policy.
///
/// Use this version by default when the type should not be copied through C++
/// copy construction or copy assignment. Use `NonCopyableWeak` only when a
/// derived class is expected to restore copying deliberately.
namespace tlr {
class NonCopyable {
private:
  /// @brief Deleted and private to forbid copying the policy base.
  NonCopyable(const NonCopyable&) = delete;

  /// @brief Deleted and private to forbid assigning the policy base.
  NonCopyable& operator=(const NonCopyable&) = delete;

protected:
  /// @brief Allows construction of the policy base by derived classes.
  NonCopyable() = default;

  /// @brief Prevents deleting objects through the policy base.
  ~NonCopyable() = default;

  /// @brief Allows compiler-generated move construction.
  NonCopyable(NonCopyable&&) noexcept = default;

  /// @brief Allows compiler-generated move assignment.
  NonCopyable& operator=(NonCopyable&&) noexcept = default;
};
}  // namespace tlr
