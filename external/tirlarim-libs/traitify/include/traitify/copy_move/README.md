# Copy/move policy mixins

`traitify/copy_move` contains small base classes that make copy and move
semantics visible in a class declaration. They are intended for inheritance:
derive from one of them when the type should not receive the compiler-generated
copy or move operation.

## Why there are several versions

The files describe two independent decisions:

- which operation is disabled: copy or move;
- whether the policy is the strict default or an explicitly weak exception.

| Class | Copy | Move | Use when |
| --- | --- | --- | --- |
| `Immovable` | disabled through a private base operation | disabled through a private base operation | neither object identity nor storage location should change |
| `ImmovableWeak` | disabled by default | disabled by default | the type is normally immovable, but a derived class may deliberately restore selected operations |
| `NonCopyable` | disabled through a private base operation | enabled | copying the hierarchy should be treated as a strict policy violation |
| `NonCopyableWeak` | disabled by default | enabled | the type is normally move-only, but a derived class may intentionally restore copying |
| `NonMovable` | enabled | disabled through a private base operation | moving the hierarchy should be treated as a strict policy violation |
| `NonMovableWeak` | enabled | disabled by default | the type is normally copyable but should not be moved, while a derived class may intentionally restore moving |

`Immovable` combines the strict `NonCopyable` and `NonMovable` policies.
`ImmovableWeak` combines their Weak counterparts.

Strict versions are the default: `Immovable`, `NonCopyable`, and `NonMovable`.
Their deleted operations are `private`, so derived classes cannot call or
expose the base copy/move operation as part of their own implementation.

Weak versions use the explicit `Weak` suffix: `ImmovableWeak`,
`NonCopyableWeak`, and `NonMovableWeak`. They put deleted operations in
`protected`. This still disables compiler-generated operations in derived
classes, but leaves an explicit escape hatch for a derived class that writes
its own copy or move constructor and reinitializes the policy base.

C++ still allows a derived class to write a fully custom operation that
constructs the policy base from scratch, even with the strict versions. The
strict classes should be read as stronger inheritance contracts and diagnostic
aids, not as runtime guards. They also do not prevent low-level byte copying;
they only control C++ copy and move construction and assignment.

## Examples

```cpp
#include <traitify/copy_move/NonCopyable.hpp>

class SocketHandle : private tlr::NonCopyable {
public:
  SocketHandle(SocketHandle&&) = default;
  SocketHandle& operator=(SocketHandle&&) = default;
};
```

`SocketHandle` is not copyable because `NonCopyable` has deleted copy
operations. It remains movable because `NonCopyable` defaults move operations.

```cpp
#include <traitify/copy_move/NonMovable.hpp>

class StableRegistration : private tlr::NonMovable {
public:
  StableRegistration(const StableRegistration&) = default;
  StableRegistration& operator=(const StableRegistration&) = default;
};
```

`StableRegistration` can be copied, but compiler-generated moves are disabled.
The default strict version documents that moving the object hierarchy is not an
expected extension point.

```cpp
#include <traitify/copy_move/Immovable.hpp>

class ProcessMutex : private tlr::Immovable {};
```

`ProcessMutex` can be neither copied nor moved. This is equivalent to inheriting
from both strict single-operation policies.

## Selection guide

Use `Immovable`, `NonCopyable`, or `NonMovable` by default when the policy is
part of the base type's contract and overriding it should be exceptional and
obvious in code review.

Use `ImmovableWeak`, `NonCopyableWeak`, or `NonMovableWeak` only when the policy
is a default that a specialized derived class may deliberately override.
