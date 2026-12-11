cmake_minimum_required(VERSION 3.20)
project(RayTracer LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- GLFW: downloaded and built from source at configure time --------------
include(FetchContent)
set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
FetchContent_Declare(glfw
  URL https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(glfw)

# --- GLAD: OpenGL 3.3 core loader (generated at https://glad.dav1d.de) -----
add_library(glad STATIC src/glad.c)
target_include_directories(glad PUBLIC include)

# --- Ray tracer -------------------------------------------------------------
add_executable(raytracer
  src/main.cpp
  src/shader.cpp
  src/viewer.cpp
)

target_include_directories(raytracer PRIVATE src)
target_link_libraries(raytracer PRIVATE glfw glad)

if(MSVC)
  target_compile_options(raytracer PRIVATE /W4 /permissive-)
else()
  target_compile_options(raytracer PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copy shaders next to the executable so they load by relative path
# ("shaders/display.frag") no matter where the program is started from.
# A target rather than a POST_BUILD step: POST_BUILD only runs when the program
# relinks, so editing just a shader would leave the old copy in place.
add_custom_target(copy_shaders
  COMMAND ${CMAKE_COMMAND} -E copy_directory
          ${CMAKE_SOURCE_DIR}/shaders
          $<TARGET_FILE_DIR:raytracer>/shaders
  COMMENT "Copying shaders"
)
add_dependencies(raytracer copy_shaders)
