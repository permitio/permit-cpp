include(CMakeFindDependencyMacro)
find_dependency(ZLIB)
find_dependency(Qt6 6.4 COMPONENTS Core Gui Network)
include("${CMAKE_CURRENT_LIST_DIR}/PermitTargets.cmake")
