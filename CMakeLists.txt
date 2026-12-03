cmake_minimum_required(VERSION 3.16)
project(cga_lab5 LANGUAGES CXX)

find_package(embree 4 CONFIG REQUIRED)

add_executable(cga_lab5 src/main.cpp src/Scene.cpp src/Renderer.cpp)
target_compile_features(cga_lab5 PRIVATE cxx_std_17)
target_link_libraries(cga_lab5 PRIVATE embree)
