#!/usr/bin/env python3
"""Generate the explicit export list used by the `tlr` named module."""

from __future__ import annotations

import argparse
import ctypes
import difflib
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from typing import Sequence


TLR_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_OUTPUT = TLR_ROOT / "modules" / "generated" / "TlrExports.inc"

PROBE_SOURCE = """\
#include <Hello/hello.hpp>
#include <backtrace/common.hpp>
#include <logger/Logger.hpp>
#include <random/IRandomChecker.hpp>
#include <random/RandomCheckerCryptographic.hpp>
#include <random/RandomCheckerFast.hpp>
#include <traitify/Identifiable.hpp>
#include <traitify/Interface.hpp>
#include <traitify/IStringRepresentable.hpp>
#include <traitify/Obj.hpp>
#include <traitify/TypeNameable.hpp>
#include <traitify/copy_move/Immovable.hpp>
#include <traitify/copy_move/ImmovableWeak.hpp>
#include <traitify/copy_move/NonCopyable.hpp>
#include <traitify/copy_move/NonCopyableWeak.hpp>
#include <traitify/copy_move/NonMovable.hpp>
#include <traitify/copy_move/NonMovableWeak.hpp>
#include <types/types.h>
"""

DECLARATION_KINDS = {
    "ClassDecl",
    "ClassTemplate",
    "EnumDecl",
    "FunctionDecl",
    "FunctionTemplate",
    "StructDecl",
    "TypeAliasDecl",
    "TypeAliasTemplateDecl",
    "TypedefDecl",
    "UnionDecl",
    "VarDecl",
}
IDENTIFIER = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


class CXString(ctypes.Structure):
    _fields_ = [("data", ctypes.c_void_p), ("private_flags", ctypes.c_uint)]


class CXCursor(ctypes.Structure):
    _fields_ = [
        ("kind", ctypes.c_int),
        ("xdata", ctypes.c_int),
        ("data", ctypes.c_void_p * 3),
    ]


class CXSourceLocation(ctypes.Structure):
    _fields_ = [("ptr_data", ctypes.c_void_p * 2), ("int_data", ctypes.c_uint)]


class CXUnsavedFile(ctypes.Structure):
    _fields_ = [
        ("Filename", ctypes.c_char_p),
        ("Contents", ctypes.c_char_p),
        ("Length", ctypes.c_ulong),
    ]


CXCursorVisitor = ctypes.CFUNCTYPE(
    ctypes.c_uint, CXCursor, CXCursor, ctypes.c_void_p
)


class LibClang:
    CHILD_BREAK = 0
    CHILD_CONTINUE = 1
    CHILD_RECURSE = 2
    SKIP_FUNCTION_BODIES = 0x40
    DIAGNOSTIC_ERROR = 3
    DIAGNOSTIC_FATAL = 4

    def __init__(self, path: Path):
        self.lib = ctypes.CDLL(str(path))
        self._bind()

    def _bind(self) -> None:
        lib = self.lib
        lib.clang_createIndex.argtypes = [ctypes.c_int, ctypes.c_int]
        lib.clang_createIndex.restype = ctypes.c_void_p
        lib.clang_disposeIndex.argtypes = [ctypes.c_void_p]
        lib.clang_parseTranslationUnit2.argtypes = [
            ctypes.c_void_p,
            ctypes.c_char_p,
            ctypes.POINTER(ctypes.c_char_p),
            ctypes.c_int,
            ctypes.POINTER(CXUnsavedFile),
            ctypes.c_uint,
            ctypes.c_uint,
            ctypes.POINTER(ctypes.c_void_p),
        ]
        lib.clang_parseTranslationUnit2.restype = ctypes.c_int
        lib.clang_disposeTranslationUnit.argtypes = [ctypes.c_void_p]
        lib.clang_getTranslationUnitCursor.argtypes = [ctypes.c_void_p]
        lib.clang_getTranslationUnitCursor.restype = CXCursor
        lib.clang_visitChildren.argtypes = [CXCursor, CXCursorVisitor, ctypes.c_void_p]
        lib.clang_visitChildren.restype = ctypes.c_uint
        lib.clang_getCursorKindSpelling.argtypes = [ctypes.c_int]
        lib.clang_getCursorKindSpelling.restype = CXString
        lib.clang_getCursorSpelling.argtypes = [CXCursor]
        lib.clang_getCursorSpelling.restype = CXString
        lib.clang_getCursorSemanticParent.argtypes = [CXCursor]
        lib.clang_getCursorSemanticParent.restype = CXCursor
        lib.clang_getCursorLocation.argtypes = [CXCursor]
        lib.clang_getCursorLocation.restype = CXSourceLocation
        lib.clang_Cursor_isAnonymous.argtypes = [CXCursor]
        lib.clang_Cursor_isAnonymous.restype = ctypes.c_uint
        lib.clang_getExpansionLocation.argtypes = [
            CXSourceLocation,
            ctypes.POINTER(ctypes.c_void_p),
            ctypes.POINTER(ctypes.c_uint),
            ctypes.POINTER(ctypes.c_uint),
            ctypes.POINTER(ctypes.c_uint),
        ]
        lib.clang_getFileName.argtypes = [ctypes.c_void_p]
        lib.clang_getFileName.restype = CXString
        lib.clang_getNumDiagnostics.argtypes = [ctypes.c_void_p]
        lib.clang_getNumDiagnostics.restype = ctypes.c_uint
        lib.clang_getDiagnostic.argtypes = [ctypes.c_void_p, ctypes.c_uint]
        lib.clang_getDiagnostic.restype = ctypes.c_void_p
        lib.clang_getDiagnosticSeverity.argtypes = [ctypes.c_void_p]
        lib.clang_getDiagnosticSeverity.restype = ctypes.c_int
        lib.clang_defaultDiagnosticDisplayOptions.restype = ctypes.c_uint
        lib.clang_formatDiagnostic.argtypes = [ctypes.c_void_p, ctypes.c_uint]
        lib.clang_formatDiagnostic.restype = CXString
        lib.clang_disposeDiagnostic.argtypes = [ctypes.c_void_p]
        lib.clang_getCString.argtypes = [CXString]
        lib.clang_getCString.restype = ctypes.c_char_p
        lib.clang_disposeString.argtypes = [CXString]

    def string(self, value: CXString) -> str:
        raw = self.lib.clang_getCString(value)
        result = raw.decode("utf-8", errors="replace") if raw else ""
        self.lib.clang_disposeString(value)
        return result

    def cursor_kind(self, cursor: CXCursor) -> str:
        return self.string(self.lib.clang_getCursorKindSpelling(cursor.kind))

    def cursor_spelling(self, cursor: CXCursor) -> str:
        return self.string(self.lib.clang_getCursorSpelling(cursor))

    def cursor_file(self, cursor: CXCursor) -> Path | None:
        file_handle = ctypes.c_void_p()
        line = ctypes.c_uint()
        column = ctypes.c_uint()
        offset = ctypes.c_uint()
        self.lib.clang_getExpansionLocation(
            self.lib.clang_getCursorLocation(cursor),
            ctypes.byref(file_handle),
            ctypes.byref(line),
            ctypes.byref(column),
            ctypes.byref(offset),
        )
        if not file_handle.value:
            return None
        filename = self.string(self.lib.clang_getFileName(file_handle))
        return Path(filename).resolve() if filename else None


def is_within(path: Path | None, root: Path) -> bool:
    return path is not None and (path == root or root in path.parents)


def find_clang(explicit: str | None) -> Path:
    candidates = [
        explicit,
        "/opt/homebrew/opt/llvm/bin/clang++",
        os.environ.get("CXX"),
        shutil.which("clang++"),
    ]
    for candidate in candidates:
        if candidate and Path(candidate).expanduser().exists():
            return Path(candidate).expanduser().resolve()
    raise RuntimeError("clang++ was not found; pass --clang")


def find_libclang(clang: Path, explicit: str | None) -> Path:
    candidates = [
        Path(explicit).expanduser() if explicit else None,
        clang.parent.parent / "lib" / "libclang.dylib",
        clang.parent.parent / "lib" / "libclang.so",
    ]
    for candidate in candidates:
        if candidate and candidate.exists():
            return candidate.resolve()
    raise RuntimeError("matching libclang was not found; pass --libclang")


def driver_system_arguments(clang: Path) -> list[str]:
    resource_dir = subprocess.run(
        [str(clang), "--print-resource-dir"],
        check=True,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    ).stdout.strip()
    sdk = subprocess.run(
        ["xcrun", "--sdk", "macosx", "--show-sdk-path"],
        check=True,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    ).stdout.strip()
    libcxx = clang.parent.parent / "include" / "c++" / "v1"
    result = ["-resource-dir", resource_dir, "-isysroot", sdk]
    if libcxx.is_dir():
        result.extend(("-nostdinc++", "-isystem", str(libcxx)))
    return result


def diagnostics(clang: LibClang, unit: ctypes.c_void_p) -> tuple[list[str], bool]:
    messages: list[str] = []
    has_error = False
    options = clang.lib.clang_defaultDiagnosticDisplayOptions()
    for index in range(clang.lib.clang_getNumDiagnostics(unit)):
        diagnostic = clang.lib.clang_getDiagnostic(unit, index)
        severity = clang.lib.clang_getDiagnosticSeverity(diagnostic)
        messages.append(clang.string(clang.lib.clang_formatDiagnostic(diagnostic, options)))
        has_error = has_error or severity in {
            LibClang.DIAGNOSTIC_ERROR,
            LibClang.DIAGNOSTIC_FATAL,
        }
        clang.lib.clang_disposeDiagnostic(diagnostic)
    return messages, has_error


def collect_exports(
    clang: LibClang,
    include_root: Path,
    clang_arguments: Sequence[str],
) -> tuple[set[str], set[str], set[str]]:
    filename = b"tlr-module-export-probe.cpp"
    contents = PROBE_SOURCE.encode()
    unsaved = CXUnsavedFile(filename, contents, len(contents))
    encoded = [argument.encode() for argument in clang_arguments]
    arguments = (ctypes.c_char_p * len(encoded))(*encoded)
    index = clang.lib.clang_createIndex(0, 0)
    unit = ctypes.c_void_p()
    try:
        error = clang.lib.clang_parseTranslationUnit2(
            index,
            filename,
            arguments,
            len(encoded),
            ctypes.byref(unsaved),
            1,
            LibClang.SKIP_FUNCTION_BODIES,
            ctypes.byref(unit),
        )
        if error or not unit.value:
            raise RuntimeError(f"libclang failed to parse the export probe (error {error})")
        messages, has_error = diagnostics(clang, unit)
        if has_error:
            raise RuntimeError("Clang diagnostics while parsing the export probe:\n" + "\n".join(messages))

        global_root = (include_root / "types").resolve()
        tlr_roots = tuple(
            (include_root / name).resolve()
            for name in ("Hello", "backtrace", "logger", "random", "traitify")
        )
        globals_: set[str] = set()
        tlr_names: set[str] = set()
        unexpected_api: set[str] = set()
        callback_errors: list[BaseException] = []

        @CXCursorVisitor
        def visit(cursor: CXCursor, _parent: CXCursor, _data: ctypes.c_void_p) -> int:
            try:
                kind = clang.cursor_kind(cursor)
                if kind not in DECLARATION_KINDS:
                    return LibClang.CHILD_RECURSE
                if clang.lib.clang_Cursor_isAnonymous(cursor):
                    return LibClang.CHILD_RECURSE
                name = clang.cursor_spelling(cursor)
                if not IDENTIFIER.fullmatch(name):
                    return LibClang.CHILD_RECURSE
                path = clang.cursor_file(cursor)
                semantic_parent = clang.lib.clang_getCursorSemanticParent(cursor)
                parent_kind = clang.cursor_kind(semantic_parent)
                parent_name = clang.cursor_spelling(semantic_parent)

                if is_within(path, global_root) and parent_kind == "TranslationUnit":
                    if not name.endswith(("_s", "_u")):
                        globals_.add(name)
                elif any(is_within(path, root) for root in tlr_roots):
                    if parent_kind == "Namespace" and parent_name == "tlr":
                        tlr_names.add(name)
                    elif parent_kind in {"TranslationUnit", "Namespace"} and not (
                        parent_kind == "Namespace"
                        and name == "formatter"
                        and path == (include_root / "backtrace/errors/formatter.hpp").resolve()
                    ):
                        scope = f"{parent_name}::" if parent_name else "::"
                        unexpected_api.add(f"{scope}{name} ({path})")
                return LibClang.CHILD_RECURSE
            except BaseException as exc:
                callback_errors.append(exc)
                return LibClang.CHILD_BREAK

        root = clang.lib.clang_getTranslationUnitCursor(unit)
        clang.lib.clang_visitChildren(root, visit, None)
        if callback_errors:
            raise callback_errors[0]
        return globals_, tlr_names, unexpected_api
    finally:
        if unit.value:
            clang.lib.clang_disposeTranslationUnit(unit)
        clang.lib.clang_disposeIndex(index)


# types.h declares these only where the compiler provides 128-bit integers; MSVC does not.
CONDITIONAL_GLOBALS = {
    "i128": "defined(__SIZEOF_INT128__) && __SIZEOF_INT128__ == 16",
    "u128": "defined(__SIZEOF_INT128__) && __SIZEOF_INT128__ == 16",
}


def render(globals_: set[str], tlr_names: set[str]) -> str:
    conditional = sorted(name for name in globals_ if name in CONDITIONAL_GLOBALS)
    guarded: list[str] = []
    for condition in sorted({CONDITIONAL_GLOBALS[name] for name in conditional}):
        guarded += [
            f"#if {condition}",
            *(f"using ::{name};" for name in conditional if CONDITIONAL_GLOBALS[name] == condition),
            "#endif",
        ]
    lines = [
        "// This file is generated by tools/generate_module_exports.py. Do not edit.",
        "// Sources: the six public tirlarim library header trees.",
        "",
        "export {",
        *(f"using ::{name};" for name in sorted(globals_) if name not in CONDITIONAL_GLOBALS),
        *guarded,
        "}",
        "",
        "export namespace tlr {",
        *(f"using tlr::{name};" for name in sorted(tlr_names)),
        "}",
        "",
    ]
    return "\n".join(lines)


def write_or_check(path: Path, contents: str, check: bool) -> str:
    current = path.read_text(encoding="utf-8") if path.exists() else None
    if current == contents:
        return "unchanged"
    if check:
        before = current.splitlines(keepends=True) if current is not None else []
        after = contents.splitlines(keepends=True)
        diff = "".join(
            difflib.unified_diff(before, after, fromfile=str(path), tofile=f"{path} (generated)")
        )
        raise RuntimeError(f"Generated exports are stale:\n{diff}")
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + ".tmp")
    temporary.write_text(contents, encoding="utf-8")
    temporary.replace(path)
    return "updated" if current is not None else "created"


def parse_arguments(arguments: Sequence[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--clang")
    parser.add_argument("--libclang")
    parser.add_argument("--include-root", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT)
    parser.add_argument("--check", action="store_true")
    return parser.parse_args(arguments)


def main(arguments: Sequence[str] | None = None) -> int:
    options = parse_arguments(sys.argv[1:] if arguments is None else arguments)
    try:
        include_root = options.include_root.resolve()
        if not include_root.is_dir():
            raise RuntimeError(f"include root does not exist: {include_root}")
        clang_executable = find_clang(options.clang)
        clang = LibClang(find_libclang(clang_executable, options.libclang))
        clang_arguments = [
            "-std=c++2c",
            "-DBOOST_STACKTRACE_GNU_SOURCE_NOT_REQUIRED",
            *driver_system_arguments(clang_executable),
            f"-I{include_root}",
        ]
        globals_, tlr_names, unexpected_api = collect_exports(
            clang, include_root, clang_arguments
        )
        if not globals_ or not tlr_names:
            raise RuntimeError("the AST export set is unexpectedly empty")
        if unexpected_api:
            raise RuntimeError(
                "public declarations outside global types, namespace tlr, and the fmt "
                "formatter specialization:\n" + "\n".join(sorted(unexpected_api))
            )
        output = options.output.resolve()
        status = write_or_check(output, render(globals_, tlr_names), options.check)
        print(f"tlr exports: {status}; globals={len(globals_)}, tlr={len(tlr_names)}; {output}")
        return 0
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
