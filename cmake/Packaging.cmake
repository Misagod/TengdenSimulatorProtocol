# Produce two deliberately separate deliverables from the same build:
# a host-relative plugin archive and a conventional Agent installer.
set(CPACK_PACKAGE_VENDOR "Tengden")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY
    "Tengden simulator protocol plugin and launch agent")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}/packages")
set(CPACK_PACKAGE_CHECKSUM SHA256)
set(CPACK_PACKAGING_INSTALL_PREFIX "/")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "TengdenLaunchAgent")
set(CPACK_GENERATOR "ZIP;NSIS")

set(_tengden_package_arch "${CMAKE_SYSTEM_PROCESSOR}")
if(_tengden_package_arch MATCHES "^(AMD64|amd64|x86_64)$")
    set(_tengden_package_arch "x86_64")
elseif(_tengden_package_arch MATCHES "^(ARM64|aarch64)$")
    set(_tengden_package_arch "arm64")
endif()

set(TENGDEN_PLUGIN_PACKAGE_FILE_NAME
    "TengdenSimulatorProtocol-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${_tengden_package_arch}")
set(TENGDEN_AGENT_PACKAGE_FILE_NAME
    "TengdenLaunchAgent-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${_tengden_package_arch}-Setup")

set(CPACK_PACKAGE_EXECUTABLES
    "tengden_launch_agent" "Tengden Launch Agent")
set(CPACK_NSIS_DISPLAY_NAME "Tengden Launch Agent")
set(CPACK_NSIS_PACKAGE_NAME "Tengden Launch Agent")
set(CPACK_NSIS_UNINSTALL_NAME "Uninstall Tengden Launch Agent")
set(CPACK_NSIS_INSTALL_ROOT "$PROGRAMFILES64")
set(CPACK_NSIS_MUI_ICON
    "${CMAKE_SOURCE_DIR}/launch_agent/assets/installer.ico")
set(CPACK_NSIS_MUI_UNIICON
    "${CMAKE_SOURCE_DIR}/launch_agent/assets/installer.ico")
set(CPACK_NSIS_INSTALLED_ICON_NAME
    "bin\\\\tengden_launch_agent.exe")
set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
set(CPACK_NSIS_MODIFY_PATH OFF)

# Keep the live configuration outside the install manifest. The installer
# creates it once from the shipped example, while upgrades and uninstall leave
# the machine-specific settings untouched.
set(CPACK_NSIS_EXTRA_INSTALL_COMMANDS [[
  IfFileExists \"$INSTDIR\\config\\launch-agent.json\" +2 0
  CopyFiles /SILENT \"$INSTDIR\\config\\launch-agent.example.json\" \"$INSTDIR\\config\\launch-agent.json\"
  System::Call 'shell32::SHChangeNotify(i 0x08000000, i 0, p 0, p 0)'
]])
set(CPACK_NSIS_EXTRA_UNINSTALL_COMMANDS [[
  DeleteRegValue HKCU \"Software\\Microsoft\\Windows\\CurrentVersion\\Run\" \"TengdenLaunchAgent\"
]])

configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/PackageConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/TengdenPackageConfig.cmake"
    @ONLY)
set(CPACK_PROJECT_CONFIG_FILE
    "${CMAKE_CURRENT_BINARY_DIR}/TengdenPackageConfig.cmake")
include(CPack)

add_custom_target(pack
    COMMAND "${CMAKE_CPACK_COMMAND}"
        --config "${CMAKE_BINARY_DIR}/CPackConfig.cmake"
        -C "$<CONFIG>"
    DEPENDS tengden_simulator_protocol tengden_launch_agent
    USES_TERMINAL
    VERBATIM)

unset(_tengden_package_arch)
