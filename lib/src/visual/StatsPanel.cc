//
//  StatsPanel.cc
//  avara3d
//
//  Created by Morgan Davis on 12/27/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/visual/StatsPanel.h"

#include <stdexcept>

namespace a3d {
namespace {

    // [Private Non-Member Functions]

    template<typename Sections>
    auto& FindSection(Sections& sections, StatsPanel::Section::Kind kind) {
        for (auto& section : sections) {
            if (section.kind == kind) {
                return section;
            }
        }
        throw std::out_of_range("The requested section is absent from the stats panel configuration.");
    }

} // namespace

// [Public Member Functions]

StatsPanel::Section& StatsPanel::Config::section(Section::Kind kind) {
    return FindSection(sections, kind);
}

const StatsPanel::Section& StatsPanel::Config::section(Section::Kind kind) const {
    return FindSection(sections, kind);
}

} // namespace a3d
