#pragma once
#include <windows.h>
#include <filesystem>
#include <vector>
#include <memory>
#include <algorithm>
#include <array>
#include <string>
#include <cmath>
#include <cstdint>
namespace fs = std::filesystem;
using std::wstring, std::to_wstring;
using Bytes = std::vector<uint8_t>;
struct Adjustment {
    int ev = 40, shadows = 10;
    bool operator==(const Adjustment &) const = default;
};
constexpr Adjustment presets[] = {{0, 0}, {20, 5}, {40, 10}, {70, 15}};
constexpr const wchar_t *titles[] = {L"仅转换", L"轻微", L"标准", L"加强"};
struct Pixel {
    uint16_t r, g, b, a;
};
struct Frame {
    int w = 0, h = 0, origW = 0, origH = 0;
    std::vector<Pixel> data;
    wstring label = L"sRGB";
};
struct Output {
    int w = 0, h = 0;
    Bytes bgra;
};
using Histogram = std::array<std::array<int, 128>, 3>;
Frame load(const fs::path &path, int maxEdge = 0);
Output process(const Frame &source, Adjustment adj, bool png, Histogram *hist = nullptr);
Output chart(const Frame &source);
void encode(const Output &img, const fs::path &path, bool png);
wstring evText(int ev);
