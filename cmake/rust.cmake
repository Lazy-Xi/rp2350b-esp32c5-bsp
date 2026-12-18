# Let the SDK own startup, native dependencies, the memory map and the final link.
function(rpesp_link_rust target triple)
    find_program(RPESP_CARGO cargo REQUIRED)
    set(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/..")
    set(output "${CMAKE_BINARY_DIR}/cargo")
    set(archive "${output}/${triple}/release/librpesp_example.a")
    add_custom_target(rpesp_rust
        COMMAND "${RPESP_CARGO}" build --locked --release -p rpesp-example
                --target "${triple}" --target-dir "${output}"
        WORKING_DIRECTORY "${root}"
        BYPRODUCTS "${archive}" VERBATIM)
    add_dependencies(${target} rpesp_rust)
    target_compile_definitions(${target} PRIVATE RPESP_RUST_APP=1)
    target_link_libraries(${target} PRIVATE "${archive}")
endfunction()
