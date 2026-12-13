# sxml_call, generated from api.xml's <core> (D342; call-generate.xq, kept
# fresh by host_api_check): a frame per function and one entry point,
# through which a binding that cannot call C directly calls core. tests/call_test.c
# drives it.
add_library(sxml_call STATIC sxml_call.c)
target_include_directories(sxml_call PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(sxml_call PUBLIC sxml)
sxml_apply_project_flags(sxml_call)
if(TARGET call_test)
    target_link_libraries(call_test PRIVATE sxml_call)
endif()

# Validate bindings/host/api.xml against api.xsd and C headers, and verify
# checked-in generated binding artifacts are fresh.
find_program(SXML_NODE_EXECUTABLE node)
if(SXML_BUILD_TESTS AND TARGET sxml_cli AND SXML_NODE_EXECUTABLE AND CMAKE_C_COMPILER_ID MATCHES "Clang")
    add_test(
        NAME host_api_check
        COMMAND "${SXML_NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/check-api.mjs"
            "--sxml=$<TARGET_FILE:sxml_cli>"
            "--clang=${CMAKE_C_COMPILER}"
    )
endif()
