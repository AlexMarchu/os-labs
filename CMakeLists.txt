cmake_minimum_required(VERSION 3.10)
project(marcha_file_transfer)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(WIN32)
    set(PLATFORM_SRC platform_win.cpp)
else()
    set(PLATFORM_SRC platform_lin.cpp)
endif()

add_executable(server server.cpp ${PLATFORM_SRC})
add_executable(client client.cpp ${PLATFORM_SRC})

if(WIN32)
    target_link_libraries(server PRIVATE ws2_32)
    target_link_libraries(client PRIVATE ws2_32)
else()
    find_package(Threads REQUIRED)
    target_link_libraries(server PRIVATE Threads::Threads)
    target_link_libraries(client PRIVATE Threads::Threads)
endif()