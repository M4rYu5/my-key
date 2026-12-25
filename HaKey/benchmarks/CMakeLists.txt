set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_custom_target(HaKeyBenchmarks)

function(add_hakey_benchmark target)
    add_executable(${target} ${target}.cpp)
    target_link_libraries(${target} PRIVATE HaKeyModules)
    add_dependencies(HaKeyBenchmarks ${target})
endfunction()

add_hakey_benchmark(KeyBenchmarks)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    add_hakey_benchmark(LinuxOutputBenchmarks)
endif()
