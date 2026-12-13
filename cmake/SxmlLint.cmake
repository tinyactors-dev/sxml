# Lint gates (docs/C_GUIDELINES.md, "Enforcement"; docs/DECISIONS.md, D17).
#
# Every test run of the debug preset checks them: they are ctest tests with
# the label `lint`, and a missing tool fails its test instead of skipping it.
# SXML_LINT (on with the tests) adds them; the release, wasm, fuzz, msvc and
# Android presets turn it off, since they would lint the same sources again.
#
#   lint/ast-grep-rules        each rule in tools/ast-grep/ fires on its bad
#                              examples and not on its good ones.
#   lint/ast-grep              the rules over include/, src/, tests/ (with the
#                              benchmarks), apps/ and bindings/.
#   lint/clang-tidy/<file>     clang-tidy with .clang-tidy over one translation
#                              unit of the compile database: src/, tests/, apps/,
#                              bindings/, and one generated unit per public header.
#   lint/call-cycles           no call-graph cycle in src/ and apps/, also across
#                              files (D71).
#
# The benchmarks under tests/bench/ build as projects of their own, so they
# are not in the compile database: ast-grep checks them, clang-tidy does not.
# Third-party and generated grammar code is never linted (D12).

option(SXML_LINT "Run the lint gates as ctest tests" ${SXML_BUILD_TESTS})
if(NOT SXML_BUILD_TESTS OR NOT SXML_LINT)
    return()
endif()

find_program(SXML_CLANG_TIDY NAMES clang-tidy-22 clang-tidy)
find_program(SXML_AST_GREP_EXECUTABLE ast-grep
    HINTS "${PROJECT_SOURCE_DIR}/tools/node_modules/.bin")
find_package(Python3 COMPONENTS Interpreter)

file(GLOB_RECURSE SXML_LINT_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/src/*.c"
    "${PROJECT_SOURCE_DIR}/tests/*.c"
    "${PROJECT_SOURCE_DIR}/bindings/*.c")
list(FILTER SXML_LINT_SOURCES EXCLUDE REGEX "^${PROJECT_SOURCE_DIR}/tests/bench/")
if(SXML_BUILD_APPS)
    file(GLOB_RECURSE SXML_LINT_APP_SOURCES CONFIGURE_DEPENDS
        "${PROJECT_SOURCE_DIR}/apps/*.c")
    list(APPEND SXML_LINT_SOURCES ${SXML_LINT_APP_SOURCES})
endif()
# The Kotlin JNI natives compile only where JNI's headers were found
# (bindings/kotlin/CMakeLists.txt).
if(NOT TARGET sxml_kotlin)
    list(FILTER SXML_LINT_SOURCES EXCLUDE REGEX "/bindings/kotlin/")
endif()
list(APPEND SXML_LINT_SOURCES ${SXML_HEADER_CHECK_SOURCES})

function(sxml_add_missing_tool_test name message)
    add_test(NAME "${name}" COMMAND "${CMAKE_COMMAND}" -E echo "${message}")
    set_tests_properties("${name}" PROPERTIES LABELS lint FAIL_REGULAR_EXPRESSION ".")
endfunction()

if(SXML_AST_GREP_EXECUTABLE)
    add_test(NAME lint/ast-grep-rules
        COMMAND "${SXML_AST_GREP_EXECUTABLE}" test
            --config "${PROJECT_SOURCE_DIR}/tools/ast-grep/sgconfig.yml"
            --skip-snapshot-tests
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    add_test(NAME lint/ast-grep
        COMMAND "${SXML_AST_GREP_EXECUTABLE}" scan
            --config "${PROJECT_SOURCE_DIR}/tools/ast-grep/sgconfig.yml"
            --error
            include src tests apps bindings
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(lint/ast-grep-rules lint/ast-grep PROPERTIES LABELS lint)
else()
    sxml_add_missing_tool_test(lint/ast-grep "ast-grep not found; run: npm ci --prefix tools")
endif()

if(SXML_CLANG_TIDY)
    # A clang-tidy from another LLVM installation than the compiler cannot
    # find the compiler's own headers (stddef.h, stdint.h) without its
    # resource directory.
    set(SXML_CLANG_TIDY_EXTRA_ARGUMENTS "")
    if(CMAKE_C_COMPILER_ID MATCHES "Clang")
        execute_process(COMMAND "${CMAKE_C_COMPILER}" -print-resource-dir
            OUTPUT_VARIABLE SXML_CLANG_RESOURCE_DIRECTORY
            OUTPUT_STRIP_TRAILING_WHITESPACE)
        set(SXML_CLANG_TIDY_EXTRA_ARGUMENTS
            "--extra-arg=-resource-dir=${SXML_CLANG_RESOURCE_DIRECTORY}")
    endif()
    foreach(source IN LISTS SXML_LINT_SOURCES)
        file(RELATIVE_PATH test_path "${PROJECT_SOURCE_DIR}" "${source}")
        if(test_path MATCHES "^\\.\\./")
            file(RELATIVE_PATH test_path "${PROJECT_BINARY_DIR}" "${source}")
        endif()
        add_test(NAME "lint/clang-tidy/${test_path}"
            COMMAND "${SXML_CLANG_TIDY}"
                -p "${PROJECT_BINARY_DIR}"
                --quiet
                "--config-file=${PROJECT_SOURCE_DIR}/.clang-tidy"
                ${SXML_CLANG_TIDY_EXTRA_ARGUMENTS}
                "${source}"
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        set_tests_properties("lint/clang-tidy/${test_path}" PROPERTIES LABELS lint)
    endforeach()
else()
    sxml_add_missing_tool_test(lint/clang-tidy "clang-tidy not found (the pinned conda:clang-tools in mise.toml)")
endif()

if(Python3_Interpreter_FOUND)
    add_test(NAME lint/call-cycles
        COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/check-call-cycles.py"
            "${PROJECT_BINARY_DIR}")
    set_tests_properties(lint/call-cycles PROPERTIES LABELS lint)
else()
    sxml_add_missing_tool_test(lint/call-cycles "python3 not found")
endif()
