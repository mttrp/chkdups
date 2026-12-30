cmake_minimum_required(VERSION 3.31)
project(chkdups)

set(CMAKE_CXX_STANDARD 17)

find_package(xxHash 0.8 CONFIG REQUIRED)

add_executable(chkdups
        chkdups.cpp)

target_link_libraries(chkdups PRIVATE xxHash::xxhash)