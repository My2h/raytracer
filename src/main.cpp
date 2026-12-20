// Draws the book's image on the GPU: shaders/tracer.fs runs once per pixel,
// taking the place of the book's per-pixel loop.

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <exception>
#include <filesystem>
#include <iostream>

#include "shader.h"
#include <algorithm>
#include "vec3.h"
#include <numbers>

const double ASPECT_RATIO = 16.0 / 9.0;
const int IMAGE_WIDTH = 1920;
const int IMAGE_HEIGHT = std::max(1, int(IMAGE_WIDTH / ASPECT_RATIO));   // 1920 / 1.7778 = 1080

// glUniform3f takes floats; Vec3 holds doubles
void set_vec3(GLuint program, const char* name, const Vec3& v)
{
    glUniform3f(glGetUniformLocation(program, name), float(v.x), float(v.y), float(v.z));
}

// Degrees to radians
inline double degrees_to_radians(double degrees) { 
    return degrees * std::numbers::pi / 180.0; 
}

struct Camera {
    // computed once by initialize(), then sent to the shader
    Point3 center;
    Point3 pixel00_loc;
    Vec3   pixel_delta_u;
    Vec3   pixel_delta_v;
	Vec3  defocus_disk_u;
	Vec3  defocus_disk_v;
	double vfov = 90.0;   // vertical field of view, degrees
	double defocus_angle = 0.0;   // 13: angle of lens to the focal plane
	double focus_distance = 10.0;   // 13: distance from lens to focal plane

    // 12.2: where the camera is, what it aims at, and which way is up for the world
    Point3 lookfrom = Point3(0, 0, 0);
    Point3 lookat   = Point3(0, 0, -1);
    Vec3   vup      = Vec3(0, 1, 0);

    void initialize(int image_width, int image_height)
    {
        center = lookfrom;

        // the viewport sits on the target point; vfov still sets how much is seen  
		double viewport_height = 2.0 * focus_distance * tan(degrees_to_radians(vfov) / 2.0);
        double viewport_width = viewport_height * (double(image_width) / image_height);

        // 12.2: the camera's own axes, replacing the fixed x, y, z
        Vec3 w = unit_vector(lookfrom - lookat);   // backwards, out of the camera's back
        Vec3 u = unit_vector(cross(vup, w));       // right
        Vec3 v = cross(w, u);                      // up (w and u are unit and at 90 degrees, so already unit)

        Vec3 viewport_u = viewport_width * u;
        Vec3 viewport_v = viewport_height * v;     // up: OpenGL row 0 is the bottom (the book uses -v)

        pixel_delta_u = viewport_u / image_width;
        pixel_delta_v = viewport_v / image_height;

        Point3 lower_left = center - focus_distance * w - viewport_u / 2 - viewport_v / 2;
        pixel00_loc = lower_left + 0.5 * (pixel_delta_u + pixel_delta_v);
		double defocus_radius = focus_distance * tan(degrees_to_radians(defocus_angle) / 2.0);
		defocus_disk_u = u * defocus_radius;
		defocus_disk_v = v * defocus_radius;
    }

    void upload(GLuint program) const
    {
        set_vec3(program, "uCamCenter", center);
        set_vec3(program, "uPixel00", pixel00_loc);
        set_vec3(program, "uPixelDeltaU", pixel_delta_u);
        set_vec3(program, "uPixelDeltaV", pixel_delta_v);
		set_vec3(program, "uDefocusDiskU", defocus_disk_u);
		set_vec3(program, "uDefocusDiskV", defocus_disk_v);
    }
};

int main(int, char* argv[])
{
    if (!glfwInit()) { std::cout << "Failed to init GLFW\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);   // fixed image size, like the book's

    GLFWwindow* window = glfwCreateWindow(IMAGE_WIDTH, IMAGE_HEIGHT,
                                          "Ray Tracing in One Weekend", NULL, NULL);
    if (!window) { std::cout << "Failed to create window\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cout << "Failed to init GLAD\n"; return -1; }

    // The build copies shaders/ next to the executable, so find them from there
    // rather than from whatever folder the program was started in.
    const auto shader_dir = std::filesystem::absolute(argv[0]).parent_path() / "shaders";

    GLuint trace = 0;
    try {
        trace = load_shader_program(shader_dir / "fullscreen.vs.vert", shader_dir / "tracer.fs");
    } catch (const std::exception& e) {
        std::cout << e.what() << '\n';
        glfwTerminate();
        return -1;
    }

    // Chapter 7: the camera's viewport math is the same for every pixel,
    // so do it once here instead of in every shader run.
    Camera cam;
    cam.vfov     = 20;    // the book then tries 20 to zoom in
    cam.lookfrom = Point3(-2, 2, 1);     // up, left and behind the spheres
    cam.lookat   = Point3(0, 0, -1);     // the middle sphere
    cam.vup      = Vec3(0, 1, 0);
    cam.defocus_angle = 10;   
    cam.focus_distance = 3.4;
    cam.initialize(IMAGE_WIDTH, IMAGE_HEIGHT);

    unsigned int emptyVAO;
    glGenVertexArrays(1, &emptyVAO);   // core profile refuses to draw with no VAO bound

    while (!glfwWindowShouldClose(window))
    {
        glUseProgram(trace);
        cam.upload(trace);
        glBindVertexArray(emptyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);   // 3 vertices -> 1 triangle -> every pixel

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &emptyVAO);
    glDeleteProgram(trace);
    glfwTerminate();
}
