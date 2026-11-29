#include "traitify/Identifiable.hpp"
#include <algorithm>
#include <array>
#include <functional>
#include <random>

using namespace tlr;

namespace {
std::mt19937 makeEngine() {
  std::random_device rd;

  std::array<std::mt19937::result_type, std::mt19937::state_size> seedData{};
  std::ranges::generate(seedData, std::ref(rd));

  std::seed_seq seq(seedData.begin(), seedData.end());
  return std::mt19937{seq};
}

uuids::uuid generateUUID() {
  thread_local std::mt19937 engine = makeEngine();
  thread_local uuids::uuid_random_generator generator{engine};

  return generator();
}
}  // namespace

Identifiable::Identifiable() : uuid(generateUUID()) {}

Identifiable::~Identifiable() = default;

uuids::uuid Identifiable::getUUID() const noexcept {
  return uuid;
}
