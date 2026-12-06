#include "eye.hpp"

#include <array>
#include <cmath>
#include <string_view>

namespace {
BYTE channel(double start, double end, double level) {
    return static_cast<BYTE>(start + (end - start) * std::clamp(level, 0.0, 1.0));
}

COLORREF tint(double r, double g, double b, double strength) {
    return RGB(channel(0, r, strength), channel(0, g, strength), channel(0, b, strength));
}

double smooth(double x) {
    x = std::clamp(x, 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}
}

void paintAsciiEye(HDC destination, const RECT& bounds, HFONT font, bool large, ULONGLONG elapsed) {
    const int width = bounds.right - bounds.left;
    const int height = bounds.bottom - bounds.top;
    if (width <= 0 || height <= 0) return;
    const auto dc = CreateCompatibleDC(destination);
    if (!dc) return;
    const auto bitmap = CreateCompatibleBitmap(destination, width, height);
    if (!bitmap) { DeleteDC(dc); return; }
    const auto previousBitmap = SelectObject(dc, bitmap);
    const auto previousFont = SelectObject(dc, font);
    PatBlt(dc, 0, 0, width, height, BLACKNESS);
    SetBkMode(dc, TRANSPARENT);

    constexpr int columns = 47;
    const int rows = large ? 17 : 12;
    const double time = elapsed / 1000.0;
    constexpr double approach = 6.4, holdEnd = 7.6, returnEnd = 11.0, period = 12.0;
    const double phase = std::fmod(time, period);
    const double progress = phase < holdEnd ? smooth(phase / approach) :
        1.0 - smooth((phase - holdEnd) / (returnEnd - holdEnd));
    const double zoom = std::exp2(3.0 * progress);
    const double inverseZoom = 1.0 / zoom;
    const double closeup = smooth((zoom - 3.4) / 4.3);
    const double gazeX = 0.082 * std::sin(time * 0.79);
    const double gazeY = 0.051 * std::sin(time * 1.13);
    const double screenGazeX = gazeX * inverseZoom;
    const double screenGazeY = gazeY * inverseZoom;
    const double blink = (phase - 11.38) / 0.30;
    const double opening = blink > 0.0 && blink < 1.0 ?
        1.0 - 0.93 * std::sin(blink * 3.141592653589793) : 1.0;
    const double irisHeight = 0.83 + 0.045 * std::sin(time * 0.72);
    const double irisWidth = irisHeight * height / width;
    constexpr std::wstring_view fine = L".,::'..:";
    constexpr std::wstring_view medium = L"---=:+/=";
    constexpr std::wstring_view bright = L"01+=*#01";

    struct Column { double x, dx, edge, lid; };
    std::array<Column, columns> projection{};
    for (int column = 0; column < columns; ++column) {
        const double screenX = (column + 0.5) / columns * 2.0 - 1.0;
        const double x = gazeX + (screenX - screenGazeX) * inverseZoom;
        projection[column] = {x, (x - gazeX) / irisWidth,
            opening * 0.79 * std::pow(std::max(0.0, 1.0 - x * x), 0.78), -0.04 * x};
    }

    for (int row = 0; row < rows; ++row) {
        const double screenY = (row + 0.5) / rows * 2.0 - 1.0;
        const double y = gazeY + (screenY - screenGazeY) * inverseZoom;
        const double dy = (y - gazeY) / irisHeight;
        for (int column = 0; column < columns; ++column) {
            const auto [x, dx, edge, lid] = projection[column];
            const double above = std::abs(y - lid) - edge;
            if (above > 0.16 || std::abs(x) > 0.98) continue;

            const double radius = std::hypot(dx, dy);
            const unsigned index = static_cast<unsigned>((column * 13 + row * 5 + column * row * 3) & 7);
            COLORREF color;
            wchar_t glyph;
            if (above > -0.035) {
                const double fade = 1.0 - std::max(above, 0.0) / 0.18;
                color = tint(197, 90, 42, (0.43 + 0.35 * (1.0 - std::abs(x))) * fade);
                glyph = above > 0.06 ? fine[index] : medium[index];
            } else if (radius < 0.40) {
                glyph = fine[index];
                color = tint(102, 62, 41, (0.16 + radius * 0.42) * (1.0 - closeup));
                if (closeup > 0.01) {
                    const double screenX = (column + 0.5) / columns * 2.0 - 1.0;
                    const double orbX = (screenX - screenGazeX) * width / height;
                    const double orbY = screenY - screenGazeY;
                    const double orb = std::hypot(orbX, orbY) / 0.38;
                    if (orb < 1.10) {
                        const double edgeGlow = 1.0 - smooth((orb - 0.83) / 0.27);
                        const double line = 0.72 + 0.28 * std::cos(orbY * 30.0 - time * 0.65);
                        const double glow = closeup * edgeGlow * line * (0.66 + 0.34 * (1.0 - std::min(1.0, orb)));
                        color = tint(250, 106.0 + 65.0 * glow, 46.0 + 53.0 * glow, glow);
                        glyph = glow > 0.45 ? bright[index] : medium[index];
                    } else {
                        const auto noise = (static_cast<unsigned>(column + 1) * 73856093u) ^
                                           (static_cast<unsigned>(row + 1) * 19349663u);
                        if ((noise ^ (noise >> 11)) % 47 < 4) {
                            const double pulse = 0.39 + 0.25 * std::sin(time * 1.72 + (noise & 63u));
                            color = tint(240, 194, 158, closeup * pulse);
                            glyph = pulse > 0.52 ? L'+' : L'.';
                        }
                    }
                }
            } else if (radius < 1.02) {
                const double angle = std::atan2(dy, dx);
                const double spokes = 0.5 + 0.5 * std::sin(angle * 19.0 + radius * 17.0);
                const double rings = 0.5 + 0.5 * std::cos(radius * 39.0);
                const double rim = std::clamp((1.02 - radius) / 0.17, 0.22, 1.0);
                const double light = rim * (0.62 + 0.24 * spokes + 0.14 * rings);
                color = tint(255, 110.0 + 60.0 * spokes, 42.0 + 29.0 * rings, light);
                glyph = light > 0.66 ? bright[index] : medium[index];
            } else {
                const double falloff = (0.60 + 0.40 * std::min(1.0, -above / 0.37)) *
                                       (0.75 - 0.43 * std::abs(x));
                color = tint(220, 198, 182, falloff);
                glyph = falloff > 0.36 ? medium[index] : fine[index];
            }
            const double glint = std::hypot(dx + 0.24, (dy + 0.31) * 0.85);
            if (above < -0.06 && glint < 0.23 * (1.0 - closeup)) {
                color = tint(255, 233, 190, (1.0 - glint * 1.6) * (1.0 - closeup));
                glyph = glint < 0.13 ? L'*' : L'+';
            }
            SetTextColor(dc, color);
            TextOutW(dc, column * width / columns, row * height / rows, &glyph, 1);
        }
    }
    BitBlt(destination, bounds.left, bounds.top, width, height, dc, 0, 0, SRCCOPY);
    SelectObject(dc, previousFont);
    SelectObject(dc, previousBitmap);
    DeleteObject(bitmap);
    DeleteDC(dc);
}
