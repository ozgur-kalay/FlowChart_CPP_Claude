#pragma once

// Floor division / modulo for b > 0 (correct for negative a, unlike / and %).
constexpr long long FloorDiv(long long a, long long b)
{
    const long long q = a / b;
    return (a % b != 0 && a < 0) ? q - 1 : q;
}

constexpr long long FloorMod(long long a, long long b)
{
    return a - FloorDiv(a, b) * b;
}

// Integer geometry types. The app works in whole pixels (no floating point);
// convert to float only at raylib boundaries (see raylib_convert.hpp).

struct Vec2i
{
    int x = 0;
    int y = 0;

    constexpr Vec2i operator+(const Vec2i& o) const { return { x + o.x, y + o.y }; }
    constexpr Vec2i operator-(const Vec2i& o) const { return { x - o.x, y - o.y }; }
    constexpr Vec2i& operator+=(const Vec2i& o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2i& operator-=(const Vec2i& o) { x -= o.x; y -= o.y; return *this; }
    constexpr bool operator==(const Vec2i&) const = default;
};

struct Recti
{
    int x = 0;      // left
    int y = 0;      // top
    int width = 0;
    int height = 0;

    constexpr int Left() const   { return x; }
    constexpr int Top() const    { return y; }
    constexpr int Right() const  { return x + width; }   // exclusive
    constexpr int Bottom() const { return y + height; }  // exclusive

    constexpr Vec2i Position() const { return { x, y }; }
    constexpr Vec2i Size() const     { return { width, height }; }
    constexpr Vec2i Center() const   { return { x + width / 2, y + height / 2 }; }

    constexpr bool Contains(const Vec2i& p) const
    {
        return p.x >= Left() && p.x < Right() && p.y >= Top() && p.y < Bottom();
    }

    // True if the rectangles overlap or touch.
    constexpr bool Touches(const Recti& o) const
    {
        return Left() <= o.Right() && o.Left() <= Right() &&
               Top() <= o.Bottom() && o.Top() <= Bottom();
    }

    constexpr Recti Expanded(int amount) const
    {
        return { x - amount, y - amount, width + 2 * amount, height + 2 * amount };
    }

    constexpr bool operator==(const Recti&) const = default;
};
