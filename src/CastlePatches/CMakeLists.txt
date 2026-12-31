include(CastlePatchesVersion)
project(CastlePatches VERSION ${CASTLEPATCHES_VERSION} LANGUAGES C)

set(CASTLEPATCHES_FILE_TYPE VFT_APP)
set(CASTLEPATCHES_FILE_DESCRIPTION "Castle Patches Launcher")
set(CASTLEPATCHES_INTERNAL_NAME "CastlePatches")
set(CASTLEPATCHES_ORIGINAL_FILENAME "CastlePatches.exe")
configure_file(CastlePatchesVersion.rc.in CastlePatchesVersion.rc @ONLY)

set(LOADER_STUB_DIR "${CMAKE_CURRENT_BINARY_DIR}/loader_stub")
dynasty_add_loader_stub(LOADER_STUB_C LOADER_STUB_H "${LOADER_STUB_DIR}")

# The object format follows the launcher, but all patch instructions are x86.
math(EXPR LAUNCHER_BITS "8 * ${CMAKE_SIZEOF_VOID_P}")
set(ROLL_PATCHES "${CMAKE_CURRENT_BINARY_DIR}/roll_patches.obj")
add_custom_command(
    OUTPUT "${ROLL_PATCHES}"
    COMMAND "${NASM_EXECUTABLE}" -f win${LAUNCHER_BITS} -o "${ROLL_PATCHES}"
            "${CMAKE_CURRENT_SOURCE_DIR}/roll_patches.asm"
    DEPENDS roll_patches.asm
    VERBATIM
)

set(CASTLE_LAUNCHER_DEFINITIONS
    "LAUNCHER_VERSION=L\"${PROJECT_VERSION}\"" UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
)

add_executable(CastlePatches WIN32
    main.c
    fix_list.c
    ../launcher/launcher_ui.c
    ../ini_path.c
    CastlePatches.rc
    "${CMAKE_CURRENT_BINARY_DIR}/CastlePatchesVersion.rc"
    "${LOADER_STUB_C}"
    "${ROLL_PATCHES}"
)

dynasty_add_x86_runtime(CastleRuntime CastleRuntime.dll runtime_x86 RUNTIME_X86_DLL
    runtime/runtime_dll.c
    runtime/battle_icons.c
    runtime/battle_weak_pose.c
    runtime/batch_refine.c
    runtime/battle_skills.c
    runtime/menu_input.c
    runtime/extended_save.c
    runtime/original_fixes.c
    runtime/runtime_patch.h
    runtime/display_mode.c
    runtime/display_mode.h
    runtime/windowed_cursor.c
    runtime/windowed_cursor.h
    runtime/widescreen_backdrop.c
    runtime/widescreen_backdrop.h
    runtime/widescreen_map.c
    runtime/widescreen_map.h
    runtime/widescreen_actors.c
    runtime/widescreen_actors.h
    runtime/widescreen_transition.c
    runtime/widescreen_transition.h
    ../display/frame_columns.h
    ../display/glsl_shader.c
    ../display/glsl_shader.h
    ../ini_path.c
    ../ini_path.h
    castle_addresses.h
    castle_version.h
    patch_sites.h
    roll_mode.h
    window_scale.h
    runtime/runtime_hooks.asm
    runtime/runtime_hook_addresses.inc
    runtime/CastleRuntime.def
    runtime/CMakeLists.txt
    CastlePatchesVersion.rc.in
    "${CMAKE_SOURCE_DIR}/cmake/CastlePatchesVersion.cmake"
)
add_dependencies(CastlePatches CastleRuntime)
add_custom_command(TARGET CastlePatches POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${RUNTIME_X86_DLL}"
            "$<TARGET_FILE_DIR:CastlePatches>/CastleRuntime.dll"
    VERBATIM
)

if(BUILD_TESTING)
    function(castle_add_test target)
        add_executable(${target} ${ARGN})
        target_compile_options(${target} PRIVATE /W4 /permissive-)
        add_test(NAME ${target} COMMAND ${target})
    endfunction()

    castle_add_test(CastleLauncherTest tests/launcher_test.c "${LOADER_STUB_C}" "${ROLL_PATCHES}")
    # The two targets share the generated loader header and source.
    add_dependencies(CastleLauncherTest CastlePatches)
    target_include_directories(CastleLauncherTest PRIVATE "${LOADER_STUB_DIR}")
    target_compile_definitions(CastleLauncherTest PRIVATE ${CASTLE_LAUNCHER_DEFINITIONS})
endif()

if(BUILD_TESTING AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # The game renderer uses 32-bit pointers at fixed field offsets.
    castle_add_test(CastleBackdropTest
        tests/widescreen_backdrop_test.c
        runtime/widescreen_backdrop.c
    )
    target_compile_definitions(CastleBackdropTest PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)

    castle_add_test(CastleMapTest tests/widescreen_map_test.c runtime/widescreen_map.c)

    castle_add_test(CastleTransitionTest
        tests/widescreen_transition_test.c
        runtime/widescreen_transition.c
    )

    include(Dependencies)
    # Build the same NASM hooks as the DLL, with test entry points for their register inputs.
    add_custom_command(
        OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/runtime_hooks_test.obj"
        COMMAND "${NASM_EXECUTABLE}" -f win32 "-i${CMAKE_CURRENT_SOURCE_DIR}/runtime/"
                -o "${CMAKE_CURRENT_BINARY_DIR}/runtime_hooks_test.obj"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_hooks_test.asm"
        DEPENDS tests/runtime_hooks_test.asm runtime/runtime_hooks.asm runtime/runtime_hook_addresses.inc
        VERBATIM
    )
    castle_add_test(CastleRuntimeTransitionTest
        tests/runtime_transition_test.c
        "${CMAKE_CURRENT_BINARY_DIR}/runtime_hooks_test.obj"
        runtime/display_mode.c
        runtime/windowed_cursor.c
        runtime/widescreen_map.c
        runtime/widescreen_actors.c
        runtime/widescreen_transition.c
        runtime/widescreen_backdrop.c
        ../display/glsl_shader.c
        ../ini_path.c
    )
    target_compile_definitions(CastleRuntimeTransitionTest PRIVATE
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    )
    target_link_libraries(CastleRuntimeTransitionTest PRIVATE dbghelp minhook opengl32 shlwapi)
endif()

target_compile_definitions(CastlePatches PRIVATE ${CASTLE_LAUNCHER_DEFINITIONS})
target_include_directories(CastlePatches PRIVATE "${LOADER_STUB_DIR}")
target_compile_options(CastlePatches PRIVATE /W4 /permissive-)
# The explicit RC manifest contains the Common Controls v6 dependency.
# Disable MSVC's second auto-generated manifest to avoid duplicate RT_MANIFEST.
target_link_options(CastlePatches PRIVATE /MANIFEST:NO)
target_link_libraries(CastlePatches PRIVATE comdlg32 comctl32 shlwapi)
set_target_properties(CastlePatches PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
