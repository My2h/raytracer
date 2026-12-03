#pragma once

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

#include "vec3.h"

// An 8-bit RGB image. Rows are stored top row first.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> pixels;

    Image(int width, int height)
        : width(width), height(height), pixels(static_cast<size_t>(width) * height * 3) {}

    void set(int x, int y, const Color& c) {
        auto to_byte = [](double v) {
            return static_cast<std::uint8_t>(255.999 * std::clamp(v, 0.0, 1.0));
        };
        const size_t i = (static_cast<size_t>(y) * width + x) * 3;
        pixels[i + 0] = to_byte(c.x);
        pixels[i + 1] = to_byte(c.y);
        pixels[i + 2] = to_byte(c.z);
    }

    // Writes a binary PPM (P6). Returns false if the file could not be opened.
    bool write_ppm(const std::string& path) const {
        std::ofstream out(path, std::ios::binary);
        if (!out) return false;
        out << "P6\n" << width << ' ' << height << "\n255\n";
        out.write(reinterpret_cast<const char*>(pixels.data()),
                  static_cast<std::streamsize>(pixels.size()));
        return static_cast<bool>(out);
    }
};
