//
//  Environment.h
//  avara3d
//
//  Created by Morgan Davis on 8/19/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_ENVIRONMENT_H
#define AVARA3D_ENVIRONMENT_H

#include <cstdint>
#include <string_view>

#include "a3d/util/Bitmask.h"

namespace a3d {

// [Public Types]

/** @brief Identifies individual A3D target platforms and platform groups. */
enum class Platform : std::uint8_t {
    None = 0, ///< No platform.

    Linux   = 1 << 0, ///< Linux.
    macOS   = 1 << 1, ///< macOS.
    Windows = 1 << 2, ///< Windows.
    Android = 1 << 3, ///< Android.
    iOS     = 1 << 4, ///< iOS.
    Web     = 1 << 5, ///< WebAssembly/Web.

    Desktop = (1 << 0) | (1 << 1) | (1 << 2), ///< Linux, macOS, or Windows.
    Mobile  = (1 << 3) | (1 << 4)             ///< Android or iOS.
};

/** @brief Identifies target architectures and groups of architectures. */
enum class Architecture : std::uint8_t {
    None = 0, ///< Empty architecture mask.

    X86     = 1 << 0, ///< 32-bit x86.
    X86_64  = 1 << 1, ///< 64-bit x86.
    ARM     = 1 << 2, ///< 32-bit ARM.
    ARM64   = 1 << 3, ///< 64-bit ARM.
    RISCV64 = 1 << 4, ///< 64-bit RISC-V.
    Wasm32  = 1 << 5, ///< 32-bit WebAssembly.
    Wasm64  = 1 << 6, ///< 64-bit WebAssembly.
    Unknown = 1 << 7, ///< Unrecognized compilation target.

    ARMFamily = ARM | ARM64,                      ///< Both ARM targets.
    X86Family = X86 | X86_64,                     ///< Both x86 targets.
    Wasm      = Wasm32 | Wasm64,                  ///< Both WebAssembly targets.
    Bits32    = X86 | ARM | Wasm32,               ///< All recognized 32-bit targets.
    Bits64    = X86_64 | ARM64 | RISCV64 | Wasm64 ///< All recognized 64-bit targets.
};

/** @brief Compile-time information about the current A3D build target. */
namespace env {

    // [Public Constants]

    /** @brief Platform selected for the current build. */
#if defined(A3D_LINUX)
    inline constexpr Platform platform = Platform::Linux;
#elif defined(A3D_MACOS)
    inline constexpr Platform platform = Platform::macOS;
#elif defined(A3D_WINDOWS)
    inline constexpr Platform platform = Platform::Windows;
#elif defined(A3D_ANDROID)
    inline constexpr Platform platform = Platform::Android;
#elif defined(A3D_IOS)
    inline constexpr Platform platform = Platform::iOS;
#elif defined(A3D_WEB)
    inline constexpr Platform platform = Platform::Web;
#else
    #error Unsupported platform.
#endif

    /** @brief Target architecture, including WebAssembly for web builds. */
#if defined(__wasm64__)
    inline constexpr Architecture architecture = Architecture::Wasm64;
#elif defined(__wasm32__) || defined(__EMSCRIPTEN__)
    inline constexpr Architecture architecture = Architecture::Wasm32;
#elif defined(__aarch64__) || defined(__arm64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
    inline constexpr Architecture architecture = Architecture::ARM64;
#elif defined(__arm__) || defined(_M_ARM)
    inline constexpr Architecture architecture = Architecture::ARM;
#elif defined(__x86_64__) || defined(_M_X64)
    inline constexpr Architecture architecture = Architecture::X86_64;
#elif defined(__i386__) || defined(_M_IX86)
    inline constexpr Architecture architecture = Architecture::X86;
#elif defined(__riscv) && defined(__riscv_xlen) && __riscv_xlen == 64
    inline constexpr Architecture architecture = Architecture::RISCV64;
#else
    inline constexpr Architecture architecture = Architecture::Unknown;
#endif

    /** @brief Lowercase name of the build platform. */
    inline constexpr std::string_view platformName = []() -> std::string_view {
        switch (platform) {
            case Platform::Linux:
                return "linux";
            case Platform::macOS:
                return "macos";
            case Platform::Windows:
                return "windows";
            case Platform::Android:
                return "android";
            case Platform::iOS:
                return "ios";
            case Platform::Web:
                return "web";
            default:
                return "unknown";
        }
    }();

    /** @brief Lowercase name of the target architecture. */
    inline constexpr std::string_view architectureName = []() -> std::string_view {
        switch (architecture) {
            case Architecture::X86:
                return "x86";
            case Architecture::X86_64:
                return "x86_64";
            case Architecture::ARM:
                return "arm";
            case Architecture::ARM64:
                return "arm64";
            case Architecture::RISCV64:
                return "riscv64";
            case Architecture::Wasm32:
                return "wasm32";
            case Architecture::Wasm64:
                return "wasm64";
            default:
                return "unknown";
        }
    }();

    // [Public Functions]

    /** @brief Returns whether the current build platform matches any platform in @p platforms. */
    constexpr bool is(Platform platforms) noexcept {

        return util::bitmask::any(platform, platforms);
    }

    /** @brief Returns whether the current target matches any architecture in @p architectures. */
    constexpr bool is(Architecture architectures) noexcept {

        return util::bitmask::any(architecture, architectures);
    }

} // namespace env

namespace util::bitmask {

    // [Internal Types]

    template<>
    struct enable_ops<Platform> : std::true_type {};

    template<>
    struct enable_ops<Architecture> : std::true_type {};

} // namespace util::bitmask
} // namespace a3d

#endif // AVARA3D_ENVIRONMENT_H
