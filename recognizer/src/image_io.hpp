// Image decoding for the photo path and for the golden tests.
#ifndef INFINIT_RECOG_IMAGE_IO_HPP
#define INFINIT_RECOG_IMAGE_IO_HPP

#include <string>

#include "render.hpp"

namespace recog {

// Loads a PNG/JPEG/BMP as a grayscale image with the renderer's convention
// (0 = ink, 255 = paper).  Returns false and fills `error` when the file
// cannot be decoded.
bool loadImage(const std::string& path, GrayImage& out, std::string& error);

}  // namespace recog

#endif  // INFINIT_RECOG_IMAGE_IO_HPP
