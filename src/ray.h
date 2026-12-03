#pragma once

#include "vec3.h"

struct Ray {
    Point3 origin;
    Vec3 direction;

    constexpr Ray() = default;
    constexpr Ray(const Point3& origin, const Vec3& direction) : origin(origin), direction(direction) {}

    constexpr Point3 at(double t) const { return origin + t * direction; }
};
