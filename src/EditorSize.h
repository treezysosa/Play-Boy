#pragma once
#include <algorithm>
#include <array>

namespace pb::editorSize {
constexpr std::array<int, 10> percentages{0, 50, 55, 60, 65, 70, 75, 80, 90, 100};

// Work in JUCE logical pixels. Reserve space for the DAW toolbar and wrapper.
// 1% of the design canvas is exactly 12 x 8, preserving the 3:2 ratio.
constexpr int initialPercent(int width, int height, int saved) {
    const int limit = std::max(50, std::min((width - 48) / 12, (height - 144) / 8));
    for (int value : percentages)
        if (value && saved == value)
            return std::min(value, limit);
    return std::min(70, limit);
}
} // namespace pb::editorSize
