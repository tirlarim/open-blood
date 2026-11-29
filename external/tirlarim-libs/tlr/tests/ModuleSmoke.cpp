import std;
import tlr;

namespace {
class SmokeInterface final : public Interface {};
class MoveOnlySmoke final : private NonCopyable {};
class ImmovableSmoke final : private Immovable {};
class ImmovableWeakSmoke final : private ImmovableWeak {};

class RestoredOperationsSmoke final : private ImmovableWeak {
public:
  RestoredOperationsSmoke() = default;
  RestoredOperationsSmoke(const RestoredOperationsSmoke &) : ImmovableWeak{} {}
  RestoredOperationsSmoke(RestoredOperationsSmoke &&) noexcept
      : ImmovableWeak{} {}
  RestoredOperationsSmoke &operator=(const RestoredOperationsSmoke &) {
    return *this;
  }
  RestoredOperationsSmoke &operator=(RestoredOperationsSmoke &&) noexcept {
    return *this;
  }
};
} // namespace

int main() {
  static_assert(std::same_as<i32, std::int32_t>);
  static_assert(!std::copy_constructible<MoveOnlySmoke>);
  static_assert(!std::copy_constructible<ImmovableSmoke>);
  static_assert(!std::move_constructible<ImmovableSmoke>);
  static_assert(
      !std::assignable_from<ImmovableSmoke &, const ImmovableSmoke &>);
  static_assert(!std::assignable_from<ImmovableSmoke &, ImmovableSmoke &&>);
  static_assert(!std::copy_constructible<ImmovableWeakSmoke>);
  static_assert(!std::move_constructible<ImmovableWeakSmoke>);
  static_assert(std::copy_constructible<RestoredOperationsSmoke>);
  static_assert(std::move_constructible<RestoredOperationsSmoke>);
  static_assert(std::assignable_from<RestoredOperationsSmoke &,
                                     const RestoredOperationsSmoke &>);
  static_assert(std::assignable_from<RestoredOperationsSmoke &,
                                     RestoredOperationsSmoke &&>);
  [[maybe_unused]] SmokeInterface interfaceValue;

  RandomCheckerFast random;
  if (random.checkOneIn(0)) {
    return 1;
  }

  const ContextErrorDemo error{"module smoke"};
  if (error.message() != "module smoke") {
    return 2;
  }

  Logger::info("tlr module smoke");
  hello();
  return 0;
}
