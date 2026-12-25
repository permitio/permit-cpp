# Each file has a line that must not compile, and beside it the right one. The build compiles the
# right one, so nothing else in the file is wrong, and the test tries the bad one.
function(permit_must_not_compile name)
  add_library(compile_fail_${name}_right OBJECT ${name}.cpp)
  add_library(compile_fail_${name} OBJECT EXCLUDE_FROM_ALL ${name}.cpp)
  target_compile_definitions(compile_fail_${name} PRIVATE PERMIT_BAD_LINE)
  foreach(target compile_fail_${name}_right compile_fail_${name})
    target_compile_features(${target} PRIVATE cxx_std_17)
    # clang-tidy would report the bad line.
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF EXPORT_COMPILE_COMMANDS OFF)
    target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/include")
  endforeach()

  # It passes if the compiler reports an error in this file. These targets do not turn warnings into
  # errors, because a warning would pass too.
  add_test(NAME compile_fail.${name} COMMAND "${CMAKE_COMMAND}" --build "${PROJECT_BINARY_DIR}"
                                             --config $<CONFIG> --target compile_fail_${name})
  set_tests_properties(
    compile_fail.${name}
    PROPERTIES PASS_REGULAR_EXPRESSION "${name}\\.cpp[^\n]*error( C[0-9]+)?:"
               RESOURCE_LOCK permit_build_folder
               TIMEOUT 120)
endfunction()

permit_must_not_compile(client_options_print)
permit_must_not_compile(field_bool_from_integer)
permit_must_not_compile(field_bool_from_text)
permit_must_not_compile(field_empty_braces)
permit_must_not_compile(field_integer_from_bool)
permit_must_not_compile(field_integer_from_fraction)
permit_must_not_compile(field_not_clearable)
permit_must_not_compile(json_braces)
permit_must_not_compile(json_character)
permit_must_not_compile(json_member_empty_braces)
permit_must_not_compile(json_member_list_of_one)
permit_must_not_compile(json_member_list_of_two)
permit_must_not_compile(json_member_object)
permit_must_not_compile(json_pointer)
permit_must_not_compile(secret_print)
