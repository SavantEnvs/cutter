# Wrapper project: builds upstream Cutter (cutter_app, bundled rizin) unchanged via add_subdirectory,
# then the libFuzzer harnesses in this directory linked against the static cutter_app library,
# exactly as upstream's test/CMakeLists.txt links its QtTest binaries.
cmake_minimum_required(VERSION 3.16)
project(cutter_mayhem_fuzz CXX C)

get_filename_component(CUTTER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)
add_subdirectory("${CUTTER_ROOT}" cutter)
find_package(Qt6 COMPONENTS Widgets REQUIRED)

set(FUZZ_INCLUDES
    ${CUTTER_ROOT}/src
    ${CUTTER_ROOT}/src/common
    ${CUTTER_ROOT}/src/core
    ${CUTTER_ROOT}/src/widgets
)
set(FUZZ_ENGINE "-fsanitize=fuzzer" CACHE STRING "libFuzzer link flag")
set(STANDALONE_MAIN_OBJ "" CACHE FILEPATH "run-once driver object")

set(LSAN_OFF_SRC "${CMAKE_CURRENT_SOURCE_DIR}/../lsan_off.cc" CACHE FILEPATH "LSan-off hook")
add_library(lsan_off OBJECT ${LSAN_OFF_SRC})

function(cutter_fuzzer NAME)
    foreach(VARIANT fuzz standalone)
        if(VARIANT STREQUAL "fuzz")
            set(T ${NAME})
        else()
            set(T ${NAME}-standalone)
        endif()
        add_executable(${T} ${CMAKE_CURRENT_SOURCE_DIR}/${NAME}.cpp $<TARGET_OBJECTS:lsan_off>)
        target_include_directories(${T} PRIVATE ${FUZZ_INCLUDES})
        target_link_libraries(${T} PRIVATE cutter_app Qt6::Widgets)
        if(VARIANT STREQUAL "fuzz")
            target_link_options(${T} PRIVATE ${FUZZ_ENGINE})
        else()
            target_link_libraries(${T} PRIVATE ${STANDALONE_MAIN_OBJ})
        endif()
        set_target_properties(${T} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    endforeach()
endfunction()

cutter_fuzzer(fuzz_search)
cutter_fuzzer(fuzz_highlighter)
cutter_fuzzer(fuzz_loadfile)
