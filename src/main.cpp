// Draws the book's image on the GPU: shaders/tracer.fs runs once per pixel,
// taking the place of the book's per-pixel loop.

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <exception>
#include <filesystem>
#include <iostream>

#include "shader.h"
#include <algorithm>

const double ASPECT_RATIO = 16.0 / 9.0;
const int IMAGE_WIDTH = 400;
const int IMAGE_HEIGHT = std::max(1, int(IMAGE_WIDTH / ASPECT_RATIO));   // 400 / 1.7778 = 225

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

    unsigned int emptyVAO;
    glGenVertexArrays(1, &emptyVAO);   // core profile refuses to draw with no VAO bound

    while (!glfwWindowShouldClose(window))
    {
        glUseProgram(trace);
        glUniform2f(glGetUniformLocation(trace, "uResolution"), (float)IMAGE_WIDTH, (float)IMAGE_HEIGHT);
        glBindVertexArray(emptyVAO);
        glDrawArrays(GL_TRIANGLES, 0, 3);   // 3 vertices -> 1 triangle -> every pixel

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glDeleteVertexArrays(1, &emptyVAO);
    glDeleteProgram(trace);
    glfwTerminate();
}
