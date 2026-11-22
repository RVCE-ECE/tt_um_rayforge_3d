#pragma once

#include <array>
#include <cstdlib>

namespace raster {
constexpr int width = 800, height = 525, visible_width = 640, visible_height = 480;
constexpr int frame_samples = width * height;

constexpr int rgb(int red, int green, int blue) {
    return (red << 4) | (green << 2) | blue;
}

struct Scene {
    int family, view, radius_code;
    bool capsule, animate;
    int manual_angle;

    explicit Scene(unsigned command)
        : family((command >> 1) & 3),
          view(family == 3 ? 3 : (command >> 3) & 3),
          radius_code((command >> 3) & 15),
          capsule(family == 2 || (family == 3 && (command & 1))),
          animate(family != 3 && (command & 1)),
          manual_angle(family == 3 ? 0 : ((command >> 5) & 3) * 2) {}
};

// Integer coverage oracle. Distances are evaluated directly at the pixel,
// independent of the RTL accumulator, scan windows and seed bias.
struct Geometry {
    bool covered;
    int nx, ny, nz;
};

inline int folded_distance(int displacement) {
    return displacement < 0 ? -displacement - 1 : displacement;
}

inline Geometry geometry(const Scene& scene, int x, int y) {
    const int dx = x - 320, dy = y - 190;
    if (scene.family == 1) {
        const int slope = std::abs(dx) / 2;
        const bool hit = std::abs(dx) < 64 && dy >= -32 + slope && dy <= 96 - slope;
        if (dy + slope < 32) return {hit, 0, 6, -4};
        return dx < 0 ? Geometry{hit, -5, 1, -3} : Geometry{hit, 5, -1, -3};
    }

    const int half_segment = scene.family == 2 ? 75 : (scene.capsule ? 64 : 0);
    const int offset = std::abs(dx) > half_segment ? std::abs(dx) - half_segment : 0;
    const int squared = offset * offset + dy * dy;
    if (scene.family == 3) {
        return {squared <= 256 + 128 * scene.radius_code, 0, 0, 0};
    }

    const bool edge_on = scene.family == 2;
    const bool hit = edge_on ? squared <= 1225 : (squared >= 1600 && squared <= 12100);
    const int abs_x = folded_distance(dx), abs_y = folded_distance(dy);
    const bool x_major = edge_on ? abs_x >= 64 : abs_x / 32 >= abs_y / 32;
    const bool y_major = edge_on ? abs_y >= 16 : abs_y / 32 >= abs_x / 32;
    const bool deep = edge_on ? !x_major && !y_major : (squared >= 2916 && squared <= 9216);
    const bool inner = !edge_on && squared < 5625;
    const int major = deep ? 2 : 3;
    const int nx = ((dx < 0) != inner ? -1 : 1) * (x_major ? major : 1);
    const int ny = ((dy >= 0) != inner ? -1 : 1) * (y_major ? major : 1);
    return {hit, nx, ny, deep ? -7 : -2};
}

inline int material(const Geometry& object, int view, int angle) {
    if (view == 3) return rgb(3, 3, 0);
    if (view == 2) return rgb(0, static_cast<unsigned>(object.nz) & 3, 3);
    if (view == 1) return rgb((object.nx + 8) / 4, (object.ny + 8) / 4, (object.nz + 8) / 4);

    constexpr int light_x[] = {2, 1, 0, -1, -2, -1, 0, 1};
    constexpr int light_z[] = {0, 1, 2, 1, 0, -1, -2, -1};
    const int dot = object.nx * light_x[angle] + object.ny * 2 + object.nz * light_z[angle];
    if (dot > 14) return rgb(3, 3, 3);
    if (dot > 8)  return rgb(1, 3, 3);
    if (dot > 4)  return rgb(0, 2, 3);
    if (dot > 0)  return rgb(0, 2, 2);
    if (dot > -4) return rgb(1, 1, 3);
    if (dot > -8) return rgb(0, 1, 1);
    return rgb(1, 0, 1);
}

inline bool in_shadow(const Scene& scene, int angle, int x, int y) {
    constexpr int centers[] = {296, 304, 320, 336, 344, 336, 320, 304};
    const int dx = folded_distance(x - centers[angle]) / 8;
    const int dy = folded_distance(y - 320) / 8;
    const int group = scene.radius_code / 4;
    const bool profile = scene.family == 3;
    const bool cube = scene.family == 1;
    const int half_width = profile ? (scene.capsule ? 8 : 1) + group :
                          (scene.capsule ? 9 : (cube ? 4 : 6));
    const int half_depth = profile ? group : (scene.capsule ? 1 : 3);
    const bool inner_hole = scene.family == 0 && dx < 3 && dy < 2;
    const bool clipped_corner = (cube && dx >= 2 && dy >= 2) || (dy == 3 && dx >= 5);
    const bool far_edge = angle % 4 != 0 &&
        (angle < 4 ? y >= 324 + half_depth * 8 : y < 316 - half_depth * 8);
    return x >= 192 && x < 448 && y >= 256 && y < 384 && dx <= half_width &&
           dy <= half_depth && !inner_hole && !clipped_corner && !far_edge;
}

inline int background(const Scene& scene, int angle, int x, int y) {
    if (y < 64) return rgb(0, 0, 1);
    if (y < 128) return rgb(0, 0, 2);
    if (y < 254) return rgb(0, 1, 2);
    constexpr int row_end[] = {266, 282, 302, 326, 354, 386, 422, 462, 480};
    constexpr int pitch[] = {56, 56, 40, 40, 24, 24, 13, 9, 9};
    int row = 0;
    while (y >= row_end[row]) ++row;
    const auto phase = static_cast<unsigned>((x - 320) * pitch[row]) % 2048;
    const bool light_tile = (phase >= 1024) != (row % 2 == 0);
    if (in_shadow(scene, angle, x, y)) return light_tile ? rgb(1, 1, 2) : rgb(0, 0, 1);
    return light_tile ? rgb(2, 2, 3) : rgb(0, 1, 2);
}

inline int pin_byte(const Scene& scene, int angle, int x, int y) {
    int pins = (x < 656 || x >= 752 ? 0x80 : 0) | (y < 490 || y >= 492 ? 0x08 : 0);
    if (x >= visible_width || y >= visible_height) return pins;
    const auto object = geometry(scene, x, y);
    const int code = object.covered ? material(object, scene.view, angle) :
                                     background(scene, angle, x, y);
    // Tiny VGA PMOD pin order: HS, B0, G0, R0, VS, B1, G1, R1.
    constexpr std::array<int, 6> pin_for_color_bit{6, 2, 5, 1, 4, 0};
    for (unsigned bit = 0; bit < pin_for_color_bit.size(); ++bit)
        pins |= ((code >> bit) & 1) << pin_for_color_bit[bit];
    return pins;
}
}
