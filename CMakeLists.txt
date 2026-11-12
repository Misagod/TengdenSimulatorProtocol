cmake_minimum_required(VERSION 3.24)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(DataRelayTengdenSimulatorProtocol VERSION 0.2.0 LANGUAGES CXX)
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
if(POLICY CMP0144)
    cmake_policy(SET CMP0144 NEW)
endif()
if(DATARELAY_SDK_ROOT)
    list(PREPEND CMAKE_PREFIX_PATH "${DATARELAY_SDK_ROOT}")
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

add_library(tengden_simulator_protocol_core STATIC
    tengden_simulator_protocol.hpp
    tengden_simulator_protocol.cpp
    configuration/plugin_config.hpp
    configuration/plugin_config.cpp
    scenario/scenario_types.hpp
    scenario/zip_archive_reader.hpp
    scenario/zip_archive_reader.cpp
    scenario/scenario_parser.hpp
    scenario/scenario_parser.cpp
    scenario/scenario_resolver.hpp
    scenario/scenario_resolver.cpp
    training/training_session.hpp
    training/training_session.cpp
    core/control_request.hpp
    core/request_parser.hpp
    core/request_parser.cpp
    core/request_validator.hpp
    core/request_validator.cpp
    core/response_factory.hpp
    core/response_factory.cpp
    core/multicast_encoder.hpp
    core/multicast_encoder.cpp)
target_include_directories(tengden_simulator_protocol_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(tengden_simulator_protocol_core PUBLIC
    DataRelay::Sdk Qt6::Network ${TENGDEN_ZLIB_TARGET})
set_target_properties(tengden_simulator_protocol_core PROPERTIES
    POSITION_INDEPENDENT_CODE ON)

qt_add_plugin(tengden_simulator_protocol SHARED
    CLASS_NAME TengdenSimulatorProtocolPlugin
    tengden_simulator_protocol_plugin.cpp)
target_link_libraries(tengden_simulator_protocol PRIVATE
    tengden_simulator_protocol_core)
datarelay_configure_plugin(tengden_simulator_protocol)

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
    install(IMPORTED_RUNTIME_ARTIFACTS DataRelay::Sdk
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})
endif()

datarelay_add_plugin_contract_test(
    tengden_simulator_protocol builtin.tengden-simulator protocol)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    include(CTest)
    if(BUILD_TESTING)
        find_package(Qt6 6.9 REQUIRED COMPONENTS Test)

        function(tengden_add_test name source)
            qt_add_executable(${name} ${source} tests/test_support.hpp)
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
        tengden_add_test(tengden_training_session_tests
            tests/test_training_session.cpp)
        tengden_add_test(tengden_protocol_tests
            tests/test_protocol.cpp)
    endif()
endif()

install(TARGETS tengden_simulator_protocol
    RUNTIME DESTINATION ${DATARELAY_PLUGIN_INSTALL_DIR}
    LIBRARY DESTINATION ${DATARELAY_PLUGIN_INSTALL_DIR})
