//
// Created by wanghyu on 2025/11/12.
//

#ifndef CPP_PROJECTS_THREADCACHE_H
#define CPP_PROJECTS_THREADCACHE_H

#include "Common.h"

namespace mp3
{

class ThreadCache
{
public:
    static ThreadCache* getInstance() {
        static thread_local ThreadCache instance;
        return &instance;
    }

    void* allocate(size_t size);
    void deallocate(void* ptr, size_t size);

private:
    ThreadCache() = default;
    void* fetchFromCentralCache(size_t index);
    void returnToCentralCache(void* start, size_t size);

    bool shouldReturnToCentralCache(size_t index);

    // 计算批量获取内存块的数量
    size_t getBatchNum(size_t size);

private:
    std::array<void*, FREE_LIST_SIZE> freeList_;
    std::array<size_t, FREE_LIST_SIZE> freeListSize_;
};

}

#endif //CPP_PROJECTS_THREADCACHE_H
