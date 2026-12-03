cmake_minimum_required(VERSION 3.20)
project(RayTracer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_executable(raytracer
  src/main.cpp
)

target_include_directories(raytracer PRIVATE src)

if(MSVC)
  target_compile_options(raytracer PRIVATE /W4 /permissive-)
else()
  target_compile_options(raytracer PRIVATE -Wall -Wextra -Wpedantic)
endif()
