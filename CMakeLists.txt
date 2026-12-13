cmake_minimum_required(VERSION 3.16)
project(application_runtime LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)
enable_testing()

function(application_test source target)
    add_executable(${target} test/runtime/${source}.cpp)
    target_include_directories(${target} PRIVATE
        ${CMAKE_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/test/runtime)
    target_link_libraries(${target} PRIVATE Threads::Threads)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wpedantic)
    add_test(NAME ${target} COMMAND ${target})
endfunction()

application_test(aspect_map_test runtime_aspect_map)
application_test(auto_handler_test runtime_auto_handler)
application_test(path_test runtime_path)
application_test(single_instance_test runtime_single_instance)
application_test(launch_test runtime_launch)
application_test(args_test runtime_args)
application_test(config_test runtime_config)
application_test(server_test runtime_server)

find_library(BOOST_PROGRAM_OPTIONS boost_program_options)
if(BOOST_PROGRAM_OPTIONS)
    application_test(program_options_test runtime_program_options)
    target_link_libraries(runtime_program_options PRIVATE ${BOOST_PROGRAM_OPTIONS})
endif()
