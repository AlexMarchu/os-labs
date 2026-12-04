cmake_minimum_required(VERSION 3.10)
project(temp_logger)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(PLATFORM_SRC channel_win.cpp)
else()
    set(PLATFORM_SRC channel_lin.cpp)
endif()

add_executable(temp_logger
    main.cpp
    log.cpp
    ${PLATFORM_SRC}
)

if(WIN32)
    add_executable(simulator simulator.cpp channel_win.cpp)
else()
    add_executable(simulator simulator.cpp channel_lin.cpp)
endif()

if(NOT WIN32)
    find_package(Threads REQUIRED)
    target_link_libraries(temp_logger PRIVATE Threads::Threads rt)
    target_link_libraries(simulator PRIVATE Threads::Threads rt)
endif()