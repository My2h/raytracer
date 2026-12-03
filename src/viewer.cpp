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

// Fits the image inside the framebuffer without stretching (letterboxing).
void set_letterboxed_viewport(int fb_width, int fb_height, double image_aspect) {
    int w = fb_width;
    int h = static_cast<int>(fb_width / image_aspect);
    if (h > fb_height) {
        h = fb_height;
        w = static_cast<int>(fb_height * image_aspect);
    }
    glViewport((fb_width - w) / 2, (fb_height - h) / 2, w, h);
}

}  // namespace

void show_image(const Image& image, const std::filesystem::path& shader_dir) {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) throw std::runtime_error("Failed to initialize GLFW");

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(image.width * 2, image.height * 2, "RayTracer", nullptr, nullptr);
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
        program = load_shader_program(shader_dir / "fullscreen.vert", shader_dir / "display.frag");
    } catch (...) {
        glfwDestroyWindow(window);
        glfwTerminate();
        throw;
    }

    // Upload the rendered image to a texture.
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);  // RGB rows aren't always 4-byte aligned
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, image.width, image.height, 0,
                 GL_RGB, GL_UNSIGNED_BYTE, image.pixels.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // The vertex shader builds the fullscreen triangle from gl_VertexID,
    // but core profile still requires a VAO to be bound.
    GLuint vao = 0;
    glGenVertexArrays(1, &vao);

    glUseProgram(program);
    glUniform1i(glGetUniformLocation(program, "renderedImage"), 0);

    const double image_aspect = static_cast<double>(image.width) / image.height;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);

        int fb_width = 0, fb_height = 0;
        glfwGetFramebufferSize(window, &fb_width, &fb_height);
        if (fb_width == 0 || fb_height == 0) continue;  // minimized

        glViewport(0, 0, fb_width, fb_height);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        set_letterboxed_viewport(fb_width, fb_height, image_aspect);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);

        glfwSwapBuffers(window);
    }

    glDeleteVertexArrays(1, &vao);
    glDeleteTextures(1, &texture);
    glDeleteProgram(program);
    glfwDestroyWindow(window);
    glfwTerminate();
}
