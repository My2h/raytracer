#pragma once

#include <filesystem>

#include "image.h"

// Opens a window showing the image and blocks until it is closed.
// shader_dir must contain fullscreen.vert and display.frag.
// Throws std::runtime_error if the window or OpenGL setup fails.
void show_image(const Image& image, const std::filesystem::path& shader_dir);
