//
//  PanelPlot.cc
//  avara3d
//
//  Created by Morgan Davis on 12/26/26.
//  Copyright © 2026 Morgan K Davis. All rights reserved.
//

#include "a3d/ui/Panel.h"

#include "PanelDrawing.h"

#include <array>
#include <optional>
#include <stdexcept>

#include <imgui/imgui.h>

#include "a3d/Math.h"

using namespace std;

namespace a3d::ui {

using panel::DrawLabelValue;
using panel::SnapPixel;
using panel::VALUE_GAP;

namespace {

    // [Private Types]

    struct PlotTrace {
        void line(ImVec2 a, ImVec2 b);
        void flush();

        ImDrawList& drawList;
        float       thickness;
        float       shadowOffset;
        bool        stepped;

        // bound scratch space and keep each polyline within a 16-bit vertex range
        array<ImVec2, 512> points {};
        int                count {0};
    };

    // [Private Non-Member Prototypes]

    void DrawPlotSamples(std::span<const float>   samples,
                         const Panel::PlotConfig& config,
                         const ImVec2&            origin,
                         const ImVec2&            limit,
                         float                    thickness,
                         float                    shadowOffset);

} // namespace

// [Public Member Functions]

void Panel::plot(span<const float> samples, PlotConfig config, Padding padding) {

    const float height = scaled(config.height);
    if (!a3d::math::is_finite(height) || height <= 0.0f) {
        throw invalid_argument("Panel plot height must be finite and greater than zero.");
    }
    if ((config.minimum && !a3d::math::is_finite(*config.minimum))
        || (config.maximum && !a3d::math::is_finite(*config.maximum))
        || (config.minimum && config.maximum && *config.minimum >= *config.maximum)) {
        throw invalid_argument("Panel plot bounds must be finite and increasing.");
    }
    if (!config.markers.empty() && config.markers.size() != samples.size()) {
        throw invalid_argument("Panel plot markers must match the sample count.");
    }

    const float width = beginItem(padding);
    if (!_visible) {
        endItem();
        return;
    }

    const ImVec2 position = ImGui::GetCursorScreenPos();
    const bool hasCaption = !config.label.empty() || !config.value.empty();
    const float captionHeight = hasCaption ? SnapPixel(ImGui::GetTextLineHeight() + scaled(3.0f)) : 0.0f;
    const float plotHeight = a3d::math::max(1.0f, SnapPixel(height));
    ImGui::Dummy(ImVec2(width, padding.top + captionHeight + plotHeight + padding.bottom));
    if (!ImGui::IsItemVisible()) {
        endItem();
        return;
    }

    const float textY = position.y + padding.top;
    const ImVec2 origin {position.x + padding.left, textY + captionHeight};
    const ImVec2 limit {position.x + width - padding.right, origin.y + plotHeight};
    if (limit.x <= origin.x) {
        endItem();
        return;
    }

    if (hasCaption) {
        DrawLabelValue({origin.x, textY}, {limit.x, origin.y}, config.label, config.value, scaled(VALUE_GAP),
                       _shadowOffset);
    }

    // match the stats panel's transparent frame and trace insets
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddRect(origin, limit, ImGui::GetColorU32(ImGuiCol_Border), 0.0f, 0,
                      ImGui::GetStyle().FrameBorderSize);
    const ImVec2 inset {scaled(4.0f), scaled(3.0f)};
    const ImVec2 first {origin.x + inset.x, origin.y + inset.y};
    const ImVec2 last {limit.x - inset.x, limit.y - inset.y};
    if (!samples.empty() && first.x < last.x && first.y < last.y) {
        drawList->PushClipRect(origin, limit, true);
        // Dense stats traces can share any panel. Limit their vertex count on older 16-bit backends.
        const auto flags = drawList->Flags;
        if (sizeof(ImDrawIdx) == 2 && !(flags & ImDrawListFlags_AllowVtxOffset)
            && !(flags & ImDrawListFlags_AntiAliasedLinesUseTex)) {
            drawList->Flags &= ~ImDrawListFlags_AntiAliasedLines;
        }
        DrawPlotSamples(samples, config, first, last, scaled(1.0f), _shadowOffset);
        drawList->Flags = flags;
        drawList->PopClipRect();
    }

    endItem();
}

namespace {

    // [Private Member Functions]

    void PlotTrace::line(ImVec2 a, ImVec2 b) {
        if (a.x == b.x && a.y == b.y) {
            return;
        }

        if (count > 0) {
            const auto& last = points[count - 1];
            if (last.x != a.x || last.y != a.y) {
                flush();
            }
        }

        if (count >= 2) {
            const auto& prev = points[count - 2];
            if (prev.y == a.y && a.y == b.y) {
                // extend a flat run without adding vertices
                points[count - 1] = b;
                return;
            }

            // split sharp turns at step corners and spikes to avoid protruding miter joins
            const float dy0 = a.y - prev.y;
            const float dy1 = b.y - a.y;
            const float dot = (a.x - prev.x) * (b.x - a.x) + dy0 * dy1;
            if (dot <= 0.0f) {
                const bool subpixel = a3d::math::abs(dy0) < 1.0f && a3d::math::abs(dy1) < 1.0f;
                if (stepped || !subpixel) {
                    flush();
                }
            }
        }

        if (count == static_cast<int>(points.size())) {
            flush();
        }
        if (count == 0) {
            points[count++] = a;
        }
        points[count++] = b;
    }

    void PlotTrace::flush() {
        if (count == 0) {
            return;
        }

        // AddPolyline expects the half-pixel alignment normally supplied by AddLine
        for (int i = 0; i < count; ++i) {
            points[i].x += shadowOffset + 0.5f;
            points[i].y += shadowOffset + 0.5f;
        }
        drawList.AddPolyline(points.data(), count, IM_COL32_BLACK, 0, thickness);
        for (int i = 0; i < count; ++i) {
            points[i].x -= shadowOffset;
            points[i].y -= shadowOffset;
        }
        drawList.AddPolyline(points.data(), count, IM_COL32_WHITE, 0, thickness);
        count = 0;
    }

    // [Private Non-Member Functions]

    void DrawPlotSamples(span<const float>        samples,
                         const Panel::PlotConfig& config,
                         const ImVec2&            origin,
                         const ImVec2&            limit,
                         float                    thickness,
                         float                    shadowOffset) {

        float minimum = a3d::math::F32_MAX;
        float maximum = -a3d::math::F32_MAX;
        if (!config.minimum || !config.maximum) {
            for (const float value : samples) {
                if (a3d::math::is_finite(value)) {
                    minimum = a3d::math::min(minimum, value);
                    maximum = a3d::math::max(maximum, value);
                }
            }
        }
        minimum = config.minimum.value_or(minimum);
        maximum = config.maximum.value_or(maximum);

        const size_t offset = config.offset % samples.size();
        const size_t tail = samples.size() - offset;
        const auto index = [&](size_t i) { return i < tail ? offset + i : i - tail; };
        const float intervals = static_cast<float>(samples.size() - 1);
        const auto xAt = [&](size_t i) {
            const float t = samples.size() == 1 ? 0.5f : static_cast<float>(i) / intervals;
            return SnapPixel(origin.x + t * (limit.x - origin.x));
        };

        // subtract in double so even opposite finite float extremes have a finite range
        const double range = static_cast<double>(maximum) - minimum;
        const auto yAt = [&](float value) {
            if (range <= 0.0) {
                if (config.minimum) {
                    return limit.y;
                }
                if (config.maximum) {
                    return origin.y;
                }
                return (origin.y + limit.y) * 0.5f;
            }
            const double t = (static_cast<double>(value) - minimum) / range;
            return limit.y - static_cast<float>(a3d::math::clamp(t, 0.0, 1.0)) * (limit.y - origin.y);
        };

        ImDrawList* drawList = ImGui::GetWindowDrawList();
        PlotTrace trace {*drawList, thickness, shadowOffset, config.stepped};
        optional<ImVec2> previous;
        float nextX = xAt(0);
        for (size_t i = 0; i < samples.size();) {
            const float x = nextX;
            const float first = samples[index(i++)];
            float last = first;
            bool valid = a3d::math::is_finite(first);
            const bool connected = previous && valid;
            float low = valid ? first : a3d::math::F32_MAX;
            float high = valid ? first : -a3d::math::F32_MAX;

            // preserve narrow spikes when several samples occupy one pixel column
            while (i < samples.size()) {
                nextX = xAt(i);
                if (nextX != x) {
                    break;
                }
                last = samples[index(i++)];
                valid = a3d::math::is_finite(last);
                if (valid) {
                    low = a3d::math::min(low, last);
                    high = a3d::math::max(high, last);
                }
            }

            if (low > high) {
                previous.reset();
                continue;
            }

            if (connected) {
                const ImVec2 point {x, yAt(first)};
                if (config.stepped && previous->y != point.y) {
                    const ImVec2 corner {x, previous->y};
                    trace.line(*previous, corner);
                    trace.line(corner, point);
                }
                else {
                    trace.line(*previous, point);
                }
            }
            else {
                trace.flush();
            }

            if (low < high) {
                // follow the sample order when the column joins the surrounding trace
                if (first == high || last == low) {
                    trace.line({x, yAt(high)}, {x, yAt(low)});
                }
                else {
                    trace.line({x, yAt(low)}, {x, yAt(high)});
                }
            }
            else if (!connected
                     && (i == samples.size() || !valid || !a3d::math::is_finite(samples[index(i)]))) {
                // a lone sample has no segment on either side
                const float y = yAt(low);
                trace.line({x - thickness, y}, {x + thickness, y});
            }

            if (valid) {
                previous = ImVec2 {x, yAt(last)};
            }
            else {
                previous.reset();
            }
        }
        trace.flush();

        // draw events over the trace, including events at missing samples
        float lastMarkerX = -a3d::math::F32_MAX;
        for (size_t i = 0; i < config.markers.size(); ++i) {
            const float marker = config.markers[index(i)];
            if (a3d::math::is_finite(marker) && marker > 0.0f) {
                const float x = xAt(i);
                if (x != lastMarkerX) {
                    drawList->AddLine({x, origin.y}, {x, limit.y}, IM_COL32(255, 0, 0, 192), thickness);
                    lastMarkerX = x;
                }
            }
        }
    }

} // namespace
} // namespace a3d::ui
