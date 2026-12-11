cmake_minimum_required(VERSION 3.21)

project(INTEGRATEDBOW VERSION 1.5.1 LANGUAGES CXX)

if(DEFINED ENV{SKYRIM_MODS_FOLDER} AND IS_DIRECTORY "$ENV{SKYRIM_MODS_FOLDER}")
    set(OUTPUT_FOLDER "$ENV{SKYRIM_MODS_FOLDER}/${PROJECT_NAME}")
endif()

# CommonLibSSE NG: one DLL for Skyrim SE and AE, resolved at runtime. VR is not supported (the plugin refuses to load).
set(BUILD_TESTS OFF CACHE BOOL "Build CommonLibSSE NG unit tests" FORCE)
set(ENABLE_SKYRIM_SE ON CACHE BOOL "Support Skyrim SE in CommonLibSSE NG" FORCE)
set(ENABLE_SKYRIM_AE ON CACHE BOOL "Support Skyrim AE in CommonLibSSE NG" FORCE)
set(ENABLE_SKYRIM_VR OFF CACHE BOOL "Support Skyrim VR in CommonLibSSE NG" FORCE)

add_subdirectory(
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/CommonLibVR-ng
    ${CMAKE_BINARY_DIR}/_deps/CommonLibVR-ng-build
)

get_target_property(COMMONLIB_SRC_DIR CommonLibSSE SOURCE_DIR)
include(${COMMONLIB_SRC_DIR}/cmake/CommonLibSSE.cmake)

include(cmake/CollectFiles.cmake)
include(cmake/headerlist.cmake)
include(cmake/sourcelist.cmake)

add_commonlibsse_plugin(${PROJECT_NAME}
    NAME "INTEGRATEDBOW"
    AUTHOR "LoliManiaco"
    USE_ADDRESS_LIBRARY
    SOURCES ${headers} ${sources}
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/SKSEMenuFramework
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/DIII
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/Detours
        ${CMAKE_CURRENT_SOURCE_DIR}/extern/nanosvg
)

# Spec 005: the bow HUD draws through its own ImGui context (DX11 + Win32 bindings), like Integrated Magics.
find_package(imgui CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE imgui::imgui)

target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)

target_precompile_headers(${PROJECT_NAME} PRIVATE include/PCH.h)

# INTEGRATEDBOW_DEBUG enables the verbose BOW_DEBUG_LOG output (include/PCH.h): only in the debug build.
# Not named DEBUG: CommonLibSSE NG declares REX::DEBUG, which a DEBUG macro would break.
target_compile_definitions(${PROJECT_NAME} PRIVATE $<$<CONFIG:Debug>:INTEGRATEDBOW_DEBUG>)

include(cmake/detours.cmake)

if(DEFINED OUTPUT_FOLDER)
    set(DLL_FOLDER "${OUTPUT_FOLDER}/SKSE/Plugins")
    message(STATUS "SKSE plugin output folder: ${DLL_FOLDER}")
    add_custom_command(
        TARGET "${PROJECT_NAME}" POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${DLL_FOLDER}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:${PROJECT_NAME}>"
            "${DLL_FOLDER}/$<TARGET_FILE_NAME:${PROJECT_NAME}>"
        VERBATIM
    )
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        add_custom_command(
            TARGET "${PROJECT_NAME}" POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_PDB_FILE:${PROJECT_NAME}>"
                "${DLL_FOLDER}/$<TARGET_PDB_FILE_NAME:${PROJECT_NAME}>"
            VERBATIM
        )
    endif()
endif()
