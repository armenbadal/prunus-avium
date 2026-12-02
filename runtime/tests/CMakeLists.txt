add_executable(avium-runtime-tests abi_test.c)
target_link_libraries(avium-runtime-tests PRIVATE avium::runtime)

if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(avium-runtime-tests PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror)
elseif(MSVC)
    target_compile_options(avium-runtime-tests PRIVATE /W4 /WX)
endif()

add_test(NAME avium.runtime.abi COMMAND avium-runtime-tests)

function(avium_add_runtime_test name)
    set(target avium-runtime-${name}-tests)
    add_executable(${target} ${name}_test.c)
    target_link_libraries(${target} PRIVATE avium::runtime)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")

    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic
            -Werror)
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /WX)
    endif()

    add_test(NAME avium.runtime.${name} COMMAND ${target})
endfunction()

avium_add_runtime_test(texts)
avium_add_runtime_test(arrays)
avium_add_runtime_test(numbers)
avium_add_runtime_test(io)
avium_add_runtime_test(errors)
