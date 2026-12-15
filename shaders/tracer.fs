#version 330 core
out vec4 FragColor;

// 7: the camera, computed once in C++ by Camera::initialize()
uniform vec3 uCamCenter;     // where the eye is
uniform vec3 uPixel00;       // world position of pixel (0,0)'s centre (bottom-left)
uniform vec3 uPixelDeltaU;   // one pixel to the right
uniform vec3 uPixelDeltaV;   // one pixel up

const float infinity = 1e30;
const float pi = 3.1415926535897932385;

// 8: antialiasing, several rays per pixel, averaged (the book's samples_per_pixel)
const int SAMPLES_PER_PIXEL = 100;

// 8: random numbers. GLSL has no rand(), so each pixel runs its own generator:
// seeded from its coordinates in main(), then advanced by every random_float() call.
uint rng_state;

// PCG hash: scrambles the bits so neighbouring inputs give unrelated outputs.
// uint (the u suffix) wraps around on overflow, which the mixing relies on.
uint pcg_hash(uint v)
{
    uint state = v * 747796405u + 2891336453u;
    uint word  = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

// the book's random_double(): a number in [0, 1)
float random_float()
{
    rng_state = pcg_hash(rng_state);
    return float(rng_state >> 8) / 16777216.0;   // top 24 bits: a float holds exactly 24, so never rounds up to 1.0
}

// A random point in the pixel's square, in pixel units: -0.5 .. +0.5 around its centre.
// Two separate calls, so x and y are independent.
vec2 sample_square()
{
    return vec2(random_float() - 0.5, random_float() - 0.5);
}

struct Interval {
    float min;
    float max;
};

bool surrounds(Interval i, float x) {
    return i.min < x && x < i.max;
}

struct Ray {
    vec3 origin;
    vec3 dir;
};

vec3 rayAt(Ray r, float t) {
    return r.origin + t * r.dir;     // P(t) = A + t b
}

// 6.3: everything we want to know about a hit (the book's hit_record)
struct HitRecord {
    vec3  p;        // where the ray hit
    vec3  normal;   // which way the surface faces there (unit length, against the ray)
    float t;        // how far along the ray
    bool  front_face;   // 6.4: true if the ray hit the outside of the surface
};

// 6.4: make the normal always point against the ray, and remember which side
// was hit. outward_normal must be unit length. rec is inout, not out, because
// rec.t and rec.p are already filled in and have to survive the call.
void set_face_normal(inout HitRecord rec, Ray r, vec3 outward_normal)
{
    rec.front_face = dot(r.dir, outward_normal) < 0.0;
    rec.normal     = rec.front_face ? outward_normal : -outward_normal;
}

// Where does the ray hit the sphere? Solve the quadratic
//   (d.d) t^2 - 2 d.(C-Q) t + (C-Q).(C-Q) - r^2 = 0
// 6.2: with b = -2h the 2s and 4s cancel: t = (h -+ sqrt(h*h - a*c)) / a
// 6.3: true if there is a hit with tMin < t < tMax, with the details in rec.
//      On a miss rec is undefined, so don't read it.
bool hit_sphere(vec3 center, float radius, Ray r,
                Interval ray_t, out HitRecord rec)
{
    vec3  oc = center - r.origin;
    float a  = dot(r.dir, r.dir);              // book: length_squared()
    float h  = dot(r.dir, oc);                 // b = -2h
    float c  = dot(oc, oc) - radius * radius;  // book: length_squared()
    float discriminant = h * h - a * c;

    if (discriminant < 0.0)
        return false;                          // the ray misses the sphere

    float sqrtd = sqrt(discriminant);

    // Find the nearest root that lies in the acceptable range.
    float root = (h - sqrtd) / a;              // near side
    if (!surrounds(ray_t, root)) {
        root = (h + sqrtd) / a;                // far side
        if (!surrounds(ray_t, root))
            return false;
    }

    rec.t = root;
    rec.p = rayAt(r, rec.t);
    vec3 outward_normal = (rec.p - center) / radius;   // p is radius away from center, so this is unit length
    set_face_normal(rec, r, outward_normal);
    return true;
}

struct Sphere {
    vec3  center;
    float radius;
};

const Sphere world[2] = Sphere[2](
    Sphere(vec3(0.0,    0.0, -1.0),   0.5),   // the ball
    Sphere(vec3(0.0, -100.5, -1.0), 100.0)    // the ground
);

bool hit_world(Ray r, Interval ray_t, out HitRecord rec)
{
    HitRecord temp_rec;
    bool  hit_anything   = false;
    float closest_so_far = ray_t.max;

    for (int i = 0; i < world.length(); i++) {
        if (hit_sphere(world[i].center, world[i].radius, r, Interval(ray_t.min, closest_so_far), temp_rec)) {
            hit_anything = true;
            closest_so_far = temp_rec.t;
            rec = temp_rec;
        }
    }

    return hit_anything;
}


vec3 ray_color(Ray r)
{
    HitRecord rec;
    if (hit_world(r, Interval(0.001, infinity), rec)) {
        return 0.5 * (rec.normal + 1.0);       // map -1..1 to 0..1 for a color
    }

    vec3 unit_direction = normalize(r.dir);
    float a = 0.5 * (unit_direction.y + 1.0);        // y from -1..1 -> a from 0..1
    return mix(vec3(1.0), vec3(0.5, 0.7, 1.0), a);   // the book's (1-a)*white + a*blue
}

void main()
{
    vec2 ij = floor(gl_FragCoord.xy);
    rng_state = pcg_hash(uint(ij.x) + pcg_hash(uint(ij.y)));   // each pixel gets its own seed

    // still one fragment per pixel; the loop fires several rays through random
    // points inside this pixel's square, and the pixel gets their average
    vec3 color = vec3(0.0);
    for (int k = 0; k < SAMPLES_PER_PIXEL; k++) {
        vec2 offset = sample_square();
        vec3 pixelSample = uPixel00 + (ij.x + offset.x) * uPixelDeltaU
                                    + (ij.y + offset.y) * uPixelDeltaV;
        Ray r = Ray(uCamCenter, pixelSample - uCamCenter);
        color += ray_color(r);
    }

    // no clamp needed (the book's Interval::clamp): the framebuffer clamps to 0..1 itself
    FragColor = vec4(color / float(SAMPLES_PER_PIXEL), 1.0);
}