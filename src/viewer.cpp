#include "viewer.h"

#include <iostream>
#include <stdexcept>

#include <glad/glad.h>  // must come before GLFW
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "shader.h"

namespace {

void glfw_error_callback(int code, const char* description) {
    std::cerr << "GLFW error " << code << ": " << description << '\n';
}

}  // namespace

void run_viewer(int width, int height, const std::filesystem::path& shader_dir) {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) throw std::runtime_error("Failed to initialize GLFW");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(width, height, "RayTracer", nullptr, nullptr);
    if (!window) {
        glfwTerminate();
        throw std::runtime_error("Failed to create window (OpenGL 3.3 required)");
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        glfwDestroyWindow(window);
        glfwTerminate();
        throw std::runtime_error("Failed to load OpenGL functions with GLAD");
    }

    GLuint program = 0;
    try {
        program = load_shader_program(shader_dir / "fullscreen.vs.vert", shader_dir / "tracer.fs");
    } catch (...) {
        glfwDestroyWindow(window);
        glfwTerminate();
        throw;
    }

    // The vertex shader builds the fullscreen triangle from gl_VertexID,
    // but core profile still requires a VAO to be bound.
    GLuint vao = 0;
    glGenVertexArrays(1, &vao);

    glUseProgram(program);
    const GLint resolution_loc = glGetUniformLocation(program, "uResolution");

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        int fb_width = 0, fb_height = 0;
        glfwGetFramebufferSize(window, &fb_width, &fb_height);
        if (fb_width == 0 || fb_height == 0) continue;  // minimized

        // tracer.fs works in pixels (gl_FragCoord), so the image always
        // fills the whole window at its current size.
        glViewport(0, 0, fb_width, fb_height);
        glUniform2f(resolution_loc, static_cast<float>(fb_width), static_cast<float>(fb_height));

        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glfwSwapBuffers(window);
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
    glfwDestroyWindow(window);
    glfwTerminate();
}
