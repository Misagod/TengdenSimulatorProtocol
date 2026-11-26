cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(DataRelayTengdenSimulatorProtocol VERSION 0.7.1 LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

include(GNUInstallDirs)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY
        "$<1:${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}>")
    set(CMAKE_LIBRARY_OUTPUT_DIRECTORY
        "$<1:${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}>")
    set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY
        "$<1:${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}>")
endif()

set(DATARELAY_SDK_ROOT "$ENV{DATARELAY_SDK_ROOT}" CACHE PATH
    "Installed Data Relay SDK prefix")
set(MD3_ROOT "$ENV{MD3_ROOT}" CACHE PATH
    "Installed md3 package prefix (for example D:/DevelopKits/vendor/md3)")
if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()
if(DATARELAY_SDK_ROOT)
    list(PREPEND CMAKE_PREFIX_PATH "${DATARELAY_SDK_ROOT}")
endif()
if(MD3_ROOT)
    list(PREPEND CMAKE_PREFIX_PATH "${MD3_ROOT}")
endif()

set(CMAKE_DEBUG_POSTFIX "d" CACHE STRING
    "Filename postfix for Debug libraries")

find_package(Qt6 6.9 REQUIRED COMPONENTS Core Network)
find_package(ZLIB QUIET)
if(TARGET ZLIB::ZLIB)
    set(TENGDEN_ZLIB_TARGET ZLIB::ZLIB)
else()
    find_package(Qt6ZlibPrivate 6.9 CONFIG REQUIRED)
    set(TENGDEN_ZLIB_TARGET Qt6::ZlibPrivate)
endif()
if(NOT TARGET DataRelay::Sdk)
    find_package(DataRelaySdk 3.0 CONFIG REQUIRED)
endif()
if(NOT DataRelaySdk_API_VERSION EQUAL 4)
    message(FATAL_ERROR
        "Tengden Simulator Protocol requires DataRelaySdk API 4; found ${DataRelaySdk_API_VERSION}")
endif()
if(NOT DataRelaySdk_ABI_VERSION EQUAL 7)
    message(FATAL_ERROR
        "Tengden Simulator Protocol requires DataRelaySdk ABI 7; found ${DataRelaySdk_ABI_VERSION}")
endif()
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    qt_standard_project_setup(REQUIRES 6.9)
endif()

function(tengden_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE
            -Wall
            -Wextra
            -Wpedantic)
    endif()
endfunction()

add_library(tengden_launch_agent_protocol STATIC
    agent_protocol/agent_messages.hpp
    agent_protocol/agent_messages.cpp
    agent_protocol/frame_codec.hpp
    agent_protocol/frame_codec.cpp
    agent_protocol/message_codec.hpp
    agent_protocol/message_codec.cpp)
target_include_directories(tengden_launch_agent_protocol PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(tengden_launch_agent_protocol PUBLIC Qt6::Core)
set_target_properties(tengden_launch_agent_protocol PROPERTIES
    POSITION_INDEPENDENT_CODE ON)
tengden_enable_warnings(tengden_launch_agent_protocol)

add_library(tengden_simulator_protocol_core STATIC
    agent_control/agent_registry.cpp
    agent_control/agent_registry.hpp
    agent_control/launch_coordinator.cpp
    agent_control/launch_coordinator.hpp
    agent_control/launch_plan.cpp
    agent_control/launch_plan.hpp
    agent_control/stop_coordinator.cpp
    agent_control/stop_coordinator.hpp
    aircraft/ckt0/ckt0_message_encoder.cpp
    aircraft/ckt0/ckt0_message_encoder.hpp
    aircraft/ckt0/protocol_def/FlowControl.h
    engine/engine_message_encoder.cpp
    engine/engine_message_encoder.hpp
    engine/protocol_def/Initialization.h
    configuration/plugin_config.cpp
    configuration/plugin_config.hpp
    core/aircraft_encoder_registry.cpp
    core/aircraft_encoder_registry.hpp
    core/aircraft_code.hpp
    core/control_request_router.cpp
    core/control_request_router.hpp
    core/control_request.hpp
    core/control_status.hpp
    core/output_channel.hpp
    core/request_parser.cpp
    core/request_parser.hpp
    core/request_validator.cpp
    core/request_validator.hpp
    core/response_factory.cpp
    core/response_factory.hpp
    scenario/scenario_parser.cpp
    scenario/scenario_parser.hpp
    scenario/scenario_resolver.cpp
    scenario/scenario_resolver.hpp
    scenario/scenario_types.hpp
    scenario/zip_archive_reader.cpp
    scenario/zip_archive_reader.hpp
    tengden_simulator_protocol.cpp
    tengden_simulator_protocol.hpp
    training/aircraft_snapshot.cpp
    training/aircraft_snapshot.hpp
    training/software_status_reporter.cpp
    training/software_status_reporter.hpp
    training/training_aircraft.cpp
    training/training_aircraft.hpp
    training/training_context.cpp
    training/training_context.hpp
    training/training_manager.cpp
    training/training_manager.hpp
)
target_include_directories(tengden_simulator_protocol_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(tengden_simulator_protocol_core PUBLIC
    DataRelay::Sdk Qt6::Network ${TENGDEN_ZLIB_TARGET}
    tengden_launch_agent_protocol)
set_target_properties(tengden_simulator_protocol_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON)
tengden_enable_warnings(tengden_simulator_protocol_core)

if(MSVC)
    foreach(target
        tengden_launch_agent_protocol
        tengden_simulator_protocol_core)
        target_compile_options(${target} PRIVATE
            $<$<CONFIG:Debug>:/Zi>)
    endforeach()
endif()

qt_add_plugin(tengden_simulator_protocol SHARED
    CLASS_NAME TengdenSimulatorProtocolPlugin
    tengden_simulator_protocol_plugin.cpp)
target_link_libraries(tengden_simulator_protocol PRIVATE
    tengden_simulator_protocol_core)
tengden_enable_warnings(tengden_simulator_protocol)
if(MSVC)
    target_compile_options(tengden_simulator_protocol PRIVATE
        $<$<CONFIG:Debug>:/Zi>)
    target_link_options(tengden_simulator_protocol PRIVATE
        $<$<CONFIG:Debug>:/DEBUG:FULL>)
endif()
set(_tengden_previous_default_install_component
    "${CMAKE_INSTALL_DEFAULT_COMPONENT_NAME}")
set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME Plugin)
datarelay_configure_plugin(tengden_simulator_protocol)
if(_tengden_previous_default_install_component)
    set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME
        "${_tengden_previous_default_install_component}")
else()
    unset(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME)
endif()
unset(_tengden_previous_default_install_component)

if(WIN32)
    enable_language(RC)
    find_package(Qt6 6.9 REQUIRED COMPONENTS
        LinguistTools Quick Widgets)
    find_package(md3 CONFIG REQUIRED)
    add_library(tengden_launch_agent_core STATIC
        launch_agent/agent_config.hpp
        launch_agent/agent_config.cpp
        launch_agent/agent_ui_model.hpp
        launch_agent/agent_ui_model.cpp
        launch_agent/connection_client.hpp
        launch_agent/connection_client.cpp
        launch_agent/file_logger.hpp
        launch_agent/file_logger.cpp
        launch_agent/language_manager.hpp
        launch_agent/language_manager.cpp
        launch_agent/launch_executor.hpp
        launch_agent/launch_executor.cpp
        launch_agent/window_chrome_hit_test.hpp
        launch_agent/window_chrome_hit_test.cpp
        launch_agent/windows_process_manager.hpp
        launch_agent/windows_process_manager.cpp)
    target_include_directories(tengden_launch_agent_core PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(tengden_launch_agent_core PUBLIC
        tengden_launch_agent_protocol Qt6::Network Shell32)
    tengden_enable_warnings(tengden_launch_agent_core)
    qt_add_executable(tengden_launch_agent WIN32
        launch_agent/main.cpp
        launch_agent/application_controller.hpp
        launch_agent/application_controller.cpp
        launch_agent/assets/launch_agent.rc)
    set_source_files_properties(launch_agent/assets/launch_agent.rc
        PROPERTIES OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/launch_agent/assets/agent.ico")
    target_include_directories(tengden_launch_agent PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/launch_agent")
    set_source_files_properties(
        launch_agent/qml/LayoutMetrics.qml
        launch_agent/qml/Motion.qml
        PROPERTIES QT_QML_SINGLETON_TYPE TRUE)
    qt_add_qml_module(tengden_launch_agent
        URI Tengden.LaunchAgent
        VERSION 1.0
        QML_FILES
        launch_agent/qml/LayoutMetrics.qml
        launch_agent/qml/Motion.qml
        launch_agent/qml/Main.qml
        launch_agent/qml/components/ResponsiveLayoutTransition.qml
        SOURCES
        launch_agent/native_chrome_window.hpp
        launch_agent/native_chrome_window.cpp)
    qt_add_resources(tengden_launch_agent launch_agent_assets
        PREFIX "/launch_agent"
        BASE "launch_agent/assets"
        FILES
        launch_agent/assets/agent.ico)
    qt_add_resources(tengden_launch_agent launch_agent_fonts
        PREFIX "/fonts"
        BASE "launch_agent/assets/fonts"
        FILES
        launch_agent/assets/fonts/Roboto-Variable.ttf
        launch_agent/assets/fonts/Roboto_OFL.txt
        launch_agent/assets/fonts/HarmonyOS_Sans_SC_Regular.ttf
        launch_agent/assets/fonts/HarmonyOS_Sans_SC_Medium.ttf
        launch_agent/assets/fonts/HarmonyOS_Sans_SC_Bold.ttf
        launch_agent/assets/fonts/HarmonyOS_Sans_LICENSE.txt)
    qt_add_translations(tengden_launch_agent
        TS_FILES translations/launch_agent_zh_CN.ts
        RESOURCE_PREFIX "/i18n"
        SOURCES
        launch_agent/main.cpp
        launch_agent/application_controller.cpp
        launch_agent/qml/Main.qml)
    target_link_libraries(tengden_launch_agent PRIVATE
        tengden_launch_agent_core
        Qt6::Quick
        Qt6::Widgets
        Dwmapi)
    md3_link_core(tengden_launch_agent)
    qt_import_qml_plugins(tengden_launch_agent)
    tengden_enable_warnings(tengden_launch_agent)
    if(MSVC)
        target_compile_options(tengden_launch_agent_core PRIVATE
            $<$<CONFIG:Debug>:/Zi>)
        target_compile_options(tengden_launch_agent PRIVATE
            $<$<CONFIG:Debug>:/Zi>)
        target_link_options(tengden_launch_agent PRIVATE
            $<$<CONFIG:Debug>:/DEBUG:FULL>)
    endif()
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set_target_properties(tengden_simulator_protocol PROPERTIES
        LIBRARY_OUTPUT_DIRECTORY
        "$<1:${CMAKE_BINARY_DIR}/${DATARELAY_PLUGIN_INSTALL_DIR}>"
        RUNTIME_OUTPUT_DIRECTORY
        "$<1:${CMAKE_BINARY_DIR}/${DATARELAY_PLUGIN_INSTALL_DIR}>")
endif()

get_target_property(DATARELAY_SDK_IS_IMPORTED DataRelay::Sdk IMPORTED)
if(DATARELAY_SDK_IS_IMPORTED)
    if(WIN32)
        set(DATARELAY_SDK_BUILD_RUNTIME_DIR
            "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR}")
        add_custom_command(TARGET tengden_simulator_protocol POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
            "${DATARELAY_SDK_BUILD_RUNTIME_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:DataRelay::Sdk>"
            "${DATARELAY_SDK_BUILD_RUNTIME_DIR}"
            VERBATIM)
    else()
        set(DATARELAY_SDK_BUILD_RUNTIME_DIR
            "${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR}")
        add_custom_command(TARGET tengden_simulator_protocol POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory
            "${DATARELAY_SDK_BUILD_RUNTIME_DIR}"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "$<TARGET_FILE:DataRelay::Sdk>"
            "${DATARELAY_SDK_BUILD_RUNTIME_DIR}/$<TARGET_SONAME_FILE_NAME:DataRelay::Sdk>"
            VERBATIM)
    endif()
endif()

datarelay_add_plugin_contract_test(
    tengden_simulator_protocol builtin.tengden-simulator protocol)
tengden_enable_warnings(tengden_simulator_protocol_contract)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(CTest)
    if(BUILD_TESTING)
        find_package(Qt6 6.9 REQUIRED COMPONENTS Test)

        function(tengden_add_test name source)
            qt_add_executable(${name} ${source} tests/test_support.hpp)
            tengden_enable_warnings(${name})
            target_link_libraries(${name} PRIVATE
                tengden_simulator_protocol_core Qt6::Test)
            add_test(NAME ${name} COMMAND ${name})
            set_tests_properties(${name} PROPERTIES
                TIMEOUT 30
                ENVIRONMENT "QT_FATAL_WARNINGS=0"
                ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        endfunction()

        tengden_add_test(tengden_request_parser_tests
            tests/test_request_parser.cpp)
        tengden_add_test(tengden_plugin_config_tests
            tests/test_plugin_config.cpp)
        tengden_add_test(tengden_scenario_archive_tests
            tests/test_scenario_archive.cpp)
        tengden_add_test(tengden_scenario_parser_tests
            tests/test_scenario_parser.cpp)
        tengden_add_test(tengden_training_manager_tests
            tests/test_training_manager.cpp)
        tengden_add_test(tengden_aircraft_routing_tests
            tests/test_aircraft_routing.cpp)
        tengden_add_test(tengden_software_status_reporter_tests
            tests/test_software_status_reporter.cpp)
        tengden_add_test(tengden_protocol_tests
            tests/test_protocol.cpp)
        tengden_add_test(tengden_agent_protocol_tests
            tests/test_agent_protocol.cpp)
        tengden_add_test(tengden_agent_control_tests
            tests/test_agent_control.cpp)
        if(WIN32)
            add_executable(tengden_process_helper tests/process_helper.cpp)
            tengden_enable_warnings(tengden_process_helper)
            qt_add_executable(tengden_agent_config_tests
                tests/test_agent_config.cpp)
            tengden_enable_warnings(tengden_agent_config_tests)
            target_link_libraries(tengden_agent_config_tests PRIVATE
                tengden_launch_agent_core Qt6::Test)
            add_test(NAME tengden_agent_config_tests
                COMMAND tengden_agent_config_tests)
            set_tests_properties(tengden_agent_config_tests PROPERTIES
                TIMEOUT 30
                ENVIRONMENT "QT_FATAL_WARNINGS=0"
                ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
            qt_add_executable(tengden_agent_runtime_tests
                tests/test_agent_runtime.cpp)
            tengden_enable_warnings(tengden_agent_runtime_tests)
            target_link_libraries(tengden_agent_runtime_tests PRIVATE
                tengden_launch_agent_core Qt6::Test)
            add_dependencies(tengden_agent_runtime_tests tengden_process_helper)
            add_test(NAME tengden_agent_runtime_tests
                COMMAND tengden_agent_runtime_tests)
            set_tests_properties(tengden_agent_runtime_tests PROPERTIES
                TIMEOUT 30
                ENVIRONMENT "QT_FATAL_WARNINGS=0"
                ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
            qt_add_executable(tengden_agent_ui_tests
                tests/test_agent_ui.cpp)
            tengden_enable_warnings(tengden_agent_ui_tests)
            target_link_libraries(tengden_agent_ui_tests PRIVATE
                tengden_launch_agent_core Qt6::Test)
            add_test(NAME tengden_agent_ui_tests
                COMMAND tengden_agent_ui_tests)
            set_tests_properties(tengden_agent_ui_tests PROPERTIES
                TIMEOUT 30
                ENVIRONMENT "QT_FATAL_WARNINGS=0"
                ENVIRONMENT_MODIFICATION
                "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
        endif()
    endif()
endif()

if(WIN32)
    install(TARGETS tengden_launch_agent
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        COMPONENT Agent)
    install(FILES
        launch_agent/assets/fonts/HarmonyOS_Sans_LICENSE.txt
        launch_agent/assets/fonts/Roboto_OFL.txt
        DESTINATION
        ${CMAKE_INSTALL_DATADIR}/licenses/TengdenLaunchAgent
        COMPONENT Agent)
    qt_generate_deploy_qml_app_script(
        TARGET tengden_launch_agent
        OUTPUT_SCRIPT tengden_launch_agent_deploy_script
        DEPLOY_TOOL_OPTIONS
        --qmldir "${CMAKE_SOURCE_DIR}/launch_agent/qml"
        NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${tengden_launch_agent_deploy_script}
        COMPONENT Agent)
    install(FILES launch_agent/launch-agent.example.json
        DESTINATION config
        COMPONENT Agent)
endif()

if(WIN32 AND CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(cmake/Packaging.cmake)
endif()
