#pragma once

#include "math_types.hpp"

#include <raylib.h>

#include <cmath>

// The only place where integer types meet raylib's float types.

inline Vector2 ToVector2(const Vec2i& v)
{
    return { static_cast<float>(v.x), static_cast<float>(v.y) };
}

inline Rectangle ToRectangle(const Recti& r)
{
    return { static_cast<float>(r.x), static_cast<float>(r.y),
             static_cast<float>(r.width), static_cast<float>(r.height) };
}

inline Vec2i ToVec2i(const Vector2& v)
{
    return { static_cast<int>(std::lround(v.x)), static_cast<int>(std::lround(v.y)) };
}

// Mouse position in screen pixels.
inline Vec2i MouseScreenPosition()
{
    return ToVec2i(GetMousePosition());
}
