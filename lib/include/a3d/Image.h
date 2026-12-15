//
//  Image.h
//  avara3d
//
//  Created by Morgan Davis on 10/21/16.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_IMAGE_H
#define AVARA3D_IMAGE_H

#include <filesystem>

#include "a3d/Buffer.h"

namespace a3d {

/**
 * @brief Owns decoded pixel data and its dimensions.
 *
 * Images decoded from encoded file or Buffer data are converted to four-byte
 * RGBA pixels. They are vertically flipped by default to match A3D texture
 * coordinates. Copying an Image deep-copies its pixels. Moving transfers the
 * storage and leaves the source with an empty buffer and zero dimensions.
 */
class Image {

public:
    // [Public Types]

    /** @brief Describes the stored RGB values. Alpha is always linear. */
    enum class Encoding {
        Linear,
        SRGB
    };

    // [Public Lifecycle Functions]

    /**
     * @brief Loads and decodes an image from @p path.
     *
     * @param flipVertical vertically flips the decoded pixels when true.
     * @param flipHorizontal horizontally mirrors the decoded pixels when true.
     * @param encoding How to interpret RGB values. No conversion is performed.
     * @throws std::runtime_error if the file cannot be read or its image data cannot be decoded.
     */
    explicit Image(const std::filesystem::path& path,
                   bool                         flipVertical   = true,
                   bool                         flipHorizontal = false,
                   Encoding                     encoding       = Encoding::SRGB);

    /**
     * @brief Decodes encoded image data from @p buffer.
     *
     * @param flipVertical vertically flips the decoded pixels when true.
     * @param flipHorizontal horizontally mirrors the decoded pixels when true.
     * @param encoding How to interpret RGB values. No conversion is performed.
     * @throws std::runtime_error if the image data cannot be decoded.
     */
    explicit Image(const Buffer& buffer,
                   bool          flipVertical   = true,
                   bool          flipHorizontal = false,
                   Encoding      encoding       = Encoding::SRGB);

    /**
     * @brief Creates an image from already decoded pixels.
     *
     * The caller is responsible for supplying a buffer compatible with
     * @p width, @p height, and @p bytesPerPixel.
     *
     * @param buffer raw pixel data. Pass std::move(buffer) to transfer the storage without copying the pixels.
     * @param flipVertical vertically flips the pixels when true.
     * @param flipHorizontal horizontally mirrors the pixels when true.
     * @param encoding How to interpret RGB values. No conversion is performed.
     * @throws std::runtime_error if horizontal flipping is requested for data that is not four bytes per pixel.
     */
    Image(Buffer   buffer,
          unsigned width,
          unsigned height,
          unsigned bytesPerPixel,
          bool     flipVertical   = true,
          bool     flipHorizontal = false,
          Encoding encoding       = Encoding::Linear);

    Image(const Image&)            = default;
    Image& operator=(const Image&) = default;

    Image(Image&& other) noexcept;
    Image& operator=(Image&& other) noexcept;

    ~Image();

    // [Public Member Functions]

    /** @brief Returns the image width in pixels. */
    unsigned               width() const;

    /** @brief Returns the image height in pixels. */
    unsigned               height() const;

    /** @brief Returns the number of bytes stored for each pixel. */
    unsigned               bytesPerPixel() const;

    /** @brief Returns the encoding of the stored RGB values. */
    Encoding               encoding() const;

    /**
     * @brief Returns an inverted Image with its own pixel buffer.
     *
     * For four-byte pixels, RGB is inverted while alpha is preserved. For
     * other pixel sizes, every stored byte is inverted.
     */
    Image                  inverted() const;

    /** @brief Returns read-only access to the image's pixel buffer. */
    const Buffer&          buffer() const;

    /**
     * @brief Writes the image pixels to a PNG file at @p path.
     *
     * @return true on success; false if the PNG could not be written.
     */
    bool                   writePNG(const std::filesystem::path& path) const;

private:
    // [Private Member Functions]

    void     loadBuffer(const Buffer& buffer, bool flipVertical, bool flipHorizontal);
    void     flipVertical(); // "flip"
    void     flipHorizontal(); // "mirror"

    // [Private Member Variables]

    // Copy the buffer first so a failed allocation leaves the dimensions unchanged.
    Buffer   _buffer;
    unsigned _width;
    unsigned _height;
    unsigned _bytesPerPixel;
    Encoding _encoding;
};

} // namespace a3d

#endif // AVARA3D_IMAGE_H
