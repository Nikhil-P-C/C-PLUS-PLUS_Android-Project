//
// Created by LENOVO on 02-01-2027.
//
#pragma once
// C++ port of spine() and neck() from the Brontos source art script (brontos.py): the neck is painted
// fresh each frame between its fixed root and the head's joint, so it is never stretched or bent from a sprite.
// All coordinates are art pixels in the script's 800x368 scene (floor at y = 330).
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace BrontosNeck {
    constexpr float FLOOR = 330.0f;
    inline float pitX(int head) { return 305.0f + 95.0f * (float)head; }

    struct Image {
        int x = 0, y = 0, w = 0, h = 0;          // where the pixels sit in the scene
        std::vector<uint32_t> pixels;            // 0xAARRGGBB, 0 = transparent
    };

    // head 0..2, (px, py) = head joint, ms = animation clock, low 0..1 = how close the head is to the floor,
    // slump 0..1 = death collapse
    void paint(int head, float px, float py, float ms, float low, float slump, Image& out);
}
