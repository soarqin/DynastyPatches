include(SwordmanPatchesVersion)
project(SwordmanPatches VERSION ${SWORDMANPATCHES_VERSION} LANGUAGES C)

set(SWORDMANPATCHES_FILE_TYPE VFT_APP)
set(SWORDMANPATCHES_FILE_DESCRIPTION "Swordman Patches Launcher")
set(SWORDMANPATCHES_INTERNAL_NAME "SwordmanPatches")
set(SWORDMANPATCHES_ORIGINAL_FILENAME "SwordmanPatches.exe")
configure_file(SwordmanPatchesVersion.rc.in SwordmanPatchesVersion.rc @ONLY)

set(LOADER_DIR "${CMAKE_CURRENT_BINARY_DIR}/loader_stub")
dynasty_add_loader_stub(LOADER_C LOADER_H "${LOADER_DIR}")

dynasty_add_x86_runtime(SwordmanRuntime SwordmanRuntime.dll swordman_runtime_x86 RUNTIME_X86_DLL
    runtime/runtime_dll.c
    file_identity.c
    file_identity.h
    runtime/gameplay.c
    runtime/gameplay_hooks.asm
    runtime/gameplay_hook_addresses.inc
    runtime/display.c
    runtime/display_hooks.asm
    runtime/runtime_internal.h
    runtime/gameplay_addresses.h
    runtime/display_addresses.h
    swordman_addresses.h
    swordman.h
    ../display/frame_columns.h
    ../display/glsl_shader.c
    ../display/glsl_shader.h
    ../display/shader_config.c
    ../display/shader_config.h
    runtime/SwordmanRuntime.def
    runtime/CMakeLists.txt
    SwordmanPatchesVersion.rc.in
    "${CMAKE_SOURCE_DIR}/cmake/SwordmanPatchesVersion.cmake"
)

if(BUILD_TESTING AND CMAKE_SIZEOF_VOID_P EQUAL 4)
    # Visual Studio's NASM integration does not track %include dependencies.
    foreach(probe IN ITEMS extra_patch save_patch)
        add_custom_command(
            OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${probe}_test.obj"
            COMMAND "${NASM_EXECUTABLE}" -f win32
                    "-i${CMAKE_CURRENT_SOURCE_DIR}/" "-i${CMAKE_CURRENT_SOURCE_DIR}/runtime/"
                    -o "${CMAKE_CURRENT_BINARY_DIR}/${probe}_test.obj"
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/${probe}_test.asm"
            DEPENDS "tests/${probe}_test.asm" runtime/gameplay_hooks.asm
                    runtime/gameplay_hook_addresses.inc
            VERBATIM
        )
    endforeach()

    add_executable(SwordmanExtraPatchTest
        tests/extra_patch_test.c "${CMAKE_CURRENT_BINARY_DIR}/extra_patch_test.obj")
    target_include_directories(SwordmanExtraPatchTest PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
    target_compile_options(SwordmanExtraPatchTest PRIVATE /W4 /permissive- /Od)
    add_test(NAME SwordmanExtraPatchTest COMMAND SwordmanExtraPatchTest)

    add_executable(SwordmanSavePatchTest
        tests/save_patch_test.c "${CMAKE_CURRENT_BINARY_DIR}/save_patch_test.obj")
    target_compile_options(SwordmanSavePatchTest PRIVATE /W4 /permissive-)
    add_test(NAME SwordmanSavePatchTest COMMAND SwordmanSavePatchTest)
endif()

add_executable(SwordmanPatches WIN32
    main.c
    ../launcher/launcher_ui.c
    ../display/shader_config.c
    file_identity.c
    SwordmanPatches.rc
    "${CMAKE_CURRENT_BINARY_DIR}/SwordmanPatchesVersion.rc"
    "${LOADER_C}"
)
add_dependencies(SwordmanPatches SwordmanRuntime)
add_custom_command(TARGET SwordmanPatches POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${RUNTIME_X86_DLL}"
            "$<TARGET_FILE_DIR:SwordmanPatches>/SwordmanRuntime.dll"
    VERBATIM
)
target_compile_definitions(SwordmanPatches PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    "LAUNCHER_VERSION=L\"${PROJECT_VERSION}\""
)
target_include_directories(SwordmanPatches PRIVATE "${LOADER_DIR}")
target_link_libraries(SwordmanPatches PRIVATE comdlg32 comctl32 bcrypt shlwapi)
target_compile_options(SwordmanPatches PRIVATE /W4 /permissive-)
target_link_options(SwordmanPatches PRIVATE /MANIFEST:NO)
set_target_properties(SwordmanPatches PROPERTIES
    ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)
