//
//  Profiler.h
//  avara3d
//
//  Created by Morgan Davis on 12/6/25.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#ifndef AVARA3D_PROFILE_PROFILER_H
#define AVARA3D_PROFILE_PROFILER_H

#include <array>
#include <chrono>
#include <cstddef>
#include <map>
#include <string>
#include <type_traits>

namespace a3d {

class Profiler {

public:
    // [Internal Types]

    enum class Tag {
        Frame,
        Render,
        RenderGather,
        RenderAssemble,
        RenderSort,
        RenderResolve,
        RenderSubmit,
        Panel,
        Present,
        Physics,
        RunnerUpdate,
        InputDidUpdate,
        SceneWillStep,
        SceneDidStep,
        FrameDidBegin,
        ContactDidBegin,
        ContactDidContinue,
        ContactDidEnd,
        Count ///< Number of timing tags. Keep this last.
    };

    // [Internal Lifecycle Functions]

    Profiler() noexcept(std::is_nothrow_default_constructible_v<decltype(_keyedSamples)>);

    Profiler(const Profiler&)            = delete;
    Profiler& operator=(const Profiler&) = delete;

    Profiler(Profiler&&)                           = delete;
    Profiler&                operator=(Profiler&&) = delete;

    // [Internal Member Functions]

    void                     add(Tag tag, std::chrono::nanoseconds ns) noexcept;
    void                     add(const std::string& key, std::chrono::nanoseconds ns) noexcept; // ! untested

    // ! TEMPORARY !
    // void                     subtract(Tag tag, std::chrono::nanoseconds ns); // ! untested
    // void                     subtract(const std::string& key, std::chrono::nanoseconds ns); // ! untested

    std::chrono::nanoseconds time(Tag tag) const;
    std::chrono::nanoseconds time(const std::string& key); // ! untested

    void                     reset();

private:
    // [Private Constants]

    static constexpr std::size_t                    TAG_COUNT = static_cast<std::size_t>(Tag::Count);

    // [Private Member Variables]

    std::array<std::chrono::nanoseconds, TAG_COUNT> _taggedSamples;
    std::map<std::string, std::chrono::nanoseconds> _keyedSamples;
};

} // namespace a3d

#endif // AVARA3D_PROFILE_PROFILER_H
