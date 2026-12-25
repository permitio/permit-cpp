# How this repository compiles its own targets. Nothing of it reaches a user of the library.

if(PERMIT_USE_SYSTEM_JSON)
  set(permit_json_folder
      "$<TARGET_PROPERTY:nlohmann_json::nlohmann_json,INTERFACE_INCLUDE_DIRECTORIES>")
else()
  set(permit_json_folder "${PROJECT_SOURCE_DIR}/third_party")
endif()

# Sets the warnings and the language of a target.
function(permit_compile_options target)
  set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8 $<$<BOOL:${PERMIT_WERROR}>:/WX>)
    # MSVC warns about std::getenv, and its other function is not in the standard.
    target_compile_definitions(${target} PRIVATE NOMINMAX _CRT_SECURE_NO_WARNINGS)
  else()
    target_compile_options(
      ${target}
      PRIVATE -Wall
              -Wextra
              -Wpedantic
              -Wconversion
              -Wsign-conversion
              -Wshadow
              -Wnon-virtual-dtor
              $<$<BOOL:${PERMIT_WERROR}>:-Werror>)
  endif()
endfunction()

# Makes a program of this repository that also sees the private headers in src/ and nlohmann/json.
function(permit_internal_program target)
  permit_compile_options(${target})
  target_link_libraries(${target} PRIVATE Permit::Permit)
  target_include_directories(${target} PRIVATE "${PROJECT_SOURCE_DIR}/src"
                                               "${PROJECT_SOURCE_DIR}/tests")
  target_include_directories(${target} SYSTEM PRIVATE "${permit_json_folder}")
endfunction()
