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
    add_subdirectory(tests)
endif()
add_subdirectory(benchmarks EXCLUDE_FROM_ALL)
