cmake_minimum_required(VERSION 3.16)

project(ToyLibStudio)
set(GAME_TARGET GameApp)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ============================================================
# Project paths
# ============================================================

set(TOYLIB_PATH ToyLib)
set(TOYKIT_PATH ToyKit)
set(GAME_PATH   Game)
set(TOOLS_PATH  tools/Studio)

# ============================================================
# Windows / vcpkg settings
# ============================================================

if(WIN32)

    if(NOT DEFINED ENV{VCPKG_ROOT})
        message(FATAL_ERROR "環境変数 VCPKG_ROOT が設定されていません。vcpkg のインストール先を設定してください。")
    endif()

    file(TO_CMAKE_PATH "$ENV{VCPKG_ROOT}" VCPKG_ROOT)
    set(VCPKG_TRIPLET "x64-windows")

    set(
        VCPKG_INC_DIR
        "${VCPKG_ROOT}/installed/${VCPKG_TRIPLET}/include"
    )

    set(
        VCPKG_LIB_DIR
        "${VCPKG_ROOT}/installed/${VCPKG_TRIPLET}/lib"
    )

    set(
        VCPKG_BIN_DIR
        "${VCPKG_ROOT}/installed/${VCPKG_TRIPLET}/bin"
    )

endif()

# ============================================================
# OpenGL
# ============================================================

find_package(OpenGL REQUIRED)

# ============================================================
# Vulkan
# ============================================================

find_package(Vulkan REQUIRED)

# ============================================================
# Source files
# ============================================================

# ToyLib
file(
    GLOB_RECURSE TOYLIB_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/src/*.cpp"
)

# ToyKit
file(
    GLOB_RECURSE TOYKIT_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/${TOYKIT_PATH}/src/*.cpp"
)

# Game
file(
    GLOB_RECURSE GAME_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/${GAME_PATH}/*.cpp"
)

# Tools
file(
    GLOB_RECURSE TOOL_SOURCES
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/${TOOLS_PATH}/*.cpp"
)

include(cmake/GenerateGameFactories.cmake)
set(GAME_GENERATED_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated")
generate_game_factories(
    "${CMAKE_CURRENT_SOURCE_DIR}/${GAME_PATH}"
    "${CMAKE_CURRENT_SOURCE_DIR}/${TOOLS_PATH}"
    "${GAME_GENERATED_DIR}/GameFactories.h"
)

# ============================================================
# GLAD
# ============================================================

add_library(
    glad
    STATIC
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/External/glad/src/glad.c"
)

target_include_directories(
    glad
    PUBLIC
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/External/glad/include"
)

# ============================================================
# stb_vorbis
# ============================================================

add_library(
    stb_vorbis
    STATIC
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/External/stb_vorbis.c"
)

# ============================================================
# Dear ImGui (ランチャーと Scene Viewer 用)
# ============================================================

set(IMGUI_DIR "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/External/imgui")
set(
    IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_vulkan.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdl3.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdlrenderer3.cpp"
    "${IMGUI_DIR}/misc/cpp/imgui_stdlib.cpp"
)

# ============================================================
# エンジンとキットの公開ヘッダーは依存先から利用側へだけ伝える。
# ============================================================

option(BUILD_TESTING "Build regression tests" OFF)
set(GAME_MAIN "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/src/Engine/Core/main.cpp")
list(REMOVE_ITEM TOYLIB_SOURCES "${GAME_MAIN}")
add_library(ToyLib STATIC ${TOYLIB_SOURCES} ${IMGUI_SOURCES})
add_library(ToyKit STATIC ${TOYKIT_SOURCES})
target_include_directories(ToyKit PUBLIC "${CMAKE_SOURCE_DIR}/${TOYKIT_PATH}/include")
target_link_libraries(ToyKit PUBLIC ToyLib)

# 登録用の翻訳単位も必ずリンクし、テストとゲームで共有する。
add_library(GameObjects OBJECT ${GAME_SOURCES} ${TOOL_SOURCES})
add_executable(${GAME_TARGET} "${GAME_MAIN}")
target_link_libraries(${GAME_TARGET} PRIVATE GameObjects)

function(use_toylib_pch target)
    target_precompile_headers(${target} PRIVATE "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/include/ToyLib.h")
endfunction()
use_toylib_pch(ToyLib)
use_toylib_pch(ToyKit)
use_toylib_pch(GameObjects)

# ImGui は ToyLib に依存しないので対象外
set_source_files_properties(
    ${IMGUI_SOURCES}
    PROPERTIES
    SKIP_PRECOMPILE_HEADERS ON
)

# 開発中はソースのルートを作業ディレクトリにして起動し、設定やアセットを直接読み書きする
set_target_properties(
    ${GAME_TARGET}
    PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
)

# macOS: ランチャーのタイトルバーの設定 (Objective-C++)
if(APPLE)
    enable_language(OBJCXX)
    set(MAC_WINDOW_SOURCE "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/src/Engine/Launcher/MacWindow.mm")
    target_sources(ToyLib PRIVATE "${MAC_WINDOW_SOURCE}")
    set_source_files_properties("${MAC_WINDOW_SOURCE}" PROPERTIES COMPILE_OPTIONS "-fobjc-arc" SKIP_PRECOMPILE_HEADERS ON)
    target_link_libraries(ToyLib PRIVATE "-framework AppKit")
endif()

# ============================================================
# Include directories
# ============================================================

target_include_directories(
    ToyLib
    PUBLIC
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/include"
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/External"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
    "${IMGUI_DIR}/misc/cpp"
)
target_include_directories(
    GameObjects
    PUBLIC
    "${CMAKE_SOURCE_DIR}/${GAME_PATH}"
    "${CMAKE_SOURCE_DIR}/${TOOLS_PATH}"
    "${GAME_GENERATED_DIR}"
)

# ============================================================
# Linux SDL3 fallback
# ============================================================

option(
    TOYLIB_LINUX_USE_VENDORED_SDL3
    "Linux: use vendored SDL3 sources when system packages are not available"
    ON
)

set(
    TOYLIB_EXTERNAL_DIR
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/External"
    CACHE PATH
    "External dependencies root (ToyLib/External)"
)

set(
    TOYLIB_SDL3_SOURCE_DIR
    "${TOYLIB_EXTERNAL_DIR}/SDL3"
    CACHE PATH
    "Path to SDL3 source dir"
)

set(
    TOYLIB_SDL3_IMAGE_SOURCE_DIR
    "${TOYLIB_EXTERNAL_DIR}/SDL3_image"
    CACHE PATH
    "Path to SDL3_image source dir"
)

set(
    TOYLIB_SDL3_TTF_SOURCE_DIR
    "${TOYLIB_EXTERNAL_DIR}/SDL3_ttf"
    CACHE PATH
    "Path to SDL3_ttf source dir"
)

function(
    toy_linux_add_subdirectory_if_exists
    dir
    build_subdir
    out_var
)

    if(EXISTS "${dir}/CMakeLists.txt")

        add_subdirectory(
            "${dir}"
            "${build_subdir}"
            EXCLUDE_FROM_ALL
        )

        set(${out_var} TRUE PARENT_SCOPE)

    else()

        set(${out_var} FALSE PARENT_SCOPE)

    endif()

endfunction()

function(toy_linux_find_or_vendored_sdl3)

    # --------------------------------------------------------
    # SDL3
    # --------------------------------------------------------

    find_package(SDL3 QUIET CONFIG)

    if(NOT SDL3_FOUND AND TOYLIB_LINUX_USE_VENDORED_SDL3)

        message(
            STATUS
            "Linux: SDL3 not found. Falling back to vendored source: ${TOYLIB_SDL3_SOURCE_DIR}"
        )

        toy_linux_add_subdirectory_if_exists(
            "${TOYLIB_SDL3_SOURCE_DIR}"
            "${CMAKE_BINARY_DIR}/_deps/sdl3-build"
            _ok_sdl3
        )

        if(NOT _ok_sdl3 OR NOT TARGET SDL3::SDL3)

            message(
                FATAL_ERROR
                "Linux: SDL3 not found.\n"
                "  - Install system package (e.g. libsdl3-dev) OR\n"
                "  - Put SDL3 sources at: ${TOYLIB_SDL3_SOURCE_DIR}\n"
                "  - Or set -DTOYLIB_LINUX_USE_VENDORED_SDL3=OFF."
            )

        endif()

    elseif(NOT SDL3_FOUND)

        message(
            FATAL_ERROR
            "Linux: SDL3 not found.\n"
            "Install system package or enable vendored SDL3."
        )

    endif()

    # --------------------------------------------------------
    # SDL3_image
    # --------------------------------------------------------

    find_package(SDL3_image QUIET CONFIG)

    if(
        NOT SDL3_image_FOUND
        AND TOYLIB_LINUX_USE_VENDORED_SDL3
    )

        message(
            STATUS
            "Linux: SDL3_image not found. Falling back to vendored source: ${TOYLIB_SDL3_IMAGE_SOURCE_DIR}"
        )

        set(
            SDLIMAGE_VENDORED
            ON
            CACHE BOOL
            "Use vendored dependencies for SDL3_image"
            FORCE
        )

        toy_linux_add_subdirectory_if_exists(
            "${TOYLIB_SDL3_IMAGE_SOURCE_DIR}"
            "${CMAKE_BINARY_DIR}/_deps/sdl3_image-build"
            _ok_sdl3_image
        )

        if(
            NOT _ok_sdl3_image
            OR NOT TARGET SDL3_image::SDL3_image
        )

            message(
                FATAL_ERROR
                "Linux: SDL3_image not found.\n"
                "  - Install system package OR\n"
                "  - Put SDL3_image sources at: ${TOYLIB_SDL3_IMAGE_SOURCE_DIR}"
            )

        endif()

    elseif(NOT SDL3_image_FOUND)

        message(
            FATAL_ERROR
            "Linux: SDL3_image not found."
        )

    endif()

    # --------------------------------------------------------
    # SDL3_ttf
    # --------------------------------------------------------

    find_package(SDL3_ttf QUIET CONFIG)

    if(
        NOT SDL3_ttf_FOUND
        AND TOYLIB_LINUX_USE_VENDORED_SDL3
    )

        message(
            STATUS
            "Linux: SDL3_ttf not found. Falling back to vendored source: ${TOYLIB_SDL3_TTF_SOURCE_DIR}"
        )

        set(
            SDLTTF_VENDORED
            ON
            CACHE BOOL
            "Use vendored dependencies for SDL3_ttf"
            FORCE
        )

        toy_linux_add_subdirectory_if_exists(
            "${TOYLIB_SDL3_TTF_SOURCE_DIR}"
            "${CMAKE_BINARY_DIR}/_deps/sdl3_ttf-build"
            _ok_sdl3_ttf
        )

        if(
            NOT _ok_sdl3_ttf
            OR NOT TARGET SDL3_ttf::SDL3_ttf
        )

            message(
                FATAL_ERROR
                "Linux: SDL3_ttf not found.\n"
                "  - Install system package OR\n"
                "  - Put SDL3_ttf sources at: ${TOYLIB_SDL3_TTF_SOURCE_DIR}"
            )

        endif()

    elseif(NOT SDL3_ttf_FOUND)

        message(
            FATAL_ERROR
            "Linux: SDL3_ttf not found."
        )

    endif()

endfunction()

# ============================================================
# Platform settings
# ============================================================

if(WIN32)

    # ========================================================
    # Windows
    # ========================================================

    message(STATUS "Configuring for Windows build")

    find_package(SDL3 CONFIG REQUIRED)
    find_package(SDL3_image CONFIG REQUIRED)
    find_package(SDL3_ttf CONFIG REQUIRED)
    find_package(assimp CONFIG REQUIRED)
    find_package(OpenAL CONFIG REQUIRED)

    target_include_directories(
        ToyLib
        PUBLIC
        "${VCPKG_INC_DIR}"
    )

    target_link_libraries(
        ToyLib
        PUBLIC
        OpenGL32
        Vulkan::Vulkan
        SDL3::SDL3
        SDL3_image::SDL3_image
        SDL3_ttf::SDL3_ttf
        assimp::assimp
        OpenAL::OpenAL
        glad
        stb_vorbis
    )

    target_compile_definitions(
        ToyLib
        PUBLIC
        SDL_MAIN_HANDLED
    )

    if(MSVC)

        target_compile_options(
            ToyLib
            PUBLIC
            /utf-8
            /Zc:preprocessor
            /MP
        )

        target_link_options(
            ${GAME_TARGET}
            PRIVATE
            /SUBSYSTEM:CONSOLE
        )

    endif()

    # --------------------------------------------------------
    # DLL copy
    # --------------------------------------------------------

    set(
        DLL_FILES

        "${VCPKG_BIN_DIR}/SDL3.dll"
        "${VCPKG_BIN_DIR}/SDL3_image.dll"
        "${VCPKG_BIN_DIR}/jpeg62.dll"
        "${VCPKG_BIN_DIR}/libpng16.dll"
        "${VCPKG_BIN_DIR}/libz.dll"
        "${VCPKG_BIN_DIR}/SDL3_ttf.dll"

        "${VCPKG_BIN_DIR}/assimp-vc145-mt.dll"
        "${VCPKG_BIN_DIR}/fmt.dll"

        "${VCPKG_BIN_DIR}/freetype.dll"
        "${VCPKG_BIN_DIR}/bz2.dll"

        "${VCPKG_BIN_DIR}/openal32.dll"
    )

    foreach(dll ${DLL_FILES})

        if(EXISTS "${dll}")

            add_custom_command(
                TARGET ${GAME_TARGET}
                POST_BUILD

                COMMAND
                    ${CMAKE_COMMAND}
                    -E copy_if_different
                    "${dll}"
                    "$<TARGET_FILE_DIR:${GAME_TARGET}>"

                COMMENT
                    "Copying ${dll}"

                VERBATIM
            )

        endif()

    endforeach()

elseif(UNIX AND NOT APPLE)

    # ========================================================
    # Linux
    # ========================================================

    message(
        STATUS
        "Configuring for Linux build (APT/system packages + SDL3 source fallback)"
    )

    toy_linux_find_or_vendored_sdl3()

    find_package(assimp REQUIRED)
    find_package(OpenAL REQUIRED)

    target_link_libraries(
        ToyLib
        PUBLIC
        OpenGL::GL
        Vulkan::Vulkan
        SDL3::SDL3
        SDL3_image::SDL3_image
        SDL3_ttf::SDL3_ttf
        assimp::assimp
        OpenAL::OpenAL
        glad
        stb_vorbis
    )

    target_compile_definitions(
        ToyLib
        PUBLIC
        SDL_MAIN_HANDLED
    )

elseif(APPLE)

    # ========================================================
    # macOS
    # ========================================================

    message(STATUS "Configuring for macOS build")

    find_package(
        SDL3
        REQUIRED
        CONFIG
        HINTS
        /opt/homebrew/opt/sdl3
        /usr/local/opt/sdl3
    )

    find_package(
        SDL3_image
        REQUIRED
        CONFIG
        HINTS
        /opt/homebrew/opt/sdl3_image
        /usr/local/opt/sdl3_image
    )

    find_package(
        SDL3_ttf
        REQUIRED
        CONFIG
        HINTS
        /opt/homebrew/opt/sdl3_ttf
        /usr/local/opt/sdl3_ttf
    )

    find_package(
        ASSIMP
        REQUIRED
        HINTS
        /opt/homebrew/opt/assimp
        /usr/local/opt/assimp
    )

    find_package(
        OpenAL
        REQUIRED
        HINTS
        /opt/homebrew/opt/openal-soft
        /usr/local/opt/openal-soft
    )

    target_include_directories(
        ToyLib
        PUBLIC

        /opt/homebrew/include
        /usr/local/include

        ${ASSIMP_INCLUDE_DIRS}
        ${OPENAL_INCLUDE_DIR}
        ${MPG123_INCLUDE_DIR}
    )

    target_link_libraries(
        ToyLib
        PUBLIC

        OpenGL::GL
        Vulkan::Vulkan

        SDL3::SDL3
        SDL3_image::SDL3_image
        SDL3_ttf::SDL3_ttf

        assimp::assimp

        glad
        stb_vorbis

        ${OPENAL_LIBRARY}
    )

    set_target_properties(
        ${GAME_TARGET}
        PROPERTIES
        BUILD_WITH_INSTALL_RPATH TRUE
        INSTALL_RPATH "@executable_path/../lib;/opt/homebrew/lib;/usr/local/lib"
    )

endif()

add_subdirectory(ToyGen)
target_link_libraries(GameObjects PUBLIC ToyGen ToyKit)

if(BUILD_TESTING)
    enable_testing()
    add_executable(SensorTests tests/Common/TestMain.cpp)
    target_include_directories(SensorTests PRIVATE tests/Common)
    target_link_libraries(SensorTests PRIVATE GameObjects)
    use_toylib_pch(SensorTests)
    foreach(suite IN ITEMS
            ToyLib/Runtime ToyLib/Render
            ToyKit/Scene ToyKit/Character ToyKit/Behavior ToyKit/Sensor ToyKit/LockOn ToyKit/Layout ToyKit/Hud
            Studio/StudioConfig Studio/CharacterDesigner Studio/Scenario Studio/Environment
            Game/OniTaiji Game/StarRelay)
        get_filename_component(name "${suite}" NAME)
        target_sources(SensorTests PRIVATE tests/${suite}Tests.cpp)
        add_test(NAME ${name}Tests COMMAND SensorTests ${name})
    endforeach()
endif()

# ============================================================
# Vulkan shader compiler
# GLSL -> SPIR-V
# ============================================================

set(
    VK_SHADER_SRC_DIR
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/Shaders/VK/src"
)

set(
    VK_SHADER_SPV_DIR
    "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/Shaders/VK/spv"
)

# ------------------------------------------------------------
# Find glslc
# ------------------------------------------------------------

if(WIN32)

    find_program(
        GLSLC_EXECUTABLE
        NAMES
        glslc.exe
        glslc
        HINTS
        "${VCPKG_ROOT}/installed/${VCPKG_TRIPLET}/tools/shaderc"
        "${VCPKG_BIN_DIR}"
    )

elseif(APPLE)

    find_program(
        GLSLC_EXECUTABLE
        NAMES
        glslc
        HINTS
        /opt/homebrew/bin
        /usr/local/bin
    )

else()

    find_program(
        GLSLC_EXECUTABLE
        NAMES
        glslc
        HINTS
        /usr/bin
        /usr/local/bin
    )

endif()

if(NOT GLSLC_EXECUTABLE)

    message(
        FATAL_ERROR
        "glslc was not found.\n"
        "\n"
        "Windows:\n"
        "  vcpkg install shaderc:x64-windows\n"
        "\n"
        "macOS:\n"
        "  brew install shaderc\n"
        "\n"
        "Linux:\n"
        "  Install glslc / shaderc package.\n"
    )

endif()

message(
    STATUS
    "Vulkan shader compiler: ${GLSLC_EXECUTABLE}"
)

# ------------------------------------------------------------
# Shader source list
# ------------------------------------------------------------

file(
    GLOB VK_SHADER_SOURCES
    CONFIGURE_DEPENDS
    "${VK_SHADER_SRC_DIR}/*.vert"
    "${VK_SHADER_SRC_DIR}/*.frag"
    "${VK_SHADER_SRC_DIR}/*.comp"
)

set(VK_SHADER_SPV_FILES)

foreach(SHADER ${VK_SHADER_SOURCES})

    get_filename_component(
        SHADER_NAME
        "${SHADER}"
        NAME
    )

    set(SHADER_INCLUDES)
    if(SHADER_NAME STREQUAL "WeatherDome.frag")
        list(APPEND SHADER_INCLUDES "${CMAKE_SOURCE_DIR}/${TOYLIB_PATH}/Shaders/GL/StarField.glsl")
    endif()

    set(
        SPV_FILE
        "${VK_SHADER_SPV_DIR}/${SHADER_NAME}.spv"
    )

    add_custom_command(
        OUTPUT
            "${SPV_FILE}"

        COMMAND
            ${CMAKE_COMMAND}
            -E make_directory
            "${VK_SHADER_SPV_DIR}"

        COMMAND
            "${GLSLC_EXECUTABLE}"
            "${SHADER}"
            -o
            "${SPV_FILE}"

        DEPENDS
            "${SHADER}" ${SHADER_INCLUDES}

        COMMENT
            "Compiling Vulkan shader: ${SHADER_NAME}"

        VERBATIM
    )

    list(
        APPEND
        VK_SHADER_SPV_FILES
        "${SPV_FILE}"
    )

endforeach()

# ------------------------------------------------------------
# Vulkan shader target
# ------------------------------------------------------------

add_custom_target(
    VulkanShaders
    DEPENDS
    ${VK_SHADER_SPV_FILES}
)

add_dependencies(
    ${GAME_TARGET}
    VulkanShaders
)

# ============================================================
# Runtime resources
# ============================================================

file(GLOB GAME_ASSET_PATHS
    LIST_DIRECTORIES true
    RELATIVE "${CMAKE_SOURCE_DIR}"
    CONFIGURE_DEPENDS
    "${CMAKE_SOURCE_DIR}/${GAME_PATH}/*/Assets"
    "${CMAKE_SOURCE_DIR}/${GAME_PATH}/*/Studio"
)

set(RUNTIME_RESOURCE_PATHS
    "${TOYLIB_PATH}/Shaders"
    "${TOYLIB_PATH}/Assets"
    "${TOYKIT_PATH}/Assets"
    "${GAME_PATH}/Settings"
    "${TOYLIB_PATH}/Settings"
    ${GAME_ASSET_PATHS}
)

function(make_runtime_copy_commands output destination)
    set(commands)
    foreach(resource_path IN LISTS RUNTIME_RESOURCE_PATHS)
        list(APPEND commands
            COMMAND "${CMAKE_COMMAND}" -E copy_directory
                "${CMAKE_SOURCE_DIR}/${resource_path}"
                "${destination}/${resource_path}"
        )
    endforeach()
    set(${output} "${commands}" PARENT_SCOPE)
endfunction()

# ------------------------------------------------------------
# Runtime output directory
#
# Windows:
#   build/Debug
#   build/Release
#
# macOS / Linux:
#   build
# ------------------------------------------------------------

if(WIN32)

    set(
        RUNTIME_OUTPUT_DIR
        "${CMAKE_BINARY_DIR}/$<CONFIG>"
    )

else()

    set(
        RUNTIME_OUTPUT_DIR
        "${CMAKE_BINARY_DIR}"
    )

endif()

# ============================================================
# CopyRuntimeResources
#
# Explicit copy-only target.
# This target always runs when invoked.
# ============================================================

make_runtime_copy_commands(runtime_copy_commands "${RUNTIME_OUTPUT_DIR}")

add_custom_target(
    CopyRuntimeResources

    ${runtime_copy_commands}

    COMMENT
        "Copying runtime resources to ${RUNTIME_OUTPUT_DIR}"

    VERBATIM
)

# ============================================================
# PrepareRun
#
# Used by VSCode preLaunchTask / CMake build preset.
#
# GameApp:
#   - VulkanShaders checked
#   - C++ compiled/linked only when required
#
# CopyRuntimeResources:
#   - always executed
# ============================================================

add_custom_target(
    PrepareRun
)

add_dependencies(
    PrepareRun
    ${GAME_TARGET}
    CopyRuntimeResources
)

# ============================================================
# GameApp POST_BUILD resource copy
#
# Important for Visual Studio / IDE cases where GameApp is
# built directly instead of PrepareRun.
# ============================================================

make_runtime_copy_commands(post_build_copy_commands "$<TARGET_FILE_DIR:${GAME_TARGET}>")

add_custom_command(
    TARGET ${GAME_TARGET}
    POST_BUILD

    ${post_build_copy_commands}

    COMMENT
        "Copying runtime resources after GameApp build"

    VERBATIM
)

# 描画環境と OniTaiji の素材を使う任意の統合テスト。通常の CTest には含めない。
if(BUILD_TESTING)
    add_executable(GameplaySmoke EXCLUDE_FROM_ALL tests/Smoke/GameplaySmoke.cpp)
    target_include_directories(GameplaySmoke PRIVATE tests/Common)
    target_link_libraries(GameplaySmoke PRIVATE ToyKit)
    add_dependencies(GameplaySmoke VulkanShaders CopyRuntimeResources)
endif()

# ランチャーに登録せず、生成したゲームと Studio データをビルド先で確認する。
if(BUILD_TESTING)
    include(cmake/NewGame.cmake)
    set(starter_fixture "${CMAKE_BINARY_DIR}/Fixtures/StarterFixture")
    toykit_starter(StarterFixture "${starter_fixture}")
    add_executable(StarterSmoke EXCLUDE_FROM_ALL tests/Smoke/StarterSmoke.cpp "${starter_fixture}/GameApp.cpp")
    target_include_directories(StarterSmoke PRIVATE tests/Common "${starter_fixture}")
    target_link_libraries(StarterSmoke PRIVATE ToyKit)
    add_dependencies(StarterSmoke VulkanShaders CopyRuntimeResources)
endif()
