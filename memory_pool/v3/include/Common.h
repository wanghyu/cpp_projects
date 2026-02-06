//
// Created by wanghyu on 2025/11/13.
//

#ifndef CPP_PROJECTS_COMMON_H
#define CPP_PROJECTS_COMMON_H

#pragma once
#include <cstddef>
#include <atomic>
#include <array>

namespace mp3
{
constexpr size_t ALIGNMENT = 8;
constexpr size_t MAX_BYTES = 256 * 1024;
constexpr size_t FREE_LIST_SIZE = MAX_BYTES / ALIGNMENT;

class SizeClass {
public:
    static size_t roundUp(size_t bytes) {
        return (bytes + ALIGNMENT - 1) & ~(ALIGNMENT - 1);
    }

    static size_t getIndex(size_t bytes) {
        bytes = std::max(bytes, ALIGNMENT);
        return (bytes + ALIGNMENT - 1) / ALIGNMENT - 1;
    }
};

}

#endif //CPP_PROJECTS_COMMON_H
