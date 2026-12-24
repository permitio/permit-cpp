include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS -fsanitize=fuzzer)
check_cxx_source_compiles(
  "#include <cstddef>
   #include <cstdint>
   extern \"C\" int LLVMFuzzerTestOneInput(const std::uint8_t*, std::size_t) { return 0; }"
  PERMIT_HAS_LIBFUZZER)
unset(CMAKE_REQUIRED_FLAGS)
if(NOT PERMIT_HAS_LIBFUZZER)
  message(FATAL_ERROR "${CMAKE_CXX_COMPILER} has no libFuzzer. Set CXX to the clang++ of LLVM, and "
                      "use a new build folder.")
endif()

# Makes the program fuzz_<name> of <name>.cpp, which defines LLVMFuzzerTestOneInput.
function(permit_fuzz_target name)
  add_executable(fuzz_${name} ${name}.cpp)
  permit_internal_program(fuzz_${name})
  target_link_options(fuzz_${name} PRIVATE -fsanitize=fuzzer)
endfunction()

permit_fuzz_target(json_reader)
permit_fuzz_target(url)
