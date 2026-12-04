find_program(NASM_EXECUTABLE NAMES nasm)
if(NOT NASM_EXECUTABLE)
    message(FATAL_ERROR
        "NASM is required. "
        "Install it with 'winget install nasm', 'scoop install nasm' or 'choco install nasm'.")
endif()

# Assemble a 32-bit remote loader stub to a flat binary and embed it as a C array
# so Win32 and x64 launchers share the same code path.
function(dynasty_add_loader_stub out_c out_h out_dir)
    set(stub_bin "${out_dir}/runtime_loader_stub.bin")
    set(stub_c "${out_dir}/runtime_loader_stub_blob.c")
    set(stub_h "${out_dir}/runtime_loader_stub_blob.h")
    add_custom_command(
        OUTPUT "${stub_c}" "${stub_h}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${out_dir}"
        COMMAND "${NASM_EXECUTABLE}" -f bin
                "-i${CMAKE_CURRENT_SOURCE_DIR}/"
                -o "${stub_bin}"
                "${CMAKE_CURRENT_SOURCE_DIR}/runtime_loader_stub.asm"
        COMMAND "${CMAKE_COMMAND}"
                "-DINPUT_FILE=${stub_bin}"
                "-DOUTPUT_C=${stub_c}"
                "-DOUTPUT_H=${stub_h}"
                -P "${CMAKE_SOURCE_DIR}/cmake/BinToC.cmake"
        DEPENDS runtime_loader_stub.asm
                runtime_loader_stub.inc
                "${CMAKE_SOURCE_DIR}/cmake/BinToC.cmake"
        BYPRODUCTS "${stub_bin}"
        VERBATIM
    )
    set(${out_c} "${stub_c}" PARENT_SCOPE)
    set(${out_h} "${stub_h}" PARENT_SCOPE)
endfunction()

# Build a 32-bit x86 injected runtime DLL in a dedicated Win32 subproject so it
# remains 32-bit even when the launcher is built as x64.
function(dynasty_add_x86_runtime target_name dll_name build_subdir out_dll)
    set(runtime_src "${CMAKE_CURRENT_SOURCE_DIR}/runtime")
    set(runtime_bin "${CMAKE_BINARY_DIR}/${build_subdir}")
    set(runtime_dll "${runtime_bin}/$<CONFIG>/${dll_name}")
    add_custom_command(
        OUTPUT "${runtime_dll}"
        COMMAND "${CMAKE_COMMAND}" -S "${runtime_src}" -B "${runtime_bin}"
                -G "${CMAKE_GENERATOR}" -A Win32
                "-DCMAKE_ASM_NASM_COMPILER:FILEPATH=${NASM_EXECUTABLE}"
        COMMAND "${CMAKE_COMMAND}" --build "${runtime_bin}" --config "$<CONFIG>" --parallel
        DEPENDS ${ARGN}
                "${CMAKE_SOURCE_DIR}/cmake/CustomCompilerOptions.cmake"
                "${CMAKE_SOURCE_DIR}/cmake/Dependencies.cmake"
        VERBATIM
    )
    add_custom_target(${target_name} ALL DEPENDS "${runtime_dll}")
    set(${out_dll} "${runtime_dll}" PARENT_SCOPE)
endfunction()

add_subdirectory(CastlePatches)
add_subdirectory(SwordmanPatches)
