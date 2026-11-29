#pragma once

/// @file
/// @brief Defines the copyable, non-movable policy mixin.

/// @ingroup traitify_copy_move
/// @brief Strictly disables moving for the base subobject while keeping copies enabled.
///
/// Inheriting from `NonMovable` makes the compiler-generated move constructor and
/// move assignment operator of the derived class unavailable, because the base
/// move operations are deleted.
///
/// The deleted operations are `private`, so derived classes cannot call or
/// expose the base move operation as part of their own implementation. A derived
/// class can still write a completely custom move operation in C++ if it
/// constructs the policy base from scratch; doing so is an explicit escape hatch
/// and should be treated as a conscious violation of the strict policy.
///
/// Use this version by default when the type should not be moved through C++
/// move construction or move assignment. Use `NonMovableWeak` only when a
/// derived class is expected to restore moving deliberately.
namespace tlr {
class NonMovable {
private:
  /// @brief Deleted and private to forbid moving the policy base.
  NonMovable(NonMovable&&) noexcept = delete;

  /// @brief Deleted and private to forbid move-assigning the policy base.
  NonMovable& operator=(NonMovable&&) noexcept = delete;

protected:
  /// @brief Allows construction of the policy base by derived classes.
  NonMovable() = default;

  /// @brief Prevents deleting objects through the policy base.
  ~NonMovable() = default;

  /// @brief Allows compiler-generated copy construction.
  NonMovable(const NonMovable&) = default;

  /// @brief Allows compiler-generated copy assignment.
  NonMovable& operator=(const NonMovable&) = default;
};
}  // namespace tlr
