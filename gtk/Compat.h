/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The few Haiku types the tools and the canvas were written with, so their
 * arithmetic can stay as it is. A Rect is inclusive, as in Haiku: it covers
 * the pixels left..right and top..bottom, so its width in pixels is
 * IntegerWidth() + 1.
 */
#ifndef COMPAT_H
#define COMPAT_H

#include <math.h>
#include <stdint.h>

#include <algorithm>

typedef int32_t int32;
typedef uint32_t uint32;
typedef int64_t int64;
typedef uint8_t uint8;

enum {
	B_PRIMARY_MOUSE_BUTTON		= 1,
	B_SECONDARY_MOUSE_BUTTON	= 2
};


struct rgb_color {
	uint8	red;
	uint8	green;
	uint8	blue;
	uint8	alpha;

	bool operator==(const rgb_color& other) const
	{
		return red == other.red && green == other.green
			&& blue == other.blue && alpha == other.alpha;
	}
	bool operator!=(const rgb_color& other) const { return !(*this == other); }
};

inline rgb_color
make_color(uint8 red, uint8 green, uint8 blue, uint8 alpha = 255)
{
	rgb_color color = { red, green, blue, alpha };
	return color;
}


struct Point {
	float	x;
	float	y;

	Point() : x(0), y(0) {}
	Point(float x, float y) : x(x), y(y) {}

	bool operator==(const Point& other) const
		{ return x == other.x && y == other.y; }
	bool operator!=(const Point& other) const { return !(*this == other); }
	Point operator-(const Point& other) const
		{ return Point(x - other.x, y - other.y); }
	Point operator+(const Point& other) const
		{ return Point(x + other.x, y + other.y); }
};


struct Rect {
	float	left;
	float	top;
	float	right;
	float	bottom;

	// Invalid, as Haiku's BRect() is.
	Rect() : left(0), top(0), right(-1), bottom(-1) {}
	Rect(float left, float top, float right, float bottom)
		: left(left), top(top), right(right), bottom(bottom) {}
	Rect(Point leftTop, Point rightBottom)
		: left(leftTop.x), top(leftTop.y), right(rightBottom.x),
		bottom(rightBottom.y) {}

	bool IsValid() const { return left <= right && top <= bottom; }
	float Width() const { return right - left; }
	float Height() const { return bottom - top; }
	int32 IntegerWidth() const { return (int32)ceilf(right - left); }
	int32 IntegerHeight() const { return (int32)ceilf(bottom - top); }
	Point LeftTop() const { return Point(left, top); }
	bool Contains(Point point) const
	{
		return point.x >= left && point.x <= right && point.y >= top
			&& point.y <= bottom;
	}
	Rect InsetByCopy(float dx, float dy) const
		{ return Rect(left + dx, top + dy, right - dx, bottom - dy); }
	// Union
	Rect operator|(const Rect& other) const
	{
		return Rect(std::min(left, other.left), std::min(top, other.top),
			std::max(right, other.right), std::max(bottom, other.bottom));
	}
	// Intersection; invalid if they don't meet
	Rect operator&(const Rect& other) const
	{
		return Rect(std::max(left, other.left), std::max(top, other.top),
			std::min(right, other.right), std::min(bottom, other.bottom));
	}
};

#endif	// COMPAT_H
