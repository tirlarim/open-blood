#pragma once

#include <traitify/copy_move/NonCopyable.hpp>
#include <traitify/copy_move/NonMovable.hpp>

/// @file
/// @brief Defines the strict non-copyable, non-movable policy mixin.

/// @ingroup traitify_copy_move
/// @brief Strictly disables both copying and moving for the base subobject.
///
/// `Immovable` combines `NonCopyable` and `NonMovable` for types whose identity
/// and storage location must remain stable. Its copy and move operations are
/// private and deleted, so compiler-generated copy and move operations in a
/// derived class are unavailable.
///
/// Use `ImmovableWeak` instead only when a derived class is expected to restore
/// one or more operations deliberately.
namespace tlr {
class Immovable : private NonCopyable, private NonMovable {
private:
  /// @brief Deleted and private to forbid copying the policy base.
  Immovable(const Immovable&) = delete;

  /// @brief Deleted and private to forbid copy-assigning the policy base.
  Immovable& operator=(const Immovable&) = delete;

  /// @brief Deleted and private to forbid moving the policy base.
  Immovable(Immovable&&) noexcept = delete;

  /// @brief Deleted and private to forbid move-assigning the policy base.
  Immovable& operator=(Immovable&&) noexcept = delete;

protected:
  /// @brief Allows construction of the policy base by derived classes.
  Immovable() = default;

  /// @brief Prevents deleting objects through the policy base.
  ~Immovable() = default;
};
}  // namespace tlr
