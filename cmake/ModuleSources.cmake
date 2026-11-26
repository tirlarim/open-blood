# Collects the sources of a module library below DIRECTORY.
#
# `.ixx` files are the module interface units and go to OUT_INTERFACES for a
# CXX_MODULES file set. `.cpp` files are the implementation units and go to
# OUT_SOURCES; `main.cpp` files belong to executables and are skipped.
# EXCLUDE names subdirectories, relative to DIRECTORY, that other targets build.
#
# CONFIGURE_DEPENDS makes the build reconfigure when a file is added or removed.
function(collect_module_sources DIRECTORY OUT_INTERFACES OUT_SOURCES)
  cmake_parse_arguments(PARSE_ARGV 3 arg "" "" "EXCLUDE")
  file(GLOB_RECURSE interfaces CONFIGURE_DEPENDS RELATIVE "${DIRECTORY}" "${DIRECTORY}/*.ixx")
  file(GLOB_RECURSE sources CONFIGURE_DEPENDS RELATIVE "${DIRECTORY}" "${DIRECTORY}/*.cpp")
  list(FILTER sources EXCLUDE REGEX "(^|/)main\\.cpp$")

  foreach(kind IN ITEMS interfaces sources)
    set(kept "")
    foreach(file IN LISTS ${kind})
      set(excluded FALSE)
      foreach(subdirectory IN LISTS arg_EXCLUDE)
        string(FIND "${file}" "${subdirectory}/" position)
        if(position EQUAL 0)
          set(excluded TRUE)
          break()
        endif()
      endforeach()
      if(NOT excluded)
        list(APPEND kept "${DIRECTORY}/${file}")
      endif()
    endforeach()
    set(${kind} "${kept}")
  endforeach()

  set(${OUT_INTERFACES} "${interfaces}" PARENT_SCOPE)
  set(${OUT_SOURCES} "${sources}" PARENT_SCOPE)
endfunction()
