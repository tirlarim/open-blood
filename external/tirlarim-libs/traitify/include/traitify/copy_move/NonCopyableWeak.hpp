#pragma once

/// @file
/// @brief Defines the weak non-copyable, movable policy mixin.

/// @ingroup traitify_copy_move
/// @brief Disables copying by default while allowing derived classes to opt out.
///
/// Inheriting from `NonCopyableWeak` makes the compiler-generated copy
/// constructor and copy assignment operator of the derived class unavailable,
/// because the base copy operations are deleted.
///
/// Unlike `NonCopyable`, the deleted operations are `protected`. This makes
/// the policy intentionally weak: a derived class can make a deliberate
/// exception by writing its own copy operations and reinitializing the policy
/// base instead of copying it.
///
/// Use this version only when the base type's default is non-copyable, but a
/// specialized derived class is expected to restore copying.
namespace tlr {
class NonCopyableWeak {
protected:
  /// @brief Allows construction of the policy base by derived classes.
  NonCopyableWeak() = default;

  /// @brief Prevents deleting objects through the policy base.
  ~NonCopyableWeak() = default;

  /// @brief Deleted to disable compiler-generated copy construction.
  NonCopyableWeak(const NonCopyableWeak&) = delete;

  /// @brief Deleted to disable compiler-generated copy assignment.
  NonCopyableWeak& operator=(const NonCopyableWeak&) = delete;

  /// @brief Allows compiler-generated move construction.
  NonCopyableWeak(NonCopyableWeak&&) noexcept = default;

  /// @brief Allows compiler-generated move assignment.
  NonCopyableWeak& operator=(NonCopyableWeak&&) noexcept = default;
};
}  // namespace tlr
