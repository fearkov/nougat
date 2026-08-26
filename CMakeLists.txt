cmake_minimum_required(VERSION 3.20)
project(nougat LANGUAGES CXX)

add_library(nougat STATIC src/nougat.cpp)
target_compile_features(nougat PUBLIC cxx_std_20)
target_include_directories(nougat PUBLIC include)
target_compile_options(nougat PRIVATE -Wall -Wextra -Wpedantic)

add_executable(nougat-demo examples/demo.cpp)
target_link_libraries(nougat-demo PRIVATE nougat)
