cmake_minimum_required(VERSION 3.16)
project(Swan VERSION 1.0.0 LANGUAGES C CXX)

set(SWAN_VERSION "${PROJECT_VERSION}" CACHE STRING "Swan compiler version")

# Discover the LLVM development files independently from clang.exe.
# Self-hosted runners may install the compiler and LLVM SDK in different roots.
# No LLVMConfig.cmake or llvm-config executable is required.
set(SWAN_LLVM_ROOT "" CACHE PATH "LLVM installation root")
set(SWAN_LLVM_INCLUDE_HINT "" CACHE PATH "Directory containing llvm/IR/Module.h")
set(SWAN_LLVM_LIBRARY_HINT "" CACHE PATH "Directory containing the LLVM import library")

find_program(SWAN_CLANG_EXECUTABLE NAMES clang clang.exe)
if(NOT SWAN_LLVM_ROOT AND SWAN_CLANG_EXECUTABLE)
    get_filename_component(SWAN_CLANG_BIN "${SWAN_CLANG_EXECUTABLE}" DIRECTORY)
    get_filename_component(SWAN_LLVM_ROOT "${SWAN_CLANG_BIN}" DIRECTORY)
endif()

set(_swan_llvm_roots
    "${SWAN_LLVM_ROOT}"
    "$ENV{LLVM_ROOT}"
    "$ENV{LLVM_HOME}"
    "$ENV{LLVM_PATH}"
    "$ENV{LLVM_INSTALL_DIR}"
    "$ENV{LLVM_DIR}"
    ${CMAKE_PREFIX_PATH}
)
set(_swan_llvm_include_hints
    "${SWAN_LLVM_INCLUDE_HINT}"
    "$ENV{LLVM_INCLUDE_DIR}"
    "$ENV{LLVM_INCLUDE_DIRS}"
)
set(_swan_llvm_library_hints
    "${SWAN_LLVM_LIBRARY_HINT}"
    "$ENV{LLVM_LIBRARY_DIR}"
    "$ENV{LLVM_LIBRARY_DIRS}"
)
foreach(_root IN LISTS _swan_llvm_roots)
    if(_root)
        list(APPEND _swan_llvm_include_hints "${_root}/include")
        list(APPEND _swan_llvm_library_hints "${_root}/lib" "${_root}/lib64")
    endif()
endforeach()

find_path(LLVM_INCLUDE_DIR
    NAMES llvm/IR/Module.h
    HINTS ${_swan_llvm_include_hints}
    PATH_SUFFIXES include
)
if(NOT LLVM_INCLUDE_DIR)
    message(FATAL_ERROR
        "LLVM headers were not found (expected llvm/IR/Module.h). "
        "Set LLVM_INCLUDE_DIR or SWAN_LLVM_INCLUDE_HINT to the LLVM SDK include directory. "
        "Searched roots: ${_swan_llvm_roots}"
    )
endif()

find_library(SWAN_LLVM_LIBRARY
    NAMES LLVM LLVM-23 LLVM-22 LLVM-21 LLVM-20 LLVM-19 LLVM-18
    HINTS ${_swan_llvm_library_hints}
    PATH_SUFFIXES lib lib64
)
if(NOT SWAN_LLVM_LIBRARY)
    message(FATAL_ERROR
        "LLVM import library was not found. Set LLVM_LIBRARY_DIR or SWAN_LLVM_LIBRARY_HINT "
        "to the directory containing the LLVM library."
    )
endif()
message(STATUS "Swan LLVM headers: ${LLVM_INCLUDE_DIR}")
message(STATUS "Swan LLVM library: ${SWAN_LLVM_LIBRARY}")
set(SWAN_LLVM_LIBS "${SWAN_LLVM_LIBRARY}")

# The compiler implementation is C++17. Use the host toolchain to build swan;
# Swan source compilation will use LLVM APIs directly, not a compiler driver.

message(STATUS "Swan version: ${SWAN_VERSION}")
message(STATUS "Swan host C compiler: ${CMAKE_C_COMPILER}")
message(STATUS "Swan host C++ compiler: ${CMAKE_CXX_COMPILER}")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(GNUInstallDirs)
find_package(Threads REQUIRED)

enable_testing()

add_library(swan_runtime STATIC runtime/src/memory.cpp runtime/src/event_log.cpp runtime/src/runtime_context.cpp runtime/src/channel.cpp runtime/Runtime.cpp)
target_include_directories(swan_runtime PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/runtime/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
set_target_properties(swan_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(swan_runtime PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(swan_runtime PUBLIC Threads::Threads)
install(DIRECTORY runtime/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})

add_library(swan_ui_runtime runtime/src/ui.cpp runtime/src/ui_animation.cpp)
target_include_directories(swan_ui_runtime PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/runtime/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_options(swan_ui_runtime PRIVATE -Wall -Wextra -Wpedantic)
set_target_properties(swan_ui_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(swan_ui_runtime PUBLIC swan_runtime)

add_executable(swan_ui_runtime_tests tests/runtime_ui_tests.cpp)
target_link_libraries(swan_ui_runtime_tests PRIVATE swan_ui_runtime)
target_compile_options(swan_ui_runtime_tests PRIVATE -UNDEBUG)
add_test(NAME swan_ui_runtime_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_ui_runtime_tests>)

add_executable(swan_ui_animation_tests tests/runtime_ui_animation_tests.cpp)
target_link_libraries(swan_ui_animation_tests PRIVATE swan_ui_runtime)
target_compile_options(swan_ui_animation_tests PRIVATE -UNDEBUG)
add_test(NAME swan_ui_animation_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_ui_animation_tests>)

add_executable(swan_runtime_memory_tests tests/runtime_memory_tests.cpp)
target_link_libraries(swan_runtime_memory_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_memory_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_memory_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_runtime_memory_tests>)

add_executable(swan_runtime_api_tests tests/runtime_api_tests.cpp)
target_link_libraries(swan_runtime_api_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_api_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_api_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_runtime_api_tests>)

add_executable(swan_runtime_event_log_tests tests/runtime_event_log_tests.cpp)
target_link_libraries(swan_runtime_event_log_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_event_log_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_event_log_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_runtime_event_log_tests>)

add_executable(swan_runtime_context_tests tests/runtime_context_tests.cpp)
target_link_libraries(swan_runtime_context_tests PRIVATE swan_runtime)
target_compile_options(swan_runtime_context_tests PRIVATE -UNDEBUG)
add_test(NAME swan_runtime_context_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_runtime_context_tests>)
set_tests_properties(swan_runtime_context_tests PROPERTIES TIMEOUT 30)

add_library(swan_lexer
    swan/src/Lexer.cpp
)
target_include_directories(swan_lexer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_options(swan_lexer PRIVATE -Wall -Wextra -Wpedantic)

add_library(swan_macro_expansion swan/src/MacroExpansion.cpp)
target_include_directories(swan_macro_expansion PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swan_macro_expansion PUBLIC swan_lexer)
target_compile_options(swan_macro_expansion PRIVATE -Wall -Wextra -Wpedantic)

add_library(swan_parser swan/src/Parser.cpp)
target_include_directories(swan_parser PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swan_parser PUBLIC swan_lexer)
target_compile_options(swan_parser PRIVATE -Wall -Wextra -Wpedantic)

add_library(swan_semantic swan/src/SemanticAnalyzer.cpp swan/src/TraitResolution.cpp)
target_include_directories(swan_semantic PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swan_semantic PUBLIC swan_parser)
target_compile_options(swan_semantic PRIVATE -Wall -Wextra -Wpedantic)

add_library(swan_ir
    swan/src/IR.cpp
)

target_include_directories(swan_ir PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(swan_ir PUBLIC swan_semantic)

target_compile_options(swan_ir PRIVATE -Wall -Wextra -Wpedantic)

add_library(swan_optimizer swan/src/Optimizer.cpp)
target_include_directories(swan_optimizer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swan_optimizer PUBLIC swan_ir)
target_compile_options(swan_optimizer PRIVATE -Wall -Wextra -Wpedantic)

# Native code generation is implemented exclusively by the LLVM backend.

add_executable(swan_ir_optimizer_tests tests/ir_optimizer_tests.cpp)
target_link_libraries(swan_ir_optimizer_tests PRIVATE swan_optimizer)
target_compile_options(swan_ir_optimizer_tests PRIVATE -UNDEBUG)
add_test(NAME swan_ir_optimizer_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_ir_optimizer_tests>)

add_library(swan_compiler swan/src/Compiler.cpp)
target_include_directories(swan_compiler PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_link_libraries(swan_compiler PUBLIC swan_optimizer swan_macro_expansion)
target_compile_options(swan_compiler PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(swan_compiler PRIVATE
    SWAN_STDLIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/stdlib"
    SWAN_INSTALL_STDLIB_DIR="${CMAKE_INSTALL_FULL_DATADIR}/swan/stdlib"
)

add_executable(swan-lex swan/tools/swan-lex.cpp)
target_link_libraries(swan-lex PRIVATE swan_lexer)
target_compile_definitions(swan-lex PRIVATE SWAN_VERSION="${SWAN_VERSION}")

add_executable(swan swan/tools/swan.cpp)
target_link_libraries(swan PRIVATE swan_compiler)
target_compile_definitions(swan PRIVATE SWAN_VERSION="${SWAN_VERSION}")
add_dependencies(swan swan_runtime swan_ui_runtime)
target_compile_definitions(swan PRIVATE
    SWAN_RUNTIME_LIBRARY_PATH="$<TARGET_FILE:swan_runtime>"
    SWAN_INSTALL_RUNTIME_LIBRARY_PATH="${CMAKE_INSTALL_FULL_LIBDIR}/${CMAKE_STATIC_LIBRARY_PREFIX}swan_runtime${CMAKE_STATIC_LIBRARY_SUFFIX}"
    SWAN_RUNTIME_LIBRARY_FILENAME="$<TARGET_FILE_NAME:swan_runtime>"
    SWAN_UI_RUNTIME_LIBRARY_PATH="$<TARGET_FILE:swan_ui_runtime>"
    SWAN_UI_RUNTIME_LIBRARY_FILENAME="$<TARGET_FILE_NAME:swan_ui_runtime>"
    SWAN_INSTALL_LIBDIR="${CMAKE_INSTALL_LIBDIR}"
)

add_executable(swan_compiler_tests tests/compiler_tests.cpp)
target_link_libraries(swan_compiler_tests PRIVATE swan_compiler)
target_compile_options(swan_compiler_tests PRIVATE -UNDEBUG)
target_compile_definitions(swan_compiler_tests PRIVATE
    SWAN_TEST_STDLIB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/stdlib"
)
add_test(NAME swan_compiler_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_compiler_tests>)

add_executable(swan_lexer_tests tests/lexer_tests.cpp)
target_link_libraries(swan_lexer_tests PRIVATE swan_lexer)
target_compile_options(swan_lexer_tests PRIVATE -UNDEBUG)
add_test(NAME swan_lexer_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_lexer_tests>)

add_executable(swan_semantic_tests tests/semantic_tests.cpp)
target_link_libraries(swan_semantic_tests PRIVATE swan_semantic)
target_compile_options(swan_semantic_tests PRIVATE -UNDEBUG)
add_test(NAME swan_semantic_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_semantic_tests>)

add_executable(swan_ir_tests tests/ir_tests.cpp)

target_link_libraries(swan_ir_tests PRIVATE swan_ir)

target_compile_options(swan_ir_tests PRIVATE -UNDEBUG)

add_test(NAME swan_ir_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_ir_tests>)

add_executable(swan_parser_smoke tests/parser_smoke.cpp)
target_link_libraries(swan_parser_smoke PRIVATE swan_parser)
target_compile_options(swan_parser_smoke PRIVATE -UNDEBUG)
add_test(NAME swan_parser_smoke COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_parser_smoke>)

# Exercise the actual command-line programs, not only their underlying libraries.
add_test(NAME swan_valid_source
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1
        -Program $<TARGET_FILE:swan>
        -ArgumentList ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.swan
)
add_test(NAME swan_eui_import
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/eui_smoke_test.ps1
        -Program $<TARGET_FILE:swan>
        -Source ${CMAKE_CURRENT_SOURCE_DIR}/examples/eui_smoke.swan
        -Output ${CMAKE_CURRENT_BINARY_DIR}/eui_smoke_test.exe
        -Stdlib ${CMAKE_CURRENT_SOURCE_DIR}/stdlib
)
add_test(NAME swan_std_sort
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/std_sort_test.ps1
        -Program $<TARGET_FILE:swan>
        -Source ${CMAKE_CURRENT_SOURCE_DIR}/examples/std_sort.swan
        -Output ${CMAKE_CURRENT_BINARY_DIR}/std_sort_test.exe
)
add_test(NAME swan_multiple_sources
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1
        -Program $<TARGET_FILE:swan>
        -ArgumentList ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.swan ${CMAKE_CURRENT_SOURCE_DIR}/examples/hello.swan
)
add_test(NAME swan_invalid_source
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.ps1
        -Program $<TARGET_FILE:swan>
        -Source ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/invalid.swan
        -ExpectedExit 1
)
add_test(NAME swan_missing_file
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.ps1
        -Program $<TARGET_FILE:swan>
        -Source ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/does-not-exist.swan
        -ExpectedExit 2
)
add_test(NAME swan_rejects_c_emission
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.ps1
        -Program $<TARGET_FILE:swan>
        -Source --emit-c
        -ExpectedExit 2
)
add_test(NAME swan_version COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan> -ArgumentList --version)
set_tests_properties(swan_version PROPERTIES PASS_REGULAR_EXPRESSION "swan ${SWAN_VERSION}")
add_test(NAME swan_help COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan> -ArgumentList --help)
set_tests_properties(swan_help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: swan")
add_test(NAME swan_lex_version COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan-lex> -ArgumentList --version)
set_tests_properties(swan_lex_version PROPERTIES PASS_REGULAR_EXPRESSION "swan-lex ${SWAN_VERSION}")
add_test(NAME swan_lex_help COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan-lex> -ArgumentList --help)
set_tests_properties(swan_lex_help PROPERTIES PASS_REGULAR_EXPRESSION "Usage: swan-lex")
add_test(NAME swan_lex_unknown_option
    COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/cli_test.ps1
        -Program $<TARGET_FILE:swan-lex>
        -Source --unknown
        -ExpectedExit 2
)


option(SWAN_ENABLE_FUZZING "Build the libFuzzer lexer and parser targets" OFF)
if(SWAN_ENABLE_FUZZING)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "SWAN_ENABLE_FUZZING requires Clang with libFuzzer support.")
    endif()

    target_compile_options(swan_lexer PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)
    target_compile_options(swan_parser PRIVATE -fsanitize=fuzzer-no-link,address,undefined -fno-omit-frame-pointer)

    add_executable(swan_lexer_fuzz tests/lexer_fuzz.cpp)
    target_link_libraries(swan_lexer_fuzz PRIVATE swan_lexer)
    target_compile_options(swan_lexer_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
        -fno-omit-frame-pointer
        -Wall -Wextra -Wpedantic
    )
    target_link_options(swan_lexer_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
    )

    add_executable(swan_parser_fuzz tests/parser_fuzz.cpp)
    target_link_libraries(swan_parser_fuzz PRIVATE swan_parser swan_lexer)
    target_compile_options(swan_parser_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
        -fno-omit-frame-pointer
        -Wall -Wextra -Wpedantic
    )
    target_link_options(swan_parser_fuzz PRIVATE
        -fsanitize=fuzzer,address,undefined
    )
endif()

install(TARGETS swan_ui_runtime swan_lexer swan_macro_expansion swan_parser swan_semantic swan_ir swan_optimizer swan_compiler swan_runtime swan-lex swan
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)
install(DIRECTORY swan/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY runtime/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(DIRECTORY stdlib/ DESTINATION ${CMAKE_INSTALL_DATADIR}/swan/stdlib)
install(FILES LICENSE DESTINATION .)
install(FILES README.md LEARNING_GUIDE.md docs/binary-releases.md runtime/README.md
    DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/swan
)

# Relocatable runtime lookup for extracted release archives.
if(APPLE)
    set_target_properties(swan PROPERTIES INSTALL_RPATH "@loader_path/../${CMAKE_INSTALL_LIBDIR}")
elseif(UNIX)
    set_target_properties(swan PROPERTIES INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}")
endif()

# SIL optimizer is independently buildable and testable.
add_library(swan_sil_optimizer
    swan/src/SIL.cpp
    swan/src/PipelineStage.cpp
)
target_include_directories(swan_sil_optimizer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_compile_options(swan_sil_optimizer PRIVATE -Wall -Wextra -Wpedantic)

# Modular compiler pipeline stages. Each input-bearing API performs the corresponding
# lowering, analysis, verification, optimization, or backend operation.
add_library(swan_compiler_pipeline
    swan/src/SourceManagerAndModuleResolver.cpp
    swan/src/HIR.cpp
    swan/src/THIR.cpp
    swan/src/THIROptimizer.cpp
    swan/src/MIR.cpp
    swan/src/CMMSourcePipeline.cpp
    swan/src/CMMAnalysis.cpp
    swan/src/CMMStoragePlanner.cpp
    swan/src/CMMOperations.cpp
    swan/src/CMMVerifier.cpp
    swan/src/Monomorphization.cpp
    swan/src/LLVMIR.cpp
    swan/src/LLVMBackend.cpp
    swan/src/Linker.cpp
    swan/src/Emitter.cpp
    swan/src/PassManager.cpp
)
target_include_directories(swan_compiler_pipeline PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/swan/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_include_directories(swan_compiler_pipeline SYSTEM PUBLIC ${LLVM_INCLUDE_DIR})
target_compile_options(swan_compiler_pipeline PRIVATE -Wall -Wextra -Wpedantic)
target_compile_definitions(swan_compiler_pipeline PRIVATE SWAN_HAS_LLVM=1)
target_link_libraries(swan_compiler_pipeline PUBLIC ${SWAN_LLVM_LIBS} swan_sil_optimizer swan_ir)
target_link_libraries(swan_compiler PUBLIC swan_compiler_pipeline)

add_executable(swan_llvm_ir_tests tests/llvm_ir_tests.cpp)
target_link_libraries(swan_llvm_ir_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_llvm_ir_tests PRIVATE -UNDEBUG)
add_test(NAME swan_llvm_ir_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_llvm_ir_tests>)


add_executable(swan_macro_expansion_tests tests/macro_expansion_tests.cpp)
target_link_libraries(swan_macro_expansion_tests PRIVATE swan_macro_expansion swan_parser)
target_compile_options(swan_macro_expansion_tests PRIVATE -UNDEBUG)
add_test(NAME swan_macro_expansion_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_macro_expansion_tests>)

add_executable(swan_source_manager_tests tests/source_manager_tests.cpp)
target_link_libraries(swan_source_manager_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_source_manager_tests PRIVATE -UNDEBUG)
add_test(NAME swan_source_manager_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_source_manager_tests>)

add_executable(swan_module_resolver_tests tests/module_resolver_tests.cpp)
target_link_libraries(swan_module_resolver_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_module_resolver_tests PRIVATE -UNDEBUG)
add_test(NAME swan_module_resolver_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_module_resolver_tests>)

add_executable(swan_monomorphization_tests tests/monomorphization_tests.cpp)
target_link_libraries(swan_monomorphization_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_monomorphization_tests PRIVATE -UNDEBUG)
add_test(NAME swan_monomorphization_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_monomorphization_tests>)

add_executable(swan_sil_optimizer_tests tests/sil_optimizer_tests.cpp)
target_link_libraries(swan_sil_optimizer_tests PRIVATE swan_sil_optimizer)
target_compile_options(swan_sil_optimizer_tests PRIVATE -UNDEBUG)
add_test(NAME swan_sil_optimizer_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_sil_optimizer_tests>)

add_executable(swan_mir_tests tests/mir_tests.cpp)
target_link_libraries(swan_mir_tests PRIVATE swan_compiler_pipeline)
target_compile_options(swan_mir_tests PRIVATE -UNDEBUG)
add_test(NAME swan_mir_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_mir_tests>)

add_executable(swan_compiler_pipeline_tests tests/pipeline_skeleton_tests.cpp)
target_link_libraries(swan_compiler_pipeline_tests PRIVATE swan_compiler_pipeline swan_semantic)
target_compile_options(swan_compiler_pipeline_tests PRIVATE -UNDEBUG)
add_test(NAME swan_compiler_pipeline_tests COMMAND pwsh -NoProfile -File ${CMAKE_CURRENT_SOURCE_DIR}/tests/run-executable.ps1 -Program $<TARGET_FILE:swan_compiler_pipeline_tests>)

install(TARGETS swan_sil_optimizer swan_compiler_pipeline
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
)


option(SWAN_ENABLE_RUNTIME_SANITIZERS
    "Build the Swan runtime and its tests with AddressSanitizer and UndefinedBehaviorSanitizer"
    OFF
)
if(SWAN_ENABLE_RUNTIME_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        message(FATAL_ERROR "Runtime sanitizers require Clang or GCC.")
    endif()
    foreach(target swan_runtime swan_runtime_memory_tests swan_runtime_api_tests swan_runtime_event_log_tests swan_runtime_context_tests swan_ui_runtime swan_ui_runtime_tests swan_ui_animation_tests)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=all
        )
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endforeach()
endif()
