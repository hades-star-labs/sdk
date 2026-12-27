# The hslabs SDK. Builds for Android arm64 (bionic), where the game's library runs: in this repository's build image
# (docker/build), or any toolchain for that target.
#
#   add_subdirectory(sdk) or FetchContent    then    target_link_libraries(app PRIVATE hslabs::sdk)
#   find_package(hslabs) after an install    the same target
#   any other build, or another language     libhslabs.so (hslabs::shared), with hslabs.h
#
# hslabs::sdk is the stable tier: hslabs.h and <hslabs/hslabs.hpp>. hslabs::sdk_unstable adds the unstable tier,
# <hslabs/unstable/...>: the game's internals, with no promise across releases or game builds. hslabs::in_process is
# the unstable tier's runtime layer alone, for a library inside the game's own process (game::Attach).
cmake_minimum_required(VERSION 3.24)
project(hslabs VERSION 0.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(HSLABS_TOOLS "Build hslabs-selfcheck" ${PROJECT_IS_TOP_LEVEL})
option(HSLABS_EXAMPLES "Build the examples" ${PROJECT_IS_TOP_LEVEL})
option(HSLABS_TESTS "Build the tests that need no game (ctest)" ${PROJECT_IS_TOP_LEVEL})
option(HSLABS_SHARED "Build libhslabs.so, the SDK as one shared library" ON)

find_package(OpenSSL REQUIRED COMPONENTS Crypto)

file(GLOB_RECURSE HSLABS_SOURCES CONFIGURE_DEPENDS src/*.cpp)
add_library(hslabs_objects STATIC ${HSLABS_SOURCES} third_party/and64inlinehook/And64InlineHook.cpp)
target_include_directories(hslabs_objects
    PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>
    PRIVATE third_party/and64inlinehook)
target_link_libraries(hslabs_objects PUBLIC OpenSSL::Crypto ${CMAKE_DL_LIBS})
target_compile_definitions(hslabs_objects PRIVATE HSLABS_UNSTABLE)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(hslabs_objects PRIVATE -Wall -Wextra -Wno-unused-parameter)
    # Third-party code builds as published, without the warnings.
    set_source_files_properties(third_party/and64inlinehook/And64InlineHook.cpp PROPERTIES COMPILE_OPTIONS -w)
endif()

# A program takes every object: the game's library finds Android's log functions in the program (-rdynamic), and
# nothing in the program names them.
add_library(hslabs INTERFACE)
target_link_libraries(hslabs INTERFACE "$<LINK_LIBRARY:WHOLE_ARCHIVE,hslabs_objects>")
target_link_options(hslabs INTERFACE -rdynamic)
add_library(hslabs::sdk ALIAS hslabs)
set_target_properties(hslabs PROPERTIES EXPORT_NAME sdk)

# libhslabs.so: the same, as one shared library, linked as any other (-lhslabs) with none of the flags above: the
# library itself gives the game's library Android's log functions. For C, and for bindings in other languages.
if(HSLABS_SHARED)
    file(WRITE ${PROJECT_BINARY_DIR}/hslabs_shared.cpp "// libhslabs.so is the whole of hslabs_objects.\n")
    add_library(hslabs_shared SHARED ${PROJECT_BINARY_DIR}/hslabs_shared.cpp)
    target_link_libraries(hslabs_shared PRIVATE "$<LINK_LIBRARY:WHOLE_ARCHIVE,hslabs_objects>")
    target_link_options(hslabs_shared PRIVATE -Wl,--no-undefined)
    target_include_directories(hslabs_shared
        PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>)
    set_target_properties(hslabs_shared PROPERTIES OUTPUT_NAME hslabs EXPORT_NAME shared)
    add_library(hslabs::shared ALIAS hslabs_shared)
endif()

add_library(hslabs_unstable INTERFACE)
target_link_libraries(hslabs_unstable INTERFACE hslabs)
target_compile_definitions(hslabs_unstable INTERFACE HSLABS_UNSTABLE)
add_library(hslabs::sdk_unstable ALIAS hslabs_unstable)
set_target_properties(hslabs_unstable PROPERTIES EXPORT_NAME sdk_unstable)

# hslabs::in_process: the runtime layer alone (<hslabs/unstable/game.hpp>), for a library loaded into the game's own
# process that attaches to the game's library there (game::Attach), such as a mod. It has none of the client, and no
# stand-in for Android's log, which the app has; its symbols stay hidden in the library that links it.
file(GLOB HSLABS_RUNTIME_SOURCES CONFIGURE_DEPENDS src/runtime/*.cpp)
list(FILTER HSLABS_RUNTIME_SOURCES EXCLUDE REGEX "android_log\\.cpp$")
add_library(hslabs_in_process STATIC ${HSLABS_RUNTIME_SOURCES} third_party/and64inlinehook/And64InlineHook.cpp)
target_include_directories(hslabs_in_process
    PUBLIC $<BUILD_INTERFACE:${PROJECT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:include>
    PRIVATE third_party/and64inlinehook)
target_compile_definitions(hslabs_in_process PUBLIC HSLABS_UNSTABLE)
target_link_libraries(hslabs_in_process PUBLIC ${CMAKE_DL_LIBS})
set_target_properties(hslabs_in_process PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON
    EXPORT_NAME in_process)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(hslabs_in_process PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
add_library(hslabs::in_process ALIAS hslabs_in_process)

if(HSLABS_TOOLS)
    add_executable(hslabs-selfcheck tools/selfcheck/hslabs_selfcheck.cpp)
    target_link_libraries(hslabs-selfcheck PRIVATE hslabs::sdk_unstable)
endif()

if(HSLABS_EXAMPLES)
    foreach(example link_device export_account print_star move_ship record_messages)
        add_executable(${example} examples/${example}.c)
        set_target_properties(${example} PROPERTIES LINKER_LANGUAGE CXX)
        target_link_libraries(${example} PRIVATE hslabs::sdk)
        target_compile_options(${example} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
    foreach(example star_summary plan_upkeep forecast_scan rebuild_recording export_message)
        add_executable(${example} examples/${example}.cpp)
        target_link_libraries(${example} PRIVATE hslabs::sdk)
        target_compile_options(${example} PRIVATE -Wall -Wextra -Wpedantic)
    endforeach()
endif()

if(HSLABS_TESTS)
    enable_testing()
    file(WRITE ${PROJECT_BINARY_DIR}/hslabs_tests_main.cpp
        "#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN\n#include <doctest.h>\n")
    file(GLOB HSLABS_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
    add_executable(hslabs-tests ${HSLABS_TEST_SOURCES} ${PROJECT_BINARY_DIR}/hslabs_tests_main.cpp)
    target_include_directories(hslabs-tests SYSTEM PRIVATE third_party/doctest)
    target_compile_definitions(hslabs-tests PRIVATE DOCTEST_CONFIG_NO_POSIX_SIGNALS)
    target_link_libraries(hslabs-tests PRIVATE hslabs::sdk)
    target_compile_options(hslabs-tests PRIVATE -Wall -Wextra)
    add_test(NAME hslabs-tests COMMAND hslabs-tests)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
install(TARGETS hslabs hslabs_unstable hslabs_objects hslabs_in_process EXPORT hslabsTargets)
if(HSLABS_SHARED)
    install(TARGETS hslabs_shared EXPORT hslabsTargets)
endif()
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT hslabsTargets NAMESPACE hslabs:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/hslabs)
file(WRITE ${PROJECT_BINARY_DIR}/hslabsConfig.cmake.in
    "@PACKAGE_INIT@\ninclude(CMakeFindDependencyMacro)\nfind_dependency(OpenSSL COMPONENTS Crypto)\n"
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/hslabsTargets.cmake\")\n")
configure_package_config_file(${PROJECT_BINARY_DIR}/hslabsConfig.cmake.in ${PROJECT_BINARY_DIR}/hslabsConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/hslabs)
write_basic_package_version_file(${PROJECT_BINARY_DIR}/hslabsConfigVersion.cmake COMPATIBILITY SameMinorVersion)
install(FILES ${PROJECT_BINARY_DIR}/hslabsConfig.cmake ${PROJECT_BINARY_DIR}/hslabsConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/hslabs)
