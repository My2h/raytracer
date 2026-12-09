#version 330 core
out vec4 FragColor;
uniform vec2 uResolution;            // image width, height in pixels

struct Ray {
    vec3 origin;
    vec3 dir;
};

vec3 rayAt(Ray r, float t) {
    return r.origin + t * r.dir;     // P(t) = A + t b
}

// Where does the ray hit the sphere? Solve the quadratic
//   (d.d) t^2 - 2 d.(C-Q) t + (C-Q).(C-Q) - r^2 = 0
// Chapter 5 only checked the discriminant (hit or miss).
// Chapter 6 returns the nearest t, or -1.0 for a miss.
// 6.2: with b = -2h the 2s and 4s cancel: t = (h - sqrt(h*h - a*c)) / a
float hit_sphere(vec3 center, float radius, Ray r)
{
    vec3  oc = center - r.origin;
    float a  = dot(r.dir, r.dir);              // book: length_squared()
    float h  = dot(r.dir, oc);                 // b = -2h
    float c  = dot(oc, oc) - radius * radius;  // book: length_squared()
    float discriminant = h * h - a * c;

    if (discriminant < 0.0) {
        return -1.0;
    } else {
        return (h - sqrt(discriminant)) / a;   // the smaller root: the near side
    }
}

vec3 ray_color(Ray r)
{
    float t = hit_sphere(vec3(0.0, 0.0, -1.0), 0.5, r);
    if (t > 0.0) {
        vec3 N = normalize(rayAt(r, t) - vec3(0.0, 0.0, -1.0));   // unit normal: hit point minus center
        return 0.5 * vec3(N.x + 1.0, N.y + 1.0, N.z + 1.0);       // map -1..1 to 0..1 for a color
    }

    vec3 unit_direction = normalize(r.dir);
    float a = 0.5 * (unit_direction.y + 1.0);        // y from -1..1 -> a from 0..1
    return mix(vec3(1.0), vec3(0.5, 0.7, 1.0), a);   // the book's (1-a)*white + a*blue
}

void main()
{
    // camera (book chapter 7 moves these to C++)
    float focalLength    = 1.0;
    float viewportHeight = 2.0;
    float viewportWidth  = viewportHeight * (uResolution.x / uResolution.y);
    vec3  cameraCenter   = vec3(0.0);

    vec3 viewportU = vec3(viewportWidth, 0.0, 0.0);
    vec3 viewportV = vec3(0.0, viewportHeight, 0.0);   // UP: OpenGL row 0 is the bottom

    vec3 deltaU = viewportU / uResolution.x;
    vec3 deltaV = viewportV / uResolution.y;

    vec3 lowerLeft = cameraCenter - vec3(0.0, 0.0, focalLength) - viewportU / 2.0 - viewportV / 2.0;
    vec3 pixel00   = lowerLeft + 0.5 * (deltaU + deltaV);

    vec2 ij = floor(gl_FragCoord.xy);
    vec3 pixelCenter = pixel00 + ij.x * deltaU + ij.y * deltaV;

    Ray r = Ray(cameraCenter, pixelCenter - cameraCenter);
    FragColor = vec4(ray_color(r), 1.0);
}