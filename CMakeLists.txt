cmake_minimum_required(VERSION 3.16)
project(AutoIot VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(AUTOIOT_PLATFORM "POSIX" CACHE STRING "Target platform: POSIX or MCU")
set_property(CACHE AUTOIOT_PLATFORM PROPERTY STRINGS POSIX MCU)
option(AUTOIOT_BUILD_TESTS "Build AutoIot tests" ON)

set(AUTOIOT_CORE_SOURCES
    cfg_file/json_parser.c
    cfg_file/autoiot_config.c
    cfg_file/config_loader.c
    server/task.c
    generated/server/task_table.c
    server/server.c
    generated/server/server_table.c
    driver/i2c.c
    middle_ware/i2c_channel.c
    middle_ware/pmic.c
    middle_ware/lcd.c
    user_config/user_config.c
    application/app_tasks.c
)

add_library(autoiot_core STATIC ${AUTOIOT_CORE_SOURCES})
target_include_directories(autoiot_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/generated
    ${CMAKE_CURRENT_SOURCE_DIR}
)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(autoiot_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(AUTOIOT_PLATFORM STREQUAL "POSIX")
    find_package(Threads REQUIRED)
    target_sources(autoiot_core PRIVATE
        platform/posix/osal_posix.c
        platform/posix/i2c_sim.c
        platform/posix/config_file_posix.c
    )
    target_compile_definitions(autoiot_core
        PUBLIC AUTOIOT_PLATFORM_POSIX=1
        PRIVATE _POSIX_C_SOURCE=200809L
    )
    target_link_libraries(autoiot_core PUBLIC Threads::Threads)

    add_executable(autoiot_demo main.c)
    target_link_libraries(autoiot_demo PRIVATE autoiot_core)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(autoiot_demo PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    if(AUTOIOT_BUILD_TESTS)
        enable_testing()
        add_executable(test_types tests/test_types.c)
        add_executable(test_json_config tests/test_json_config.c)
        add_executable(test_task tests/test_task.c)
        add_executable(test_middleware tests/test_middleware.c)
        add_executable(test_server tests/test_server.c)
        add_executable(test_integration tests/test_integration.c)
        foreach(test_target IN ITEMS test_types test_json_config test_task test_middleware test_server test_integration)
            target_link_libraries(${test_target} PRIVATE autoiot_core)
            target_compile_definitions(${test_target} PRIVATE
                AUTOIOT_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}"
            )
            if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
                target_compile_options(${test_target} PRIVATE -Wall -Wextra -Wpedantic)
            endif()
        endforeach()
        add_test(NAME types COMMAND test_types)
        add_test(NAME json_config COMMAND test_json_config)
        add_test(NAME task COMMAND test_task)
        add_test(NAME middleware COMMAND test_middleware)
        add_test(NAME server COMMAND test_server)
        add_test(NAME integration COMMAND test_integration)
        set_tests_properties(integration PROPERTIES TIMEOUT 15)

        find_package(Python3 COMPONENTS Interpreter)
        if(Python3_Interpreter_FOUND)
            add_test(NAME task_codegen
                COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_task_codegen.py
            )
        endif()
    endif()
elseif(AUTOIOT_PLATFORM STREQUAL "MCU")
    target_compile_definitions(autoiot_core PUBLIC AUTOIOT_PLATFORM_MCU=1)
else()
    message(FATAL_ERROR "AUTOIOT_PLATFORM must be POSIX or MCU")
endif()
