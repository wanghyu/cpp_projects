//
// Created by wanghyu on 2025/11/13.
//

#include "../include/CentralCache.h"
#include "../include/PageCache.h"
#include <thread>

namespace mp3 {

// 每次从PageCache获取span大小（以页为单位）
static const size_t SPAN_PAGES = 8;

void* CentralCache::fetchRange(size_t index, size_t& batchNum) {
    if(index >= FREE_LIST_SIZE || batchNum == 0) return nullptr;

    while(locks_[index].test_and_set(std::memory_order_acquire)) {
        std::this_thread::yield();
    }

    void* result = nullptr;
    try {
        result = centralFreeList_[index].load(std::memory_order_relaxed);
        if(!result) {
            size_t size = SizeClass::roundUp((index + 1) * ALIGNMENT);
            size_t actualPages = 0;
            result = fetchFromPageCache(size, actualPages);

            if(!result) {
                locks_[index].clear(std::memory_order_release);
                return nullptr;
            }

            char* start = static_cast<char*>(result);
            size_t totalBytes = actualPages * PageCache::PAGE_SIZE;
            size_t totalBlocks = totalBytes / size;
            size_t allocBlocks = std::min(batchNum, totalBlocks);
            if(allocBlocks > 1) {
                for (size_t i = 1; i < allocBlocks; ++i) {
                    void *current = start + (i - 1) * size;
                    void *next = start + i * size;
                    *reinterpret_cast<void **>(current) = next;
                }
                *reinterpret_cast<void **>(start + (allocBlocks - 1) * size) = nullptr;
            } else if(allocBlocks == 1) {
                *reinterpret_cast<void**>(start) = nullptr;
            }

            if(totalBlocks > allocBlocks) {
                void* remainStart = start + allocBlocks * size;
                for(size_t i = allocBlocks + 1; i < totalBlocks; ++i) {
                    void* current = start + (i - 1) * size;
                    void* next = start + i * size;
                    *reinterpret_cast<void**>(current) = next;
                }
                *reinterpret_cast<void**>(start + (totalBlocks - 1) * size) = nullptr;

                centralFreeList_[index].store(remainStart, std::memory_order_release);
            }
        } else {
            void* current = result;
            void* prev = nullptr;
            size_t count = 0;

            while(current && count < batchNum) {
                prev = current;
                current = *reinterpret_cast<void**>(current);
                count++;
            }

            batchNum = count;
            if(prev) {
                *reinterpret_cast<void**>(prev) = nullptr;
            }

            centralFreeList_[index].store(current, std::memory_order_release);
        }
    }
    catch (...) {
        locks_[index].clear(std::memory_order_release);
        throw;
    }
    locks_[index].clear(std::memory_order_release);
    return result;
}

void CentralCache::returnRange(void* start, size_t numBlocks, size_t index) {
    if(!start || index >= FREE_LIST_SIZE)
        return;

    while(locks_[index].test_and_set(std::memory_order_acquire)) {
        std::this_thread::yield();
    }

    try {
        void* end = start;
        size_t count = 1;
        while(*reinterpret_cast<void**>(end) != nullptr && count < numBlocks) {
            end = *reinterpret_cast<void**>(end);
            count++;
        }

        void* current = centralFreeList_[index].load(std::memory_order_relaxed);
        *reinterpret_cast<void**>(end) = current;
        centralFreeList_[index].store(current, std::memory_order_release);
    }
    catch(...) {
        locks_[index].clear(std::memory_order_release);
        throw ;
    }
    locks_[index].clear(std::memory_order_release);
}

void* CentralCache::fetchFromPageCache(size_t size, size_t& actualPages) {
    //1根据大小决定分配策略
    size_t numPages = (size + PageCache::PAGE_SIZE - 1) / PageCache::PAGE_SIZE;

    if (size <= SPAN_PAGES * PageCache::PAGE_SIZE) {
        //小于等于32kb 直接用8页
        actualPages = SPAN_PAGES;
        return PageCache::getInstance().allocateSpan(SPAN_PAGES);
    } else {
        actualPages = numPages;
        return PageCache::getInstance().allocateSpan(numPages);
    }
}

}