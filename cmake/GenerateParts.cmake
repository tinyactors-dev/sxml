# Standalone CMake script wrapper around cmake/SxmlParts.cmake so tools such as
# tools/amalgamate.py generate the exact same part-registry translation units
# without duplicating CMake's logic in Python.
#
# Usage:
#   cmake -DSXML_SOURCE_DIR=<repo> -DSXML_OUTPUT_DIR=<dir> -P cmake/GenerateParts.cmake

cmake_minimum_required(VERSION 3.25)

if(NOT SXML_SOURCE_DIR OR NOT SXML_OUTPUT_DIR)
    message(FATAL_ERROR "Set -DSXML_SOURCE_DIR and -DSXML_OUTPUT_DIR")
endif()

file(MAKE_DIRECTORY "${SXML_OUTPUT_DIR}/generated")

include("${SXML_SOURCE_DIR}/cmake/SxmlParts.cmake")
sxml_generate_library_part_registry(
    "${SXML_SOURCE_DIR}/src"
    "${SXML_OUTPUT_DIR}/generated/function_library_parts.c"
    _lib_parts)
sxml_generate_evaluator_part_registry(
    "${SXML_SOURCE_DIR}/src"
    "${SXML_OUTPUT_DIR}/generated/evaluator_parts.c"
    _eval_parts)
sxml_generate_lowering_part_registry(
    "${SXML_SOURCE_DIR}/src"
    "${SXML_OUTPUT_DIR}/generated/lowering_parts.c"
    _lower_parts)
