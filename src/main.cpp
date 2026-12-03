// Starter ray tracer: renders one sphere shaded by its surface normal over a
// sky gradient, and writes the image as a PPM file.

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <string>

#include "ray.h"
#include "vec3.h"

// Returns the nearest positive t where the ray hits the sphere, or -1 on a miss.
double hit_sphere(const Point3& center, double radius, const Ray& r) {
    const Vec3 oc = center - r.origin;
    const double a = r.direction.length_squared();
    const double h = dot(r.direction, oc);
    const double c = oc.length_squared() - radius * radius;
    const double discriminant = h * h - a * c;
    if (discriminant < 0) return -1.0;
    return (h - std::sqrt(discriminant)) / a;
}

Color ray_color(const Ray& r) {
    const Point3 sphere_center{0, 0, -1};
    const double t = hit_sphere(sphere_center, 0.5, r);
    if (t > 0.0) {
        const Vec3 n = unit_vector(r.at(t) - sphere_center);
        return 0.5 * Color{n.x + 1, n.y + 1, n.z + 1};
    }

    const Vec3 dir = unit_vector(r.direction);
    const double blend = 0.5 * (dir.y + 1.0);
    return (1.0 - blend) * Color{1.0, 1.0, 1.0} + blend * Color{0.5, 0.7, 1.0};
}

void write_color(std::ostream& out, const Color& c) {
    auto to_byte = [](double v) { return static_cast<int>(255.999 * std::clamp(v, 0.0, 1.0)); };
    out << to_byte(c.x) << ' ' << to_byte(c.y) << ' ' << to_byte(c.z) << '\n';
}

int main(int argc, char* argv[]) {
    const std::string output_path = argc > 1 ? argv[1] : "image.ppm";

    // Image
    constexpr double aspect_ratio = 16.0 / 9.0;
    constexpr int image_width = 400;
    constexpr int image_height = std::max(1, static_cast<int>(image_width / aspect_ratio));

    // Camera
    constexpr double focal_length = 1.0;
    constexpr double viewport_height = 2.0;
    constexpr double viewport_width = viewport_height * (static_cast<double>(image_width) / image_height);
    constexpr Point3 camera_center{0, 0, 0};

    constexpr Vec3 viewport_u{viewport_width, 0, 0};
    constexpr Vec3 viewport_v{0, -viewport_height, 0};
    constexpr Vec3 pixel_delta_u = viewport_u / image_width;
    constexpr Vec3 pixel_delta_v = viewport_v / image_height;

    constexpr Point3 viewport_upper_left =
        camera_center - Vec3{0, 0, focal_length} - viewport_u / 2 - viewport_v / 2;
    constexpr Point3 pixel00_loc = viewport_upper_left + 0.5 * (pixel_delta_u + pixel_delta_v);

    std::ofstream out(output_path);
    if (!out) {
        std::cerr << "Could not open " << output_path << " for writing\n";
        return 1;
    }

    out << "P3\n" << image_width << ' ' << image_height << "\n255\n";

    for (int j = 0; j < image_height; ++j) {
        std::clog << "\rScanlines remaining: " << (image_height - j) << ' ' << std::flush;
        for (int i = 0; i < image_width; ++i) {
            const Point3 pixel_center = pixel00_loc + (i * pixel_delta_u) + (j * pixel_delta_v);
            const Ray r{camera_center, pixel_center - camera_center};
            write_color(out, ray_color(r));
        }
    }

    std::clog << "\rDone. Wrote " << output_path << "            \n";
    return 0;
}
