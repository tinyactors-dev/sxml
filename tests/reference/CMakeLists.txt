# sxml-function-registry (tests/reference/function_registry.c): writes every
# registered function as XML for the website's function reference
# (tools/reference/build.py). A developer tool that reads internal headers.
add_executable(sxml_function_registry function_registry.c)
set_target_properties(sxml_function_registry PROPERTIES OUTPUT_NAME sxml-function-registry)
target_link_libraries(sxml_function_registry PRIVATE sxml sxml_tree_sitter)
if(TARGET sxml_mpdecimal)
    target_link_libraries(sxml_function_registry PRIVATE sxml_mpdecimal)
endif()
target_include_directories(sxml_function_registry PRIVATE "${PROJECT_SOURCE_DIR}/src")
sxml_apply_project_flags(sxml_function_registry)
