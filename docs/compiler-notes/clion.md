# CLion and CMake 4.5

## Symptom

CLion 2026.3.0.1 runs CMake 4.5 successfully and then fails to load the
project. The CMake tool window ends with:

```text
CMake File API: Index: 0

[Failed to reload]
```

`idea.log` (Help → Show Log in Finder) contains:

```text
java.lang.IndexOutOfBoundsException: Index: 0
	at com.jetbrains.cidr.cpp.cmake.model.CMakeApiTargetReader.getCompileGroupIndex
```

## Cause — upstream

CMake 4.5 provides `import std` without the experimental gate. Its File API
codemodel 2.12 then lists the synthetic `@cmake_cxx_std` target under
`abstractTargets`. That imported interface library has `std.cppm` and
`std.compat.cppm` in a `CXX_MODULES` file set and no compile groups. CLion's
reader looks up a compile group for every source and fails on it.

CMake 4.4 uses the experimental `import std` path. Its codemodel 2.11 has no
such target, and CLion loads the project.

## Workaround — template

Load the project in CLion with the CMake 4.4.2 bundled with CLion:

1. Settings → Build, Execution, Deployment → Toolchains: set **CMake** to
   **Bundled**. To keep CMake 4.5 for other projects, add a separate System
   toolchain with the bundled CMake and select it in this project's CMake
   profiles instead.
2. Tools → CMake → **Reset Cache and Reload Project**. A cache that CMake 4.5
   created must be regenerated.

The project keeps supporting CMake 4.4 until CLion is fixed:
`cmake_minimum_required` stays at 4.4, and `cmake-helpers` sets the
experimental `import std` gate for CMake versions below 4.5. Command-line
builds work with both versions. CMake 4.4.2 and 4.5.1 were verified on
2026-11-26: both build the project and pass all tests.

When CLion runs CMake 4.5, the configure step prints a warning that links
to this note.

## Migrating to CMake 4.5

Once a CLion release loads the project with CMake 4.5:

1. Switch the CLion toolchain back to CMake 4.5 and reload the project.
2. Raise `cmake_minimum_required` to 4.5 in `CMakeLists.txt`.
3. Remove the CLion warning next to `cmake_minimum_required`.
4. Remove this note and its links from `README.md`, `ARCHITECTURE.md`, and
   the [compiler notes index](README.md).
