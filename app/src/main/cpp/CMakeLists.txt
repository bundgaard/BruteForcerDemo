cmake_minimum_required(VERSION 3.22)

project("bruteforce-native" LANGUAGES C CXX)

add_library(bruteforce-native SHARED
        bruteforce-native.cpp)

find_library(log-lib log)

target_link_libraries(bruteforce-native
        ${log-lib}
)