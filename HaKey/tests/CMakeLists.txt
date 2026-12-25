# Keep executables next to HaKey for existing launch configurations.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

function(add_hakey_tests target)
    set(declarations "")
    set(cases "")
    foreach(file IN LISTS ARGN)
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/${file}")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
        string(REGEX REPLACE "Tests[.]cpp$" "" group "${file}")

        # Each top-level void Name() is a case. Keep its source location for editors.
        file(STRINGS "${source}" lines)
        set(line_number 0)
        foreach(line IN LISTS lines)
            math(EXPR line_number "${line_number} + 1")
            if(line MATCHES "^void ([A-Za-z_][A-Za-z0-9_]*)[(][)]$")
                set(case "${CMAKE_MATCH_1}")
                string(APPEND declarations "void ${case}();\n")
                string(APPEND cases "    {\"${case}\", ${case}},\n")
                add_test(NAME ${case} COMMAND ${target} ${case})
                set_tests_properties(${case} PROPERTIES
                    LABELS "${group}"
                    DEF_SOURCE_LINE "${source}:${line_number}")
            endif()
        endforeach()
    endforeach()

    set(runner "${CMAKE_CURRENT_BINARY_DIR}/${target}Main.cpp")
    configure_file(TestMain.cpp.in "${runner}" @ONLY)
    add_executable(${target} ${ARGN} "${runner}")
    target_link_libraries(${target} PRIVATE HaKeyModules)
endfunction()

set(system_tests InjectionTests.cpp)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(APPEND system_tests LinuxTests.cpp)
elseif(WIN32)
    add_hakey_tests(WindowsTests WindowsTests.cpp)
endif()

add_hakey_tests(KeyTests KeyOutputTests.cpp HotKeyTests.cpp HotstringTests.cpp RecoveryTests.cpp)
add_hakey_tests(SystemTests ${system_tests})
