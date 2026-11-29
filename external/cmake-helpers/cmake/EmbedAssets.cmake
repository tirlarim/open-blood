# cmake/EmbedAssets.cmake
#
# embed_binary_assets(<OUT_SOURCES> <ASSET_ROOT> <FILES...>)
#   - embeds each FILE as a generated .cpp: xxd -i on Apple, a CMake-written
#     array with MSVC, #embed elsewhere
#   - records (relative path, sanitized name) into a global property
#
# generate_embedded_asset_index(<OUT_HEADER> <OUT_SOURCE> <ASSET_ROOT>)
#   - generates EmbeddedAssets.generated.hpp/.cpp style files
#   - OUT_HEADER / OUT_SOURCE get full paths to generated files

set(_embed_asset_source_script "${CMAKE_CURRENT_LIST_DIR}/EmbedAssetSource.cmake")

function(embed_binary_assets OUT_SOURCES ASSET_ROOT)
  set(_out_sources "")
  set(_embed_dir "${CMAKE_CURRENT_BINARY_DIR}/embedded")
  file(MAKE_DIRECTORY "${_embed_dir}")

  foreach(_src IN LISTS ARGN)
    if(NOT EXISTS "${_src}")
      message(FATAL_ERROR "embed_binary_assets: asset file does not exist: ${_src}")
    endif()

    # Logical path: path under asset root (e.g. numbers/1.mp3, special/alarm-clock.wav)
    file(RELATIVE_PATH _rel "${ASSET_ROOT}" "${_src}")

    # Sanitized for filenames / symbols
    set(_rel_sanitized "${_rel}")
    string(REPLACE "/" "_"  _rel_sanitized "${_rel_sanitized}")
    string(REPLACE "." "_"  _rel_sanitized "${_rel_sanitized}")
    string(REPLACE " " "_"  _rel_sanitized "${_rel_sanitized}")
    string(REPLACE "-" "_"  _rel_sanitized "${_rel_sanitized}")

    # Remember mapping for index generation: "<rel>|<sanitized>"
    set(_entry "${_rel}|${_rel_sanitized}")
    set_property(GLOBAL APPEND PROPERTY TLR_EMBED_ASSET_ENTRIES "${_entry}")

    if(APPLE)
      # ---------- APPLE: xxd -i → .cpp ----------
      find_program(XXD_EXECUTABLE xxd)
      if(NOT XXD_EXECUTABLE)
        message(FATAL_ERROR
            "embed_binary_assets: xxd not found (required on Apple to embed assets). "
            "Install via 'brew install xxd' or ensure Vim's xxd is in PATH."
        )
      endif()

      set(_cpp_file "${_embed_dir}/${_rel_sanitized}.cpp")
      set(_sym_name "embedded_${_rel_sanitized}")

      add_custom_command(
          OUTPUT "${_cpp_file}"
          COMMAND "${XXD_EXECUTABLE}" -i -n "${_sym_name}" "${_src}" > "${_cpp_file}"
          DEPENDS "${_src}"
          COMMENT "Embedding asset (C array via xxd): ${_src}"
          VERBATIM
      )

      list(APPEND _out_sources "${_cpp_file}")
    elseif(MSVC)
      # ---------- MSVC: no #embed, so CMake writes the xxd -i array → .cpp ----------
      set(_cpp_file "${_embed_dir}/${_rel_sanitized}.cpp")
      add_custom_command(
          OUTPUT "${_cpp_file}"
          COMMAND "${CMAKE_COMMAND}" "-DINPUT=${_src}" "-DOUTPUT=${_cpp_file}"
                  "-DSYMBOL=embedded_${_rel_sanitized}" -P "${_embed_asset_source_script}"
          DEPENDS "${_src}" "${_embed_asset_source_script}"
          COMMENT "Embedding asset (C array via CMake): ${_src}"
          VERBATIM
      )
      list(APPEND _out_sources "${_cpp_file}")
    else()
      # ---------- Other platforms: #embed → .cpp ----------
      # Clang 19 and GCC 15 support #embed. The generated array matches the
      # symbols that xxd -i emits on Apple.
      set(_cpp_file "${_embed_dir}/${_rel_sanitized}.cpp")
      set(_sym_name "embedded_${_rel_sanitized}")
      string(CONCAT _embed_source
          "// Auto-generated. Do not edit.\n"
          "#if defined(__clang__)\n"
          "#pragma clang diagnostic ignored \"-Wunknown-warning-option\"\n"
          "#pragma clang diagnostic ignored \"-Wc23-extensions\"\n"
          "#pragma clang diagnostic ignored \"-Wc++26-extensions\"\n"
          "#endif\n"
          "unsigned char ${_sym_name}[] = {\n"
          "#embed \"${_src}\"\n"
          "};\n"
          "unsigned int ${_sym_name}_len = sizeof(${_sym_name});\n")
      file(CONFIGURE OUTPUT "${_cpp_file}" CONTENT "${_embed_source}" @ONLY)
      # The compiler reads the asset itself, so rebuild the source when it changes.
      set_source_files_properties("${_cpp_file}" PROPERTIES OBJECT_DEPENDS "${_src}")

      list(APPEND _out_sources "${_cpp_file}")
    endif()
  endforeach()

  set(${OUT_SOURCES} "${_out_sources}" PARENT_SCOPE)
endfunction()


function(generate_embedded_asset_index OUT_HEADER OUT_SOURCE ASSET_ROOT)
  get_property(_entries GLOBAL PROPERTY TLR_EMBED_ASSET_ENTRIES)
  if(NOT _entries)
    message(FATAL_ERROR
        "generate_embedded_asset_index: no assets recorded. "
        "Call embed_binary_assets() first."
    )
  endif()

  set(_embedded_assets_class_dir "${CMAKE_CURRENT_BINARY_DIR}/generated")
  file(MAKE_DIRECTORY "${_embedded_assets_class_dir}")
  set(_hdr "${_embedded_assets_class_dir}/EmbeddedAssets.generated.hpp")
  set(_src "${_embedded_assets_class_dir}/EmbeddedAssets.generated.cpp")

  # ---------- Header ----------
  file(WRITE "${_hdr}" "/// Auto-generated. Do not edit.\n")
  file(APPEND "${_hdr}" "#pragma once\n\n")
  file(APPEND "${_hdr}" "#include <cstddef>\n")
  file(APPEND "${_hdr}" "#include <span>\n")
  file(APPEND "${_hdr}" "#include <string_view>\n\n")
  file(APPEND "${_hdr}" "namespace embedded {\n\n")
  file(APPEND "${_hdr}" "std::span<const std::byte> getAsset(std::string_view name);\n")
  file(APPEND "${_hdr}" "std::span<const std::byte> tryGetAsset(std::string_view name);\n")
  file(APPEND "${_hdr}" "bool hasAsset(std::string_view name);\n\n")
  file(APPEND "${_hdr}" "} // namespace embedded\n")

  # ---------- Source ----------
  file(WRITE "${_src}" "/// Auto-generated. Do not edit.\n")
  file(APPEND "${_src}" "#include \"EmbeddedAssets.generated.hpp\"\n\n")
  file(APPEND "${_src}" "#include <array>\n")
  file(APPEND "${_src}" "#include <stdexcept>\n")
  file(APPEND "${_src}" "#include <string>\n\n")

  # Declarations for each embedded symbol
  foreach(_entry IN LISTS _entries)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _rel)
    list(GET _parts 1 _san)

    file(APPEND "${_src}"
        "extern unsigned char embedded_${_san}[];\n"
    )
    file(APPEND "${_src}"
        "extern unsigned int embedded_${_san}_len;\n"
    )
  endforeach()

  file(APPEND "${_src}" "\nstruct AssetEntry {\n")
  file(APPEND "${_src}" "    std::string_view name;\n")
  file(APPEND "${_src}" "    const std::byte* data;\n")
  file(APPEND "${_src}" "    std::size_t size;\n")
  file(APPEND "${_src}" "};\n\n")

  file(APPEND "${_src}" "static const std::array<AssetEntry, ")
  list(LENGTH _entries _count)
  file(APPEND "${_src}" "${_count}> g_assets = {\n")
  file(APPEND "${_src}" "    {\n")

  foreach(_entry IN LISTS _entries)
    string(REPLACE "|" ";" _parts "${_entry}")
    list(GET _parts 0 _rel)
    list(GET _parts 1 _san)

    set(_line
        "        { \"${_rel}\", reinterpret_cast<const std::byte*>(embedded_${_san}), "
    )
    file(APPEND "${_src}" "${_line}")
    file(APPEND "${_src}"
        "static_cast<std::size_t>(embedded_${_san}_len) },\n"
    )
  endforeach()

  file(APPEND "${_src}" "    }\n")
  file(APPEND "${_src}" "};\n\n")

  file(APPEND "${_src}" "std::span<const std::byte> embedded::tryGetAsset(std::string_view name) {\n")
  file(APPEND "${_src}" "    for (const auto& a : g_assets) {\n")
  file(APPEND "${_src}" "        if (a.name == name) return {a.data, a.size};\n")
  file(APPEND "${_src}" "    }\n")
  file(APPEND "${_src}" "    return {};\n")
  file(APPEND "${_src}" "}\n\n")

  file(APPEND "${_src}" "std::span<const std::byte> embedded::getAsset(std::string_view name) {\n")
  file(APPEND "${_src}" "    auto s = tryGetAsset(name);\n")
  file(APPEND "${_src}" "    if (!s.data()) {\n")
  file(APPEND "${_src}" "        throw std::runtime_error(\"Embedded asset not found: \" + std::string(name));\n")
  file(APPEND "${_src}" "    }\n")
  file(APPEND "${_src}" "    return s;\n")
  file(APPEND "${_src}" "}\n\n")

  file(APPEND "${_src}" "bool embedded::hasAsset(std::string_view name) {\n")
  file(APPEND "${_src}" "    return tryGetAsset(name).data() != nullptr;\n")
  file(APPEND "${_src}" "}\n\n")

  set(${OUT_HEADER} "${_hdr}" PARENT_SCOPE)
  set(${OUT_SOURCE} "${_src}" PARENT_SCOPE)
endfunction()
