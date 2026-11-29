cmake_minimum_required(VERSION 3.20)
project(SnowRunnerOfflineMinimap LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/SnowLoader/CMakeLists.txt")
    message(FATAL_ERROR "Third-party sources are missing. Copy them from snowrunner-factory-intel/third_party.")
endif()

add_subdirectory(third_party/SnowLoader snowloader_build)

add_library(minimap_asi SHARED
    src/minimap_host.cpp
    src/MemoryScan.cpp
    src/OffsetScanner.cpp
    src/TextureLoader.cpp
)

target_include_directories(minimap_asi PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui/backends"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/minhook/include"
)

target_link_libraries(minimap_asi PRIVATE
    snowloader_core
    imgui
    minhook
    d3d11
    dxgi
    windowscodecs
    Psapi
    user32
    kernel32
)

if(MSVC)
    target_compile_options(minimap_asi PRIVATE /W4 /Ox)
    target_link_options(minimap_asi PRIVATE /DELAYLOAD:imgui.dll)
    target_link_libraries(minimap_asi PRIVATE delayimp)
endif()

set_target_properties(minimap_asi PROPERTIES
    OUTPUT_NAME "SnowLoader"
    SUFFIX ".asi"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/dist"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/dist"
)

add_executable(minimap_launcher WIN32 src/launcher.cpp)
target_link_libraries(minimap_launcher PRIVATE kernel32 user32 shell32)
set_target_properties(minimap_launcher PROPERTIES
    OUTPUT_NAME "MiniMapLauncher"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/dist"
)

if(WIN32)
    add_custom_command(TARGET minimap_asi POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/dist/SnowLoader"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:imgui>" "${CMAKE_BINARY_DIR}/dist/SnowLoader/imgui.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/assets/SnowLoader/DejaVuSans.ttf" "${CMAKE_BINARY_DIR}/dist/SnowLoader/DejaVuSans.ttf"
        COMMENT "Preparing MiniMap runtime folder"
    )
endif()
