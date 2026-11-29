#pragma once

#include <traitify/copy_move/NonCopyableWeak.hpp>
#include <traitify/copy_move/NonMovableWeak.hpp>

/// @file
/// @brief Defines the weak non-copyable, non-movable policy mixin.

/// @ingroup traitify_copy_move
/// @brief Disables copying and moving by default while allowing explicit opt-outs.
///
/// `ImmovableWeak` combines `NonCopyableWeak` and `NonMovableWeak`. Its deleted
/// operations are protected, so a derived class may deliberately restore copy
/// or move behavior by writing custom operations that reinitialize this policy
/// base instead of copying or moving it.
///
/// Use this version only when immovability is a default rather than a strict
/// hierarchy contract.
namespace tlr {
class ImmovableWeak : private NonCopyableWeak, private NonMovableWeak {
protected:
  /// @brief Allows construction of the policy base by derived classes.
  ImmovableWeak() = default;

  /// @brief Prevents deleting objects through the policy base.
  ~ImmovableWeak() = default;

  /// @brief Deleted to disable compiler-generated copy construction.
  ImmovableWeak(const ImmovableWeak&) = delete;

  /// @brief Deleted to disable compiler-generated copy assignment.
  ImmovableWeak& operator=(const ImmovableWeak&) = delete;

  /// @brief Deleted to disable compiler-generated move construction.
  ImmovableWeak(ImmovableWeak&&) noexcept = delete;

  /// @brief Deleted to disable compiler-generated move assignment.
  ImmovableWeak& operator=(ImmovableWeak&&) noexcept = delete;
};
}  // namespace tlr
