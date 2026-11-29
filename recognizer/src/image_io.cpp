#include "image_io.hpp"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#include "stb_image.h"

#include "preprocess.hpp"

namespace recog {

bool loadImage(const std::string& path, GrayImage& out, std::string& error) {
    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char* data = stbi_load(path.c_str(), &width, &height, &channels, 3);
    if (!data) {
        const char* reason = stbi_failure_reason();
        error = "cannot decode " + path + ": " + (reason ? reason : "unknown error");
        return false;
    }
    out = grayFromRgb(data, width, height, 3);
    stbi_image_free(data);
    return true;
}

}  // namespace recog
