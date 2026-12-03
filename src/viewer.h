#pragma once

#include <filesystem>

// Opens a window and ray traces every frame on the GPU with tracer.fs,
// blocking until the window is closed.
// shader_dir must contain fullscreen.vs.vert and tracer.fs.
// Throws std::runtime_error if the window or OpenGL setup fails.
void run_viewer(int width, int height, const std::filesystem::path& shader_dir);
