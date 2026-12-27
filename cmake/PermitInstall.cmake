# The installed files, which find_package(Permit) reads.
include(CMakePackageConfigHelpers)
include(GNUInstallDirs)

set(permit_package_folder "${CMAKE_INSTALL_LIBDIR}/cmake/Permit")

install(
  TARGETS permit
  EXPORT PermitTargets
  ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
  INCLUDES
  DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(DIRECTORY include/permit DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
# NOTICE has the licence of nlohmann/json, whose code is in the library.
install(FILES LICENSE NOTICE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/permit")
install(
  EXPORT PermitTargets
  NAMESPACE Permit::
  DESTINATION "${permit_package_folder}")

configure_package_config_file(cmake/PermitConfig.cmake.in PermitConfig.cmake
                              INSTALL_DESTINATION "${permit_package_folder}")
write_basic_package_version_file(PermitConfigVersion.cmake COMPATIBILITY SameMajorVersion)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/PermitConfig.cmake"
              "${CMAKE_CURRENT_BINARY_DIR}/PermitConfigVersion.cmake"
        DESTINATION "${permit_package_folder}")
