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
application_test(ini_config_test ini_config)
application_test(json_config_test json_config)
application_test(xml_config_test xml_config)
application_test(described_config_test described_config)
application_test(instance_lock_test instance_lock)
application_test(update_test update)
application_test(wasm_guard_test wasm_guard)

find_library(BOOST_JSON boost_json)
if(BOOST_JSON)
    application_test(boost_json_config_test boost_json_config)
    target_link_libraries(boost_json_config PRIVATE ${BOOST_JSON})
endif()

find_library(BOOST_PROGRAM_OPTIONS boost_program_options)
if(BOOST_PROGRAM_OPTIONS)
    application_test(program_options_aspect_test program_options_aspect)
    target_link_libraries(program_options_aspect PRIVATE ${BOOST_PROGRAM_OPTIONS})
endif()
