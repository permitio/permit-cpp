# Each file is a program that uses only the public headers.
foreach(
  example IN
  ITEMS access_requests
        api_keys
        audit_logs
        auth_zen
        check
        condition_set_rules
        condition_sets
        elements
        elements_configs
        environments
        groups
        pdps
        policy_guards
        projects
        proxy_configs
        relationship_tuples
        resource_action_groups
        resource_actions
        resource_attributes
        resource_instances
        resource_relations
        resource_roles
        resources
        role_assignments
        roles
        tenants
        user_attributes
        user_invites
        users)
  add_executable(example_${example} ${example}.cpp)
  permit_compile_options(example_${example})
  target_link_libraries(example_${example} PRIVATE Permit::Permit)
endforeach()
