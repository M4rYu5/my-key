cmake_minimum_required(VERSION 3.30)
project(HaKey LANGUAGES CXX)

# Enable Release IPO when supported unless the user or toolchain already configured it.
if(NOT DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE AND
   NOT DEFINED CMAKE_INTERPROCEDURAL_OPTIMIZATION)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT ipo_supported LANGUAGES CXX)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ${ipo_supported})
endif()

# The app, tests, and benchmarks share the same modules and platform definitions.
file(GLOB_RECURSE module_sources CONFIGURE_DEPENDS "key/*.cppm")
add_library(HaKeyModules STATIC)
target_sources(HaKeyModules PUBLIC FILE_SET CXX_MODULES FILES ${module_sources})
target_compile_features(HaKeyModules PUBLIC cxx_std_20)
target_compile_definitions(HaKeyModules PUBLIC
    $<$<PLATFORM_ID:Windows>:WINDOWS>
    $<$<PLATFORM_ID:Linux>:LINUX>
    $<$<PLATFORM_ID:Darwin>:MACOS>
)

add_executable(HaKey main.cpp)
target_link_libraries(HaKey PRIVATE HaKeyModules)

include(CTest)
if(BUILD_TESTING)
    function(add_hakey_tests target)
        # Regenerate the runner and CTest entries when the test source changes.
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/tests/${target}.cpp")
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")

        # Each top-level void Name() is a case. ARGN lists Linux-only cases.
        file(STRINGS "${source}" lines)
        set(line_number 0)
        set(declarations "")
        set(cases "")
        foreach(line IN LISTS lines)
            math(EXPR line_number "${line_number} + 1")
            if(line MATCHES "^void ([A-Za-z_][A-Za-z0-9_]*)[(][)]$")
                set(case "${CMAKE_MATCH_1}")
                if(case IN_LIST ARGN AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
                    continue()
                endif()
                string(APPEND declarations "void ${case}();\n")
                string(APPEND cases "    {\"${case}\", ${case}},\n")
                add_test(NAME ${case} COMMAND ${target} ${case})
                # Let editors link each case to its function in the original source.
                set_tests_properties(${case} PROPERTIES DEF_SOURCE_LINE "${source}:${line_number}")
            endif()
        endforeach()

        set(runner "${CMAKE_CURRENT_BINARY_DIR}/${target}Main.cpp")
        configure_file(tests/TestMain.cpp.in "${runner}" @ONLY)
        add_executable(${target} "${source}" "${runner}")
        target_link_libraries(${target} PRIVATE HaKeyModules)
    endfunction()

    add_hakey_tests(KeyTests DroppedInput UnmatchedRepeats)
    add_hakey_tests(SystemTests
        LinuxExtendedKeyCodes
        FailedDeviceSelection
        LinuxLockLedCapabilities
        LinuxLockLedReadFailure
        LinuxInputBatchBoundaries
        LinuxInputBatchRecovery
        LinuxInputBatchReadFailure
        LinuxShortWrite
        LinuxWriteFailure
    )
    if(WIN32)
        add_hakey_tests(WindowsTests)
    endif()
endif()

# Build benchmarks only when explicitly requested.
add_executable(KeyBenchmarks EXCLUDE_FROM_ALL benchmarks/KeyBenchmarks.cpp)
target_link_libraries(KeyBenchmarks PRIVATE HaKeyModules)
