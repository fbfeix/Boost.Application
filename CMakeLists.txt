cmake_minimum_required(VERSION 3.16)
project(Boost.Application LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
find_package(Boost REQUIRED COMPONENTS filesystem system thread)
enable_testing()

function(application_test source target)
    add_executable(${target} test/${source}.cpp)
    target_include_directories(${target} PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/test)
    target_link_libraries(${target} PRIVATE
        Threads::Threads
        Boost::filesystem
        Boost::system
        Boost::thread)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wpedantic)
    add_test(NAME ${target} COMMAND ${target})
endfunction()

application_test(aspect_map_contract_test aspect_map_contract)
application_test(daemon_server_test daemon_server)
application_test(launch_error_test launch_error)
application_test(optimized_build_test optimized_build)
target_compile_options(optimized_build PRIVATE -O2)
application_test(ini_config_test ini_config)
application_test(json_config_test json_config)
application_test(xml_config_test xml_config)
application_test(described_config_test described_config)
application_test(instance_lock_test instance_lock)
application_test(server_single_instance_test server_single_instance)
application_test(update_test update)
application_test(update_errors_test update_errors)
application_test(update_delta_test update_delta)
set_tests_properties(update_delta PROPERTIES TIMEOUT 60)
application_test(single_instance_guard_test single_instance_guard)
application_test(termination_request_test termination_request)
application_test(server_example_contract_test server_example_contract)
target_compile_definitions(server_example_contract PRIVATE
    "SERVER_EXAMPLE_SOURCE=\"${CMAKE_SOURCE_DIR}/example/simple_server_application.cpp\"")
application_test(wasm_guard_test wasm_guard)

add_library(unit_test_framework STATIC test/unit_test_framework.cpp)
target_link_libraries(unit_test_framework PUBLIC Boost::headers)

foreach(name
        args_aspect
        aspect_map
        auto_app
        auto_handler
        auto_handler_global_context
        ensure_single_instance
        global_context
        handler
        launch
        myexception
        path_aspect
        signal_binder
        simple_common_application
        simple_server_application
        tunit)
    application_test(${name}_test ${name}_test)
    target_link_libraries(${name}_test PRIVATE unit_test_framework)
endforeach()
target_sources(tunit_test PRIVATE test/myapp.cpp)

find_path(APPLICATION_OPENSSL_INCLUDE openssl/sha.h)
find_library(APPLICATION_LIBCRYPTO crypto)
find_path(APPLICATION_NETTLE_INCLUDE nettle/sha2.h)
find_library(APPLICATION_LIBNETTLE nettle)
find_path(APPLICATION_SODIUM_INCLUDE sodium.h)
find_library(APPLICATION_LIBSODIUM sodium)

if(APPLICATION_OPENSSL_INCLUDE)
    application_test(update_sha256_builtin_override_test update_sha256_builtin_override)
endif()
if(APPLICATION_OPENSSL_INCLUDE AND APPLICATION_LIBCRYPTO)
    application_test(update_sha256_openssl_test update_sha256_openssl)
    target_link_libraries(update_sha256_openssl PRIVATE ${APPLICATION_LIBCRYPTO})
endif()
if(APPLICATION_NETTLE_INCLUDE AND APPLICATION_LIBNETTLE)
    application_test(update_sha256_nettle_test update_sha256_nettle)
    target_link_libraries(update_sha256_nettle PRIVATE ${APPLICATION_LIBNETTLE})
endif()
if(APPLICATION_OPENSSL_INCLUDE AND APPLICATION_LIBCRYPTO AND APPLICATION_NETTLE_INCLUDE)
    application_test(update_sha256_prefer_openssl_test update_sha256_prefer_openssl)
    target_link_libraries(update_sha256_prefer_openssl PRIVATE ${APPLICATION_LIBCRYPTO})
endif()
if(APPLICATION_OPENSSL_INCLUDE AND APPLICATION_NETTLE_INCLUDE AND APPLICATION_LIBNETTLE)
    application_test(update_sha256_force_nettle_test update_sha256_force_nettle)
    target_link_libraries(update_sha256_force_nettle PRIVATE ${APPLICATION_LIBNETTLE})
endif()
if(APPLICATION_SODIUM_INCLUDE AND APPLICATION_LIBSODIUM)
    application_test(update_sha256_sodium_test update_sha256_sodium)
    target_link_libraries(update_sha256_sodium PRIVATE ${APPLICATION_LIBSODIUM})
endif()

try_compile(APPLICATION_SHA256_CONFLICT_COMPILES
    ${CMAKE_BINARY_DIR}/sha256-conflict
    ${CMAKE_SOURCE_DIR}/test/update_sha256_conflict.cpp
    CMAKE_FLAGS "-DINCLUDE_DIRECTORIES=${CMAKE_SOURCE_DIR}/include"
)
if(APPLICATION_SHA256_CONFLICT_COMPILES)
    message(FATAL_ERROR "two BOOST_APPLICATION_SHA256_* macros must not compile")
endif()

find_library(BOOST_JSON boost_json)
if(BOOST_JSON)
    application_test(boost_json_config_test boost_json_config)
    target_link_libraries(boost_json_config PRIVATE ${BOOST_JSON})
endif()

find_library(BOOST_PROGRAM_OPTIONS boost_program_options)
if(BOOST_PROGRAM_OPTIONS)
    application_test(program_options_aspect_test program_options_aspect)
    target_link_libraries(program_options_aspect PRIVATE ${BOOST_PROGRAM_OPTIONS})

    add_executable(simple_server_application example/simple_server_application.cpp)
    target_include_directories(simple_server_application PRIVATE ${CMAKE_SOURCE_DIR}/include)
    target_link_libraries(simple_server_application PRIVATE
        Threads::Threads
        Boost::filesystem
        Boost::system
        Boost::thread
        ${BOOST_PROGRAM_OPTIONS})
    target_compile_options(simple_server_application PRIVATE -Wall -Wextra -Werror -Wpedantic)
endif()
