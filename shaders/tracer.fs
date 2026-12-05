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

vec3 ray_color(Ray r)
{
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