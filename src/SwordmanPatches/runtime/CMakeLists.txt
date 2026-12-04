cmake_minimum_required(VERSION 3.20)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/../../../cmake")
include(CustomCompilerOptions)
include(SwordmanPatchesVersion)

project(SwordmanRuntime VERSION ${SWORDMANPATCHES_VERSION} LANGUAGES C)

include(Dependencies)

set(CMAKE_ASM_NASM_OBJECT_FORMAT win32)
enable_language(ASM_NASM)

set(SWORDMANPATCHES_FILE_TYPE VFT_DLL)
set(SWORDMANPATCHES_FILE_DESCRIPTION "Swordman Patches Runtime")
set(SWORDMANPATCHES_INTERNAL_NAME "SwordmanRuntime")
set(SWORDMANPATCHES_ORIGINAL_FILENAME "SwordmanRuntime.dll")
configure_file(../SwordmanPatchesVersion.rc.in SwordmanRuntimeVersion.rc @ONLY)

add_library(SwordmanRuntime SHARED
    runtime_dll.c
    ../file_identity.c
    gameplay.c
    gameplay_hooks.asm
    gameplay_hook_addresses.inc
    display.c
    display_hooks.asm
    ../../display/glsl_shader.c
    ../../display/shader_config.c
    SwordmanRuntime.def
    "${CMAKE_CURRENT_BINARY_DIR}/SwordmanRuntimeVersion.rc"
)

target_compile_definitions(SwordmanRuntime PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)
target_include_directories(SwordmanRuntime PRIVATE . ..)
target_link_libraries(SwordmanRuntime PRIVATE dbghelp minhook bcrypt gdi32 user32 opengl32 shlwapi)
target_compile_options(SwordmanRuntime PRIVATE $<$<COMPILE_LANGUAGE:C>:/W4 /permissive->)
