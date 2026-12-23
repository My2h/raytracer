// Draws the book's image on the GPU: shaders/tracer.fs runs once per pixel,
// taking the place of the book's per-pixel loop.

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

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

    GLuint trace = 0;     // adds new samples into a float texture
    GLuint display = 0;   // averages that texture, gamma-corrects, draws to the window
    try {
        trace   = load_shader_program(shader_dir / "fullscreen.vs.vert", shader_dir / "tracer.fs");
        display = load_shader_program(shader_dir / "fullscreen.vs.vert", shader_dir / "display.fs");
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

    // Progressive rendering: two float textures hold the running totals
    // (rgb = sum of linear colours, a = sample count). Each frame reads one and
    // writes the other, then they swap ("ping-pong"), because OpenGL can't read
    // and write the same texture in one draw.
    // GL_RGBA32F: totals go far above 1.0 and need fine precision; an 8-bit
    // texture would clamp them to 1 (white) and round small updates away.
    GLuint accumTex[2], accumFBO[2];
    glGenTextures(2, accumTex);
    glGenFramebuffers(2, accumFBO);
    for (int i = 0; i < 2; i++) {
        glBindTexture(GL_TEXTURE_2D, accumTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, IMAGE_WIDTH, IMAGE_HEIGHT, 0, GL_RGBA, GL_FLOAT, nullptr);
        // no mipmaps, so the filter must not ask for them, or the texture counts as incomplete
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

        // a framebuffer object makes draws go into this texture instead of the window
        glBindFramebuffer(GL_FRAMEBUFFER, accumFBO[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, accumTex[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            std::cout << "Accumulation framebuffer is incomplete\n";
            glfwTerminate();
            return -1;
        }
    }

    // start both totals at zero; call again whenever the camera moves (WASD later)
    auto reset_accumulation = [&]() {
        glClearColor(0, 0, 0, 0);
        for (int i = 0; i < 2; i++) {
            glBindFramebuffer(GL_FRAMEBUFFER, accumFBO[i]);
            glClear(GL_COLOR_BUFFER_BIT);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    };
    reset_accumulation();

    // Stop adding samples here: the image is clean long before, and float totals
    // slowly lose precision after millions of samples. (The book's final render uses 500.)
    const unsigned int TARGET_SAMPLES = 1000;

    int readIdx = 0;          // texture holding the latest totals
    unsigned int frame = 0;   // seeds the random numbers, so every frame differs

    while (!glfwWindowShouldClose(window))
    {
        bool done = frame >= TARGET_SAMPLES;   // frame = samples so far (1 sample per pixel per frame)
        glBindVertexArray(emptyVAO);
        glActiveTexture(GL_TEXTURE0);

        if (!done) {
            // 1. trace: read totals from accumTex[read], write totals + new samples into accumTex[write]
            int writeIdx = 1 - readIdx;
            glBindFramebuffer(GL_FRAMEBUFFER, accumFBO[writeIdx]);
            glViewport(0, 0, IMAGE_WIDTH, IMAGE_HEIGHT);
            glUseProgram(trace);
            cam.upload(trace);
            glUniform1ui(glGetUniformLocation(trace, "uFrame"), frame);
            glBindTexture(GL_TEXTURE_2D, accumTex[readIdx]);
            glUniform1i(glGetUniformLocation(trace, "uAccum"), 0);   // 0 = texture unit 0
            glDrawArrays(GL_TRIANGLES, 0, 3);   // 3 vertices -> 1 triangle -> every pixel

            // this frame's output is next frame's input
            readIdx = writeIdx;
            frame++;

            if (frame % 30 == 0 || frame == TARGET_SAMPLES) {   // show progress in the title bar
                std::string title = "Ray Tracing in One Weekend - " + std::to_string(frame) + " samples";
                glfwSetWindowTitle(window, title.c_str());
            }
        }

        // 2. display: average the latest totals and show them in the window
        glBindFramebuffer(GL_FRAMEBUFFER, 0);   // 0 = the window
        glViewport(0, 0, IMAGE_WIDTH, IMAGE_HEIGHT);
        glUseProgram(display);
        glBindTexture(GL_TEXTURE_2D, accumTex[readIdx]);
        glUniform1i(glGetUniformLocation(display, "uAccum"), 0);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glfwSwapBuffers(window);
        if (done)
            glfwWaitEvents();   // finished: sleep until something happens (no busy GPU)for 
        else
            glfwPollEvents();   // still rendering: check input and keep going
    }

    glDeleteFramebuffers(2, accumFBO);
    glDeleteTextures(2, accumTex);
    glDeleteVertexArrays(1, &emptyVAO);
    glDeleteProgram(display);
    glDeleteProgram(trace);
    glfwTerminate();
}
