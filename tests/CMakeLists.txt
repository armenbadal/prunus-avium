find_package(Catch2 3 REQUIRED)

llvm_map_components_to_libnames(AVIUM_TEST_LLVM_LIBRARIES
    Core
    Support
    Target
    native
    ExecutionEngine
    MCJIT)

add_executable(${PROJECT_NAME}-tests
    ast_test.cxx
    astlisp_test.cxx
    codegen_calls_test.cxx
    codegen_controlflow_test.cxx
    codegen_execution_test.cxx
    codegen_scalar_test.cxx
    diagnostics_test.cxx
    formatters_test.cxx
    ircodegen_test.cxx
    lexeme_test.cxx
    parser_test.cxx
    runtime_abi_probe.c
    runtimeabi_test.cxx
    scanner_test.cxx
    semantic_test.cxx
    symbols_test.cxx
    "${PROJECT_SOURCE_DIR}/src/astlisp.cxx"
    "${PROJECT_SOURCE_DIR}/src/diagnostics.cxx"
    "${PROJECT_SOURCE_DIR}/src/ircodegen.cxx"
    "${PROJECT_SOURCE_DIR}/src/lexeme.cxx"
    "${PROJECT_SOURCE_DIR}/src/nameanalysis.cxx"
    "${PROJECT_SOURCE_DIR}/src/parser.cxx"
    "${PROJECT_SOURCE_DIR}/src/runtimeabi.cxx"
    "${PROJECT_SOURCE_DIR}/src/scanner.cxx"
    "${PROJECT_SOURCE_DIR}/src/semantic.cxx"
    "${PROJECT_SOURCE_DIR}/src/symbols.cxx"
    "${PROJECT_SOURCE_DIR}/src/typechecking.cxx")
target_compile_features(${PROJECT_NAME}-tests PRIVATE cxx_std_23)
target_compile_definitions(${PROJECT_NAME}-tests PRIVATE
    AVIUM_SOURCE_DIR="${PROJECT_SOURCE_DIR}")
target_include_directories(${PROJECT_NAME}-tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/runtime/include")
target_include_directories(${PROJECT_NAME}-tests SYSTEM PRIVATE
    "${LLVM_INCLUDE_DIRS}")
target_compile_options(${PROJECT_NAME}-tests PRIVATE
    ${AVIUM_LLVM_DEFINITIONS})
target_link_libraries(${PROJECT_NAME}-tests PRIVATE
    Catch2::Catch2WithMain
    ${AVIUM_TEST_LLVM_LIBRARIES})

add_test(NAME ${PROJECT_NAME}.tests COMMAND ${PROJECT_NAME}-tests)
set_tests_properties(${PROJECT_NAME}.tests PROPERTIES TIMEOUT 120)

find_program(AVIUM_LLI_EXECUTABLE NAMES lli HINTS "${LLVM_TOOLS_BINARY_DIR}")
if(AVIUM_LLI_EXECUTABLE)
    add_test(NAME ${PROJECT_NAME}.lli.scalar
        COMMAND ${CMAKE_COMMAND}
            -DPRUNUS=$<TARGET_FILE:${PROJECT_NAME}>
            -DLLI=${AVIUM_LLI_EXECUTABLE}
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/scalar_smoke.bas
            -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/scalar_smoke.ll
            -P ${CMAKE_CURRENT_SOURCE_DIR}/lli_smoke.cmake)
    add_test(NAME ${PROJECT_NAME}.lli.controlflow
        COMMAND ${CMAKE_COMMAND}
            -DPRUNUS=$<TARGET_FILE:${PROJECT_NAME}>
            -DLLI=${AVIUM_LLI_EXECUTABLE}
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/controlflow_smoke.bas
            -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/controlflow_smoke.ll
            -P ${CMAKE_CURRENT_SOURCE_DIR}/lli_smoke.cmake)
    add_test(NAME ${PROJECT_NAME}.lli.calls
        COMMAND ${CMAKE_COMMAND}
            -DPRUNUS=$<TARGET_FILE:${PROJECT_NAME}>
            -DLLI=${AVIUM_LLI_EXECUTABLE}
            -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/calls_smoke.bas
            -DOUTPUT=${CMAKE_CURRENT_BINARY_DIR}/calls_smoke.ll
            -P ${CMAKE_CURRENT_SOURCE_DIR}/lli_smoke.cmake)
    set_tests_properties(${PROJECT_NAME}.lli.scalar ${PROJECT_NAME}.lli.controlflow
        ${PROJECT_NAME}.lli.calls PROPERTIES TIMEOUT 60)
endif()
