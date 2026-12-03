#pragma once

#include <filesystem>

#include <glad/glad.h>

// Compiles and links a vertex + fragment shader from files.
// Throws std::runtime_error with the compiler/linker log on failure.
GLuint load_shader_program(const std::filesystem::path& vertex_path,
                           const std::filesystem::path& fragment_path);
