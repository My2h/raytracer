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
	double vfov = 90.0;   // vertical field of view, degrees

    void initialize(int image_width, int image_height)
    {
        center = Point3(0, 0, 0);

        double focal_length = 1.0;
		double viewport_height = 2.0 * focal_length * tan(degrees_to_radians(vfov) / 2.0);
        double viewport_width = viewport_height * (double(image_width) / image_height);

        Vec3 viewport_u = Vec3(viewport_width, 0, 0);
        Vec3 viewport_v = Vec3(0, viewport_height, 0);   // up: OpenGL row 0 is the bottom

        pixel_delta_u = viewport_u / image_width;
        pixel_delta_v = viewport_v / image_height;

        Point3 lower_left = center - Vec3(0, 0, focal_length) - viewport_u / 2 - viewport_v / 2;
        pixel00_loc = lower_left + 0.5 * (pixel_delta_u + pixel_delta_v);
    }

    void upload(GLuint program) const
    {
        set_vec3(program, "uCamCenter", center);
        set_vec3(program, "uPixel00", pixel00_loc);
        set_vec3(program, "uPixelDeltaU", pixel_delta_u);
        set_vec3(program, "uPixelDeltaV", pixel_delta_v);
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
