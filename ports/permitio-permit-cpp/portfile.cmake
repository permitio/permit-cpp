vcpkg_check_linkage(ONLY_STATIC_LIBRARY)

# scripts/update_port.sh writes the checksum after each release.
vcpkg_download_distfile(
    ARCHIVE
    URLS "https://github.com/permitio/permit-cpp/releases/download/v${VERSION}/permit-cpp-${VERSION}.tar.gz"
    FILENAME "permit-cpp-${VERSION}.tar.gz"
    SHA512 95513928b0e48d8421c6203a307ef62a4b7c2d2127cc723420b74510ac854702b5c3265e1f4b53ebe66f9e95f663f4efe048f78f8843ab9321adb6592ce28b4e
)
vcpkg_extract_source_archive(SOURCE_PATH ARCHIVE "${ARCHIVE}")

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DBUILD_TESTING=OFF
        -DPERMIT_USE_SYSTEM_JSON=ON
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME Permit CONFIG_PATH lib/cmake/Permit)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include" "${CURRENT_PACKAGES_DIR}/debug/share")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE" "${SOURCE_PATH}/NOTICE")
