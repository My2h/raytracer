# RayTracer

A CPU ray tracer written in C++20.

Right now the window draws a red/green gradient on the GPU with the fragment shader `shaders/tracer.fs`, one shader run per pixel. The CPU renderer can still save a single normal-shaded sphere as a PPM image.

## Building

You need CMake 3.20 or newer and a C++20 compiler (MSVC, Clang or GCC). [GLFW](https://www.glfw.org) is downloaded automatically when CMake configures. The [GLAD](https://github.com/Dav1dde/glad) OpenGL 3.3 core loader is included in the repo (`include/glad`, `include/KHR`, `src/glad.c`).

```sh
cmake -S . -B build
cmake --build build --config Release
```

In Visual Studio, use **File → Open → Folder** on this directory. Visual Studio reads `CMakeLists.txt` directly.

## Running

```sh
./build/Release/raytracer             # MSVC: open the window
./build/Release/raytracer image.ppm   # also save the CPU render as image.ppm
```

Press Esc to close the window. With single-config generators the executable is at `./build/raytracer`. To view a PPM, use an image viewer that supports the format (GIMP, IrfanView), or convert it with ImageMagick: `magick image.ppm image.png`.

## Roadmap

- [x] Rays, a camera and a sphere
- [ ] Hittable objects and a scene list
- [ ] Antialiasing
- [ ] Diffuse, metal and glass materials
- [ ] Movable camera and defocus blur
- [ ] Multithreaded rendering
- [ ] PNG output
