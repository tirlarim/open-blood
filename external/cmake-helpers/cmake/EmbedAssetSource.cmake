# cmake -DINPUT=<file> -DOUTPUT=<file.cpp> -DSYMBOL=<name> -P EmbedAssetSource.cmake
#
# Writes the same array that `xxd -i -n <name>` emits, for compilers without
# #embed, such as MSVC.

file(READ "${INPUT}" _hex HEX)
string(LENGTH "${_hex}" _hex_length)
math(EXPR _size "${_hex_length} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," _bytes "${_hex}")
# CMake regular expressions have no {n} repetition, so spell out 16 bytes per line.
string(REPEAT "0x[0-9a-f][0-9a-f]," 16 _line)
string(REGEX REPLACE "(${_line})" "\\1\n" _bytes "${_bytes}")
if(_size EQUAL 0)
  # An empty array is ill-formed; the length still reports zero bytes.
  set(_bytes "0x00,")
endif()
file(WRITE "${OUTPUT}.tmp"
    "// Auto-generated. Do not edit.\n"
    "unsigned char ${SYMBOL}[] = {\n${_bytes}\n};\n"
    "unsigned int ${SYMBOL}_len = ${_size};\n")
file(COPY_FILE "${OUTPUT}.tmp" "${OUTPUT}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUTPUT}.tmp")
