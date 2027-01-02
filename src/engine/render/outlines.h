// The shape of a text, for the sign on the wall: on Windows in sign.cpp, on a Mac in platform/mac/outlines.cpp.
#pragma once
#include <string>
#include <vector>

struct Pt { float x, y; };  // y grows downwards
using Outline = std::vector<Pt>;

struct Outlines {
    std::vector<Outline> shapes;
    float first = 0;  // width of the first letter
};

Outlines outlinesOf(const std::wstring& text);
