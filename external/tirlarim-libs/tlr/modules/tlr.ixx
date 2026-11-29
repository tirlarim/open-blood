module;

#include <Hello/hello.hpp>
#include <backtrace/common.hpp>
#include <logger/Logger.hpp>
#include <random/IRandomChecker.hpp>
#include <random/RandomCheckerCryptographic.hpp>
#include <random/RandomCheckerFast.hpp>
#include <traitify/IStringRepresentable.hpp>
#include <traitify/Identifiable.hpp>
#include <traitify/Interface.hpp>
#include <traitify/Obj.hpp>
#include <traitify/TypeNameable.hpp>
#include <traitify/copy_move/Immovable.hpp>
#include <traitify/copy_move/ImmovableWeak.hpp>
#include <traitify/copy_move/NonCopyable.hpp>
#include <traitify/copy_move/NonCopyableWeak.hpp>
#include <traitify/copy_move/NonMovable.hpp>
#include <traitify/copy_move/NonMovableWeak.hpp>
#include <types/types.h>

export module tlr;

#include "generated/TlrExports.inc"

// Temporary LLVM/CLion workaround: conditional compilation in a module
// interface can break module resolution and produce bogus header dependency
// suggestions. Keep this namespace export unconditional until module support
// is fixed upstream.
export using namespace tlr;
