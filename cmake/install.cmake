# Install source targets: SDK libraries must be built with the consuming
# application's architecture, sdkconfig and project-specific board settings.
include(CMakePackageConfigHelpers)
set(_sdk_dir "share/rpesp")
set(_package_dir "lib/cmake/rpesp")
configure_package_config_file(cmake/rpespConfig.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/rpespConfig.cmake"
    INSTALL_DESTINATION "${_package_dir}" PATH_VARS _sdk_dir)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/rpespConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMajorVersion ARCH_INDEPENDENT)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/rpespConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/rpespConfigVersion.cmake" DESTINATION "${_package_dir}")
install(FILES LICENSE DESTINATION "${_sdk_dir}")
install(DIRECTORY rp2350 esp32c5 shared DESTINATION "${_sdk_dir}"
    FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h" PATTERN "*.cpp" PATTERN "CMakeLists.txt")
install(FILES cmake/profile.cmake cmake/targets.cmake DESTINATION "${_sdk_dir}/cmake")
install(DIRECTORY rust DESTINATION "${_sdk_dir}" FILES_MATCHING PATTERN "Cargo.toml" PATTERN "*.rs")
install(FILES examples/rp/include/rpesp.h DESTINATION "${_sdk_dir}/boards")
