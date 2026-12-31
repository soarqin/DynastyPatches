cmake_minimum_required(VERSION 3.20)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/../../../cmake")
include(CustomCompilerOptions)
include(CastlePatchesVersion)

project(CastleRuntime VERSION ${CASTLEPATCHES_VERSION} LANGUAGES C)

include(Dependencies)

set(CMAKE_ASM_NASM_OBJECT_FORMAT win32)
enable_language(ASM_NASM)

set(CASTLEPATCHES_FILE_TYPE VFT_DLL)
set(CASTLEPATCHES_FILE_DESCRIPTION "Castle Patches Runtime")
set(CASTLEPATCHES_INTERNAL_NAME "CastleRuntime")
set(CASTLEPATCHES_ORIGINAL_FILENAME "CastleRuntime.dll")
configure_file(../CastlePatchesVersion.rc.in CastleRuntimeVersion.rc @ONLY)

add_library(CastleRuntime SHARED
    runtime_dll.c
    battle_icons.c
    battle_weak_pose.c
    batch_refine.c
    battle_skills.c
    menu_input.c
    extended_save.c
    original_fixes.c
    display_mode.c
    windowed_cursor.c
    widescreen_backdrop.c
    widescreen_map.c
    widescreen_actors.c
    widescreen_transition.c
    ../../display/glsl_shader.c
    ../../ini_path.c
    runtime_hooks.asm
    CastleRuntime.def
    "${CMAKE_CURRENT_BINARY_DIR}/CastleRuntimeVersion.rc"
)

target_compile_definitions(CastleRuntime PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)
target_link_libraries(CastleRuntime PRIVATE dbghelp minhook opengl32 shlwapi)
target_include_directories(CastleRuntime PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(CastleRuntime PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /permissive->)
