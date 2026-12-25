# Calls the SDK by the names of ir.json. It does not see the private headers of src/, because also
# programs outside of this repository use its files.
add_library(
  permit_dispatcher STATIC
  access_requests.cpp
  api_keys.cpp
  audit_logs.cpp
  auth_zen.cpp
  calls.cpp
  condition_set_rules.cpp
  condition_sets.cpp
  dispatcher.cpp
  elements.cpp
  elements_configs.cpp
  environments.cpp
  groups.cpp
  pdps.cpp
  permit.cpp
  policy_guards.cpp
  projects.cpp
  proxy_configs.cpp
  relationship_tuples.cpp
  resource_action_groups.cpp
  resource_actions.cpp
  resource_attributes.cpp
  resource_instances.cpp
  resource_relations.cpp
  resource_roles.cpp
  resources.cpp
  role_assignments.cpp
  roles.cpp
  tenants.cpp
  user_attributes.cpp
  user_invites.cpp
  users.cpp
  values.cpp
  ${PERMIT_GENERATED_TEST_SOURCES})
permit_compile_options(permit_dispatcher)
target_link_libraries(permit_dispatcher PUBLIC Permit::Permit)
target_include_directories(permit_dispatcher PUBLIC "${PROJECT_SOURCE_DIR}/tests")
target_include_directories(permit_dispatcher SYSTEM PUBLIC "${permit_json_folder}")

target_sources(permit_tests PRIVATE calls_test.cpp dispatcher_test.cpp)
target_link_libraries(permit_tests PRIVATE permit_dispatcher)

# One test for each wire case, and one for each service. run.py starts it with the stub server.
add_executable(permit_conformance cases.cpp conformance_test.cpp coverage_test.cpp)
permit_compile_options(permit_conformance)
target_compile_definitions(permit_conformance
                           PRIVATE PERMIT_API_SPECS="${PROJECT_SOURCE_DIR}/api-specs")
target_link_libraries(permit_conformance PRIVATE permit_dispatcher CURL::libcurl GTest::gmock)

find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
add_test(NAME permit_conformance COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/run.py"
                                         $<TARGET_FILE:permit_conformance>)
add_test(NAME permit_conformance_runner
         COMMAND Python3::Interpreter -B "${CMAKE_CURRENT_SOURCE_DIR}/test_run.py")
set_tests_properties(permit_conformance PROPERTIES TIMEOUT 600)
set_tests_properties(permit_conformance_runner PROPERTIES TIMEOUT 60)
