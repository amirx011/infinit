// The STB implementations, isolated in one translation unit.
//
// stb_image is third-party code that is noisy under -Wall; CMake compiles this
// file alone with -w, so image.cpp — the EXIF parser and the OpenCV glue — can
// keep the project's warnings. The decoder set is deliberately small: a scan is
// a JPEG, PNG, BMP, TGA or GIF, and dropping the rest keeps the library small.

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_ONLY_BMP
#define STBI_ONLY_TGA
#define STBI_ONLY_GIF
#include "../third_party/stb_image.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "../third_party/stb_image_write.h"
