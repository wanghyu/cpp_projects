//
// Created by wanghyu on 2025/11/25.
//

#ifndef CPP_PROJECTS_MEMORYPOOL_H
#define CPP_PROJECTS_MEMORYPOOL_H

#include "ThreadCache.h"

namespace mp3
{

class MemoryPool
{
public:
    static void* allocate(size_t size)
    {
        return ThreadCache::getInstance()->allocate(size);
    }

    static void deallocate(void* ptr, size_t size)
    {
        return ThreadCache::getInstance()->deallocate(ptr, size);
    }
};

}


#endif //CPP_PROJECTS_MEMORYPOOL_H
