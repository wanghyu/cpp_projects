//
// Created by wanghyu on 2025/11/13.
//

#ifndef CPP_PROJECTS_PAGECACHE_H
#define CPP_PROJECTS_PAGECACHE_H

#include "Common.h"
#include <map>
#include <mutex>

namespace mp3
{

class PageCache
{
public:
    static const size_t PAGE_SIZE = 4096;

    static PageCache& getInstance()
    {
        static PageCache instance;
        return instance;
    }

    //分配指定页数的span
    void* allocateSpan(size_t numPages);
    void deallocateSpan(void* ptr, size_t numPages);

private:
    PageCache() = default;
    void* systemAlloc(size_t numPage);

private:
    struct Span
    {
        void* pageAddr;
        size_t numPages;
        Span* next;
    };

    std::map<size_t, Span*> freeSpans_;
    std::map<void*, Span*> spanMap_;
    std::mutex mutex_;

};

}


#endif //CPP_PROJECTS_PAGECACHE_H
