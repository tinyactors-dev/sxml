# The CLI framework and the sxml command-line program (docs/CLI.md, D44).
#
#   sxml_cli_framework  apps/cli_framework/: command tables, argument parsing,
#                       help, suggestions, output streams. Never touches stdio.
#   sxml_program        apps/sxml/ without main: the command table and the
#                       commands, linked by the executable and by tests.
#   sxml_cli            the executable, named "sxml" (main.c and the platform
#                       layer platform_stdio.c, platform_file_system.c,
#                       platform_file_writer.c and platform_library_loader.c).
#
# Application code: it links only the public library interface (include/sxml/)
# and never sees src/.

add_library(sxml_cli_framework STATIC
    cli_framework/cli_arguments.c
    cli_framework/cli_command.c
    cli_framework/cli_help.c
    cli_framework/cli_output.c
    cli_framework/cli_run.c
    cli_framework/cli_suggestion.c
)
target_include_directories(sxml_cli_framework PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/cli_framework")
target_link_libraries(sxml_cli_framework PUBLIC sxml)
sxml_apply_project_flags(sxml_cli_framework)

# The CLDR data the sxml command serves to the UCA collation feature
# (D213, D220) and the localization feature (D221): the CLDR root and the
# languages of D208 from the vendored CLDR subset, generated into the build
# directory. collation/root.xml is left out: its own types (search, eor,
# emoji) use rules sxml does not support.
set(SXML_CLDR_DATA_DIRECTORY "${PROJECT_SOURCE_DIR}/third_party/cldr/common")
set(SXML_CLDR_DATA_PATHS
    uca/allkeys_CLDR.txt
    collation/de.xml collation/de_AT.xml collation/en.xml collation/en_US.xml
    collation/en_US_POSIX.xml collation/es.xml collation/fr.xml collation/fr_CA.xml
    collation/it.xml collation/nl.xml
    main/root.xml main/de.xml main/de_AT.xml main/en.xml main/es.xml main/fr.xml
    main/it.xml main/nl.xml
    rbnf/de.xml rbnf/en.xml rbnf/es.xml rbnf/fr.xml rbnf/it.xml rbnf/nl.xml
    supplemental/supplementalData.xml supplemental/ordinals.xml)
set(SXML_CLDR_DATA_INPUTS "")
set(SXML_CLDR_DATA_FILES "")
foreach(cldr_path IN LISTS SXML_CLDR_DATA_PATHS)
    if(NOT SXML_CLDR_DATA_INPUTS STREQUAL "")
        string(APPEND SXML_CLDR_DATA_INPUTS "|")
    endif()
    string(APPEND SXML_CLDR_DATA_INPUTS "${cldr_path}=${SXML_CLDR_DATA_DIRECTORY}/${cldr_path}")
    list(APPEND SXML_CLDR_DATA_FILES "${SXML_CLDR_DATA_DIRECTORY}/${cldr_path}")
endforeach()
set(SXML_CLDR_DATA_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/sxml_cldr_data.c")
add_custom_command(
    OUTPUT "${SXML_CLDR_DATA_SOURCE}"
    COMMAND "${CMAKE_COMMAND}" "-DINPUTS=${SXML_CLDR_DATA_INPUTS}"
        "-DOUTPUT=${SXML_CLDR_DATA_SOURCE}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/sxml/embed-cldr-data.cmake"
    DEPENDS ${SXML_CLDR_DATA_FILES} "${CMAKE_CURRENT_SOURCE_DIR}/sxml/embed-cldr-data.cmake"
    COMMENT "Embedding the CLDR data for the sxml command"
    VERBATIM)

add_library(sxml_program STATIC
    "${SXML_CLDR_DATA_SOURCE}"
    sxml/code_languages.c
    sxml/command_bundle.c
    sxml/command_check.c
    sxml/command_compile.c
    sxml/command_decode.c
    sxml/command_encode.c
    sxml/command_run.c
    sxml/command_serialize.c
    sxml/command_transform.c
    sxml/command_validate.c
    sxml/command_version.c
    sxml/command_xpath.c
    sxml/command_xquery.c
    sxml/program.c
    sxml/query_collection.c
    sxml/query_command.c
    sxml/query_exi.c
)
target_include_directories(sxml_program PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/sxml")
target_link_libraries(sxml_program PUBLIC sxml_cli_framework)
sxml_apply_project_flags(sxml_program)

add_library(sxml_platform STATIC
    sxml/platform_stdio.c
    sxml/platform_file_system.c
    sxml/platform_file_writer.c
    sxml/platform_library_loader.c
)
target_include_directories(sxml_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/sxml")
target_link_libraries(sxml_platform PUBLIC sxml_cli_framework)
sxml_apply_project_flags(sxml_platform)

add_library(sxml_embedded_app STATIC
    sxml/embedded_bundle_main.c
)
target_include_directories(sxml_embedded_app PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/sxml")
target_link_libraries(sxml_embedded_app PUBLIC sxml_program sxml_platform)
sxml_apply_project_flags(sxml_embedded_app)

add_executable(sxml_cli
    sxml/main.c
)
target_link_libraries(sxml_cli PRIVATE sxml_program sxml_platform ${CMAKE_DL_LIBS})
set_target_properties(sxml_cli PROPERTIES OUTPUT_NAME sxml)
sxml_apply_project_flags(sxml_cli)

# Standalone C/native executable SDK (`sxml bundle --format=exe`, docs/BUNDLES.md):
# stages headers plus two merged static archives beside the build tree:
#   sdk/lib/libsxml_vm.a    minimal VM + optional features (unused features and
#                           parser grammars are dead-stripped by the linker)
#   sdk/lib/libsxml_full.a  full SXML engine, compilers, and CLI (--embed-sxml)
if(NOT CMAKE_CROSSCOMPILING AND NOT WIN32 AND NOT SXML_BUILD_SHARED)
    function(sxml_merge_static_archive target_name output_file)
        set(pending ${ARGN})
        set(archives "")
        while(pending)
            list(POP_FRONT pending current_target)
            if(NOT TARGET "${current_target}" OR current_target IN_LIST archives)
                continue()
            endif()
            get_target_property(target_type "${current_target}" TYPE)
            if(NOT target_type STREQUAL "STATIC_LIBRARY")
                continue()
            endif()
            list(APPEND archives "${current_target}")
            foreach(prop LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
                get_target_property(links "${current_target}" ${prop})
                if(links)
                    foreach(link_item IN LISTS links)
                        string(REGEX REPLACE "^\\$<LINK_ONLY:(.*)>$" "\\1" link_item "${link_item}")
                        list(APPEND pending "${link_item}")
                    endforeach()
                endif()
            endforeach()
        endwhile()

        get_filename_component(output_dir "${output_file}" DIRECTORY)
        set(archive_files "")
        foreach(arch IN LISTS archives)
            list(APPEND archive_files "$<TARGET_FILE:${arch}>")
        endforeach()
        if(APPLE)
            add_custom_command(
                OUTPUT "${output_file}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}"
                COMMAND "${CMAKE_COMMAND}" -E rm -f "${output_file}"
                COMMAND libtool -static -o "${output_file}" ${archive_files}
                DEPENDS ${archives} ${archive_files}
                COMMENT "Merging static archive ${output_file}"
                VERBATIM)
        else()
            set(mri_path "${CMAKE_CURRENT_BINARY_DIR}/${target_name}.mri")
            set(mri_content "create ${output_file}\n")
            foreach(arch IN LISTS archives)
                string(APPEND mri_content "addlib $<TARGET_FILE:${arch}>\n")
            endforeach()
            string(APPEND mri_content "save\nend\n")
            file(GENERATE OUTPUT "${mri_path}" CONTENT "${mri_content}")
            add_custom_command(
                OUTPUT "${output_file}"
                COMMAND "${CMAKE_COMMAND}" -E make_directory "${output_dir}"
                COMMAND "${CMAKE_COMMAND}" -E rm -f "${output_file}"
                COMMAND sh -c "\"${CMAKE_AR}\" -M < \"${mri_path}\""
                DEPENDS ${archives} ${archive_files} "${mri_path}"
                COMMENT "Merging static archive ${output_file}"
                VERBATIM)
        endif()
        add_custom_target("${target_name}" DEPENDS "${output_file}")
    endfunction()

    get_property(sxml_sdk_grammars GLOBAL PROPERTY SXML_GRAMMAR_LIBRARIES)
    set(sxml_sdk_dir "${CMAKE_BINARY_DIR}/sdk")
    set(sxml_sdk_vm_lib "${sxml_sdk_dir}/lib/libsxml_vm.a")
    set(sxml_sdk_full_lib "${sxml_sdk_dir}/lib/libsxml_full.a")
    sxml_merge_static_archive(sxml_sdk_vm "${sxml_sdk_vm_lib}" sxml ${sxml_sdk_grammars})
    sxml_merge_static_archive(sxml_sdk_full "${sxml_sdk_full_lib}"
        sxml_embedded_app sxml_program sxml_platform sxml_cli_framework sxml ${sxml_sdk_grammars})

    set(sxml_sdk_flags_content "")
    if(SXML_ENABLE_SANITIZERS)
        set(sxml_sdk_flags_content "-fsanitize=address,undefined\n")
    endif()
    file(WRITE "${sxml_sdk_dir}/sxml-sdk.flags" "${sxml_sdk_flags_content}")

    add_custom_target(sxml_sdk ALL
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${sxml_sdk_dir}/include/sxml"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory "${PROJECT_SOURCE_DIR}/include/sxml"
            "${sxml_sdk_dir}/include/sxml"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/sxml/sxml_embedded_app.h"
            "${sxml_sdk_dir}/include/sxml/embedded_app.h"
        DEPENDS sxml_sdk_vm sxml_sdk_full)
endif()

add_executable(sxml_osm_projection "${PROJECT_SOURCE_DIR}/examples/indexed-pages/osm-projection.c")
target_link_libraries(sxml_osm_projection PRIVATE sxml)
set_target_properties(sxml_osm_projection PROPERTIES OUTPUT_NAME sxml-osm-projection)
sxml_apply_project_flags(sxml_osm_projection)

add_executable(sxml_osm_query "${PROJECT_SOURCE_DIR}/examples/indexed-pages/osm-projection-query.c")
target_link_libraries(sxml_osm_query PRIVATE sxml)
set_target_properties(sxml_osm_query PROPERTIES OUTPUT_NAME sxml-osm-query)
sxml_apply_project_flags(sxml_osm_query)

# Tests of the framework and of the executable live in tests/cli/ so that the
# lint rules for tests apply to them; they are registered from here because
# they need these targets and the test runner from tests/.
if(SXML_BUILD_TESTS)
    add_subdirectory("${PROJECT_SOURCE_DIR}/tests/cli" "${PROJECT_BINARY_DIR}/tests/cli")
    # The spec (spec/README.md), run by this program: the articles check, the
    # pages under docs/ are what they generate, and their source form reads
    # back. A hand edit of either fails here, whatever made it. Native builds
    # with a shell only: tools/spec/spec is a bash script.
    if(NOT CMAKE_CROSSCOMPILING AND NOT WIN32)
        foreach(spec_command IN ITEMS check selftest)
            add_test(NAME spec/${spec_command} COMMAND "${PROJECT_SOURCE_DIR}/tools/spec/spec" ${spec_command})
            set_tests_properties(spec/${spec_command} PROPERTIES ENVIRONMENT "SXML=$<TARGET_FILE:sxml_cli>")
        endforeach()
    endif()
endif()
