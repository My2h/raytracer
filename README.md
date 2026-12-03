# RayTracer

A CPU ray tracer written in C++20.

Right now it renders a single sphere, shaded by its surface normal, over a sky gradient, and saves the result as a PPM image.

## Building

You need CMake 3.20 or newer and a C++20 compiler (MSVC, Clang or GCC).

```sh
cmake -S . -B build
cmake --build build --config Release
```

In Visual Studio, use **File → Open → Folder** on this directory. Visual Studio reads `CMakeLists.txt` directly.

## Running

```sh
./build/Release/raytracer image.ppm   # MSVC
./build/raytracer image.ppm           # single-config generators
```

If you leave out the path, it writes `image.ppm` in the current directory. To view a PPM, use an image viewer that supports the format (GIMP, IrfanView), or convert it with ImageMagick: `magick image.ppm image.png`.

## Roadmap

- [x] Rays, a camera and a sphere
- [ ] Hittable objects and a scene list
- [ ] Antialiasing
- [ ] Diffuse, metal and glass materials
- [ ] Movable camera and defocus blur
- [ ] Multithreaded rendering
- [ ] PNG output
