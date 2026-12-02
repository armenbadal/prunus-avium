cmake_minimum_required(VERSION 4.2)

project(prunus VERSION 0.0.1 LANGUAGES C CXX)

include(CTest)

set(AVIUM_SANITIZE "" CACHE STRING
    "Sanitizer list for Clang/GCC, for example address,undefined")

if(AVIUM_SANITIZE)
    if(CMAKE_C_COMPILER_ID MATCHES "Clang|GNU" OR CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        add_compile_options(-fsanitize=${AVIUM_SANITIZE} -fno-omit-frame-pointer)
        add_link_options(-fsanitize=${AVIUM_SANITIZE})
    else()
        message(WARNING "AVIUM_SANITIZE is supported only with Clang or GCC")
    endif()
endif()

find_package(LLVM CONFIG REQUIRED)

separate_arguments(AVIUM_LLVM_DEFINITIONS NATIVE_COMMAND
    "${LLVM_DEFINITIONS}")
llvm_map_components_to_libnames(AVIUM_LLVM_LIBRARIES
    Core
    Support
    Target
    native)

add_subdirectory(runtime)

add_executable(${PROJECT_NAME}
    src/main.cxx
    src/lexeme.cxx
    src/scanner.cxx
    src/diagnostics.cxx
    src/parser.cxx
    src/symbols.cxx
    src/semantic.cxx
    src/nameanalysis.cxx
    src/typechecking.cxx
    src/astlisp.cxx
    src/ircodegen.cxx
    src/runtimeabi.cxx)
target_compile_features(${PROJECT_NAME} PRIVATE cxx_std_23)
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE
    "${LLVM_INCLUDE_DIRS}")
target_compile_options(${PROJECT_NAME} PRIVATE
    ${AVIUM_LLVM_DEFINITIONS})
target_link_libraries(${PROJECT_NAME} PRIVATE
    ${AVIUM_LLVM_LIBRARIES})

add_subdirectory(tests)
