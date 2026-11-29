#pragma once

/// @file
/// @brief Defines the weak copyable, non-movable policy mixin.

/// @ingroup traitify_copy_move
/// @brief Disables moving by default while allowing derived classes to opt out.
///
/// Inheriting from `NonMovableWeak` makes the compiler-generated move
/// constructor and move assignment operator of the derived class unavailable,
/// because the base move operations are deleted.
///
/// Unlike `NonMovable`, the deleted operations are `protected`. This makes the
/// policy intentionally weak: a derived class can make a deliberate exception
/// by writing its own move operations and reinitializing the policy base
/// instead of moving it.
///
/// Use this version only when the base type's default is non-movable, but a
/// specialized derived class is expected to restore moving.
namespace tlr {
class NonMovableWeak {
protected:
  /// @brief Allows construction of the policy base by derived classes.
  NonMovableWeak() = default;

  /// @brief Prevents deleting objects through the policy base.
  ~NonMovableWeak() = default;

  /// @brief Deleted to disable compiler-generated move construction.
  NonMovableWeak(NonMovableWeak&&) noexcept = delete;

  /// @brief Deleted to disable compiler-generated move assignment.
  NonMovableWeak& operator=(NonMovableWeak&&) noexcept = delete;

  /// @brief Allows compiler-generated copy construction.
  NonMovableWeak(const NonMovableWeak&) = default;

  /// @brief Allows compiler-generated copy assignment.
  NonMovableWeak& operator=(const NonMovableWeak&) = default;
};
}  // namespace tlr
