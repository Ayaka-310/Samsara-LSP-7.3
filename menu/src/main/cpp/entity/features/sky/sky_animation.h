#pragma once
#include <cmath>

namespace SkyAnimation {
inline float wrap(float hour) {
    float value = std::fmod(hour, 24.f);
    return value < 0 ? value + 24.f : value;
}

inline float smooth(float x) {
    x = x < 0 ? 0 : (x > 1 ? 1 : x);
    return x * x * (3 - 2 * x);
}

inline float fade(float hour, float startIn, float endIn, float startOut, float endOut) {
    float h = wrap(hour - startIn);
    float inEnd = wrap(endIn - startIn);
    float outStart = wrap(startOut - startIn);
    float outEnd = wrap(endOut - startIn);
    if (h <= inEnd)
        return smooth(h / inEnd);
    if (h < outStart)
        return 1;
    if (h < outEnd)
        return 1 - smooth((h - outStart) / (outEnd - outStart));
    return 0;
}

inline float opacity(float hour) {
    // The supplied day and night source images are byte-identical.
    float day = fade(hour, 5.5f, 6.f, 17.f + 50.f / 60.f, 18.f + 40.f / 60.f);
    float night = fade(hour, 18.5f, 18.75f, 5.f + 10.f / 60.f, 5.f + 25.f / 60.f);
    float sum = day + night;
    return sum > 1 ? 1 : sum;
}

inline float angle(float hour) {
    return -wrap(hour) * 15.f;
}
}
