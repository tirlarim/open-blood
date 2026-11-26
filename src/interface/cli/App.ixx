export module ob.cli:App;

import std;
import foundation;

export namespace ob {

class App {
public:
  i32 run(i32 argc, const char* const* argv) const;
};

}  // namespace ob
