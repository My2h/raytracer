#version 330 core
out vec4 FragColor;

// 7: the camera, computed once in C++ by Camera::initialize()
uniform vec3 uCamCenter;     // where the eye is
uniform vec3 uPixel00;       // world position of pixel (0,0)'s centre (bottom-left)
uniform vec3 uPixelDeltaU;   // one pixel to the right
uniform vec3 uPixelDeltaV;   // one pixel up
uniform vec3 uDefocusDiskU;   // 13: one pixel to the right on the defocus disk
uniform vec3 uDefocusDiskV;   // 13: one pixel up on the defocus disk

// Progressive rendering: each frame adds new samples to a running total kept in
// a float texture. rgb = sum of linear colours so far, a = how many samples.
uniform sampler2D uAccum;    // last frame's totals (read only: we write the other texture)
uniform uint      uFrame;    // 0, 1, 2, ... so every frame gets fresh random numbers

const float infinity = 1e30;
const float pi = 3.1415926535897932385;

// 8: antialiasing, several rays per pixel, averaged (the book's samples_per_pixel).
// Progressive: this is now per frame; the total keeps growing across frames.
// Kept small so one frame stays far below Windows' ~2 s GPU timeout (TDR).
const int SAMPLES_PER_FRAME = 1;

// 9.2: the most times a ray may bounce (the book's max_depth)
const int MAX_DEPTH = 50;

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

// 9.1: the book's random_double(min, max): a number in [min, max).
// GLSL allows overloading by parameters, so it keeps the same name.
float random_float(float min, float max)
{
    return min + (max - min) * random_float();
}

// 9.1: the book's static vec3::random() and vec3::random(min, max).
// GLSL has no static member functions, so they become free functions.
// Each component calls random_float() separately, so x, y and z are independent.
vec3 random_vec3()
{
    return vec3(random_float(), random_float(), random_float());
}

vec3 random_vec3(float min, float max)
{
    return vec3(random_float(min, max), random_float(min, max), random_float(min, max));
}

// 9.1: a random direction, every direction equally likely.
// Rejection method: pick a point in the cube -1..1, keep it only if it is
// inside the unit sphere (otherwise the cube's corners would be over-represented),
// then scale it out to length 1.
// The book's 1e-160 guard would be 0 in a float (smallest is about 1e-38), so 1e-30.
// It stops a point at the very centre from turning into a division by zero.
vec3 random_unit_vector()
{
    while (true) {
        vec3  p     = random_vec3(-1.0, 1.0);
        float lensq = dot(p, p);                 // book: length_squared()
        if (1e-30 < lensq && lensq <= 1.0)
            return p / sqrt(lensq);
    }
}

vec2 random_in_unit_disk()
{
    while (true) {
        vec2 p = vec2(random_float() * 2 - 1.0, random_float() * 2 - 1.0);
        if (dot(p, p) < 1.0)
            return p;
    }
}

// 9.1: a random direction on the same side of the surface as normal.
// If it points into the surface, flip it out.
vec3 random_on_hemisphere(vec3 normal)
{
    vec3 on_unit_sphere = random_unit_vector();
    if (dot(on_unit_sphere, normal) > 0.0)       // in the same hemisphere as the normal
        return on_unit_sphere;
    else
        return -on_unit_sphere;
}

bool near_zero(vec3 v)
{
    const float s = 1e-8;
    return all(lessThan(abs(v), vec3(s)));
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

// 10.1 Materials 
const int LAMBERTIAN = 0;
const int METAL      = 1;
const int DIELECTRIC = 2;

// 14: albedo comes first so the struct packs tightly in the std140 Scene block:
// a vec3 must start on a 16-byte boundary, and the int fills its spare 4 bytes.
//   byte 0 albedo | 12 type | 16 fuzz | 20 reflection_index | 24..31 padding  = 32 bytes
// GpuSphere in main.cpp must match this byte for byte.
struct Material {
    vec3  albedo;
    int   type;
    float fuzz;               // 10.5: only used for METAL
    float reflection_index;   // 11.2: only used for DIELECTRIC
};

// 6.3: everything we want to know about a hit (the book's hit_record)
struct HitRecord {
    vec3  p;        // where the ray hit
    vec3  normal;   // which way the surface faces there (unit length, against the ray)
    float t;        // how far along the ray
    bool  front_face;   // 6.4: true if the ray hit the outside of the surface
    Material mat;       // 10.1: the material of the surface that was hit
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
        if (!surrounds(ray_t, root)) {
            return false;
        }
    }

    rec.t = root;
    rec.p = rayAt(r, rec.t);
    vec3 outward_normal = (rec.p - center) / radius;   // p is radius away from center, so this is unit length
    set_face_normal(rec, r, outward_normal);
    return true;
}

// std140 layout: byte 0 center | 12 radius (fills the vec3's spare 4 bytes) | 16 mat (32 bytes) = 48 bytes
struct Sphere {
    vec3  center;
    float radius;
    Material mat;
};

// 14: the final scene has ~488 random spheres, too many to type out by hand.
// C++ builds them once at startup and uploads them into a uniform buffer (UBO),
// which every pixel reads, so every pixel sees the same scene.
// GLSL arrays need a fixed size, so reserve MAX_SPHERES slots and use uSphereCount of them.
const int MAX_SPHERES = 500;   // must match MAX_SPHERES in main.cpp
layout(std140) uniform Scene {
    Sphere spheres[MAX_SPHERES];
};
uniform int uSphereCount;

bool hit_world(Ray r, Interval ray_t, out HitRecord rec)
{
    HitRecord temp_rec;
    bool  hit_anything   = false;
    float closest_so_far = ray_t.max;

    for (int i = 0; i < uSphereCount; i++) {
        if (hit_sphere(spheres[i].center, spheres[i].radius, r, Interval(ray_t.min, closest_so_far), temp_rec)) {
            hit_anything = true;
            closest_so_far = temp_rec.t;
            rec = temp_rec;
            rec.mat = spheres[i].mat;
        }
    }

    return hit_anything;
}

float reflectance(float cosine, float ref_idx)
{
    // Use Schlick's approximation for reflectance.
    float r0 = (1.0 - ref_idx) / (1.0 + ref_idx);
    r0 = r0 * r0;
    return r0 + (1.0 - r0) * pow((1.0 - cosine), 5.0);
}

bool scatter(Ray r, HitRecord rec, out vec3 attenuation, out Ray scattered)
{
    if (rec.mat.type == LAMBERTIAN) {
        vec3 direction = rec.normal + random_unit_vector();
        if (near_zero(direction))
            direction = rec.normal;
        scattered = Ray(rec.p, direction);
        attenuation = rec.mat.albedo;
        return true;
    }
    else if (rec.mat.type == METAL) {
        float fuzz = clamp(rec.mat.fuzz, 0.0, 1.0);
        vec3 reflected = reflect(normalize(r.dir), rec.normal);
        reflected = normalize(reflected) + fuzz * random_unit_vector();
        scattered = Ray(rec.p, reflected);
        attenuation = rec.mat.albedo;
        return dot(scattered.dir, rec.normal) > 0.0;
    }
    else if (rec.mat.type == DIELECTRIC) {
        float refraction_ratio = rec.front_face ? (1.0 / rec.mat.reflection_index) : rec.mat.reflection_index;
        float cos_theta = min(dot(-normalize(r.dir), rec.normal), 1.0);
        float sin_theta = sqrt(1.0 - cos_theta * cos_theta);
        bool cannot_refract = refraction_ratio * sin_theta > 1.0;
        if (cannot_refract || reflectance(cos_theta, refraction_ratio) > random_float()) {
            vec3 reflected = reflect(normalize(r.dir), rec.normal);
            scattered = Ray(rec.p, reflected);
            attenuation = vec3(1.0); // Dielectrics don't attenuate the color
            return true;
        }
        else {
            vec3 direction = refract(normalize(r.dir), rec.normal, refraction_ratio);
            scattered = Ray(rec.p, direction);
            attenuation = vec3(1.0); // Dielectrics don't attenuate the color
            return true;
        }
    }
    else {
        return false;   // unknown material type
    }
}

// 9.1: the book's ray_color calls itself:
//     return 0.5 * ray_color(ray(rec.p, direction), depth-1, world);
// GLSL has no recursion, so it becomes a loop. This works because the
// recursive call is the last thing that happens: each bounce only multiplies
// the final answer by 0.5. So we keep a running product (attenuation) and
// replace r with the bounced ray instead of calling ourselves.
// 9.2: depth is the book's max_depth, which becomes the loop's limit.
vec3 ray_color(Ray r, int depth)
{
    vec3 attenuation = vec3(1.0);   // the product of every 0.5 so far

    for (int bounce = 0; bounce < depth; bounce++) {
        HitRecord rec;
        if (hit_world(r, Interval(0.001, infinity), rec)) {
            vec3 att;
            Ray  scattered;
            if (scatter(r, rec, att, scattered)) {
                attenuation *= att;      // the material's colour (was 0.5)
                r = scattered;           // follow the bounced ray
                continue;
            }
            return vec3(0.0);            // absorbed
        }

        // the ray escaped to the sky: this is where the book's recursion bottoms out
        vec3 unit_direction = normalize(r.dir);
        float a = 0.5 * (unit_direction.y + 1.0);        // y from -1..1 -> a from 0..1
        return attenuation * mix(vec3(1.0), vec3(0.5, 0.7, 1.0), a);   // the book's (1-a)*white + a*blue
    }

    // 9.2: out of bounces (the book's if (depth <= 0)): no more light is gathered
    return vec3(0.0);
}

// 9.5: gamma correction now lives in display.fs, applied once after averaging

void main()
{
    vec2 ij = floor(gl_FragCoord.xy);
    // each pixel gets its own seed, and uFrame makes it different every frame
    rng_state = pcg_hash(uint(ij.x) + pcg_hash(uint(ij.y) + pcg_hash(uFrame)));

    // still one fragment per pixel; the loop fires this frame's rays through random
    // points inside this pixel's square and sums them
    vec3 color = vec3(0.0);
    for (int k = 0; k < SAMPLES_PER_FRAME; k++) {
        vec2 offset = sample_square();
        vec2 p = random_in_unit_disk();   // 13: a random point on the lens's defocus disk
        vec3 origin = uCamCenter + p.x * uDefocusDiskU + p.y * uDefocusDiskV;
        vec3 pixelSample = uPixel00 + (ij.x + offset.x) * uPixelDeltaU
                                    + (ij.y + offset.y) * uPixelDeltaV;
        Ray r = Ray(origin, pixelSample - origin);
        color += ray_color(r, MAX_DEPTH);
    }

    // Add this frame's samples to the running total. Stay linear: no gamma and no
    // division here, display.fs does both once, after averaging. The texture is
    // GL_RGBA32F, so totals above 1.0 are kept, not clamped.
    vec4 previous = texelFetch(uAccum, ivec2(gl_FragCoord.xy), 0);
    FragColor = previous + vec4(color, float(SAMPLES_PER_FRAME));
}