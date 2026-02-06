// MemoryPool.cpp —— 替换你的实现
#include "../include/MemoryPool.h"
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <cassert>

namespace mp1
{

    MemoryPool::MemoryPool(size_t BlockSize)
            : BlockSize_(static_cast<int>(BlockSize)),
              SlotSize_(0),
              firstBlock_(nullptr),
              curSlotBytes_(nullptr),
              freeList_(nullptr),
              lastSlotBytes_(nullptr)
    {}

// 新：使用 char* 保存当前与末尾位置，避免指针算术问题
    MemoryPool::~MemoryPool()
    {
        // 释放所有 block
        Slot* cur = firstBlock_;
        while (cur)
        {
            Slot* next = cur->next.load(std::memory_order_relaxed);
            operator delete(reinterpret_cast<void*>(cur));
            cur = next;
        }
    }

    void MemoryPool::init(size_t size)
    {
        assert(size > 0);
        SlotSize_ = static_cast<int>(size);
        if (SlotSize_ < static_cast<int>(sizeof(Slot))) {
            // 确保 slot 大小至少能容纳 Slot（atomic<Slot*>）
            SlotSize_ = static_cast<int>(sizeof(Slot));
        }
        firstBlock_ = nullptr;
        curSlotBytes_ = nullptr;
        freeList_.store(nullptr, std::memory_order_relaxed);
        lastSlotBytes_ = nullptr;
    }

    void* MemoryPool::allocate()
    {
        // 1) 尝试从 freeList 获取
        Slot* slot = popFreeList();
        if (slot != nullptr) return slot;

        // 2) 否则从当前 block 分配
        Slot* temp = nullptr;
        {
            std::lock_guard<std::mutex> lock(mutexForBlock_);
            if (curSlotBytes_ >= lastSlotBytes_) // 没有足够的空间
            {
                allocateNewBlock();
            }

            // 分配当前 slot（返回字节指针转 Slot*）
            temp = reinterpret_cast<Slot*>(curSlotBytes_);
            curSlotBytes_ += SlotSize_;
        }

        return temp;
    }

    void MemoryPool::deallocate(void* ptr)
    {
        if (!ptr) return;
        Slot* slot = reinterpret_cast<Slot*>(ptr);
        pushFreeList(slot);
    }

    size_t MemoryPool::padPointer(char* p, size_t align)
    {
        uintptr_t addr = reinterpret_cast<uintptr_t>(p);
        size_t rem = addr % align;
        return rem == 0 ? 0 : (align - rem);
    }

    void MemoryPool::allocateNewBlock()
    {
        // allocate a raw block
        void* newBlock = operator new(static_cast<size_t>(BlockSize_));

        // store link to previous block in block head
        // the block head is a Slot where the `next` atomic stores previous firstBlock_
        Slot* blockHead = reinterpret_cast<Slot*>(newBlock);
        blockHead->next.store(firstBlock_, std::memory_order_relaxed);
        firstBlock_ = blockHead;

        // body starts right after a Slot-sized header
        char* body = reinterpret_cast<char*>(newBlock) + sizeof(Slot);

        // alignment padding
        size_t padding = padPointer(body, static_cast<size_t>(SlotSize_));
        curSlotBytes_ = body + padding;

        // lastSlotBytes_ points to the first byte beyond the last slot start allowed.
        // last start address = newBlock + BlockSize_ - SlotSize_
        lastSlotBytes_ = reinterpret_cast<char*>(newBlock) + BlockSize_ - SlotSize_;

        // sanity checks (debug)
        assert(curSlotBytes_ <= lastSlotBytes_ + SlotSize_); // allow equal when no slot available
    }

    bool MemoryPool::pushFreeList(Slot* slot)
    {
        // classic lock-free push: new->next = oldHead; CAS(oldHead, new)
        Slot* oldHead = nullptr;
        while (true)
        {
            oldHead = freeList_.load(std::memory_order_acquire);
            slot->next.store(oldHead, std::memory_order_relaxed);
            if (freeList_.compare_exchange_weak(oldHead, slot,
                                                std::memory_order_release,
                                                std::memory_order_acquire))
            {
                return true;
            }
            // CAS failed -> oldHead updated, retry
        }
    }

    Slot* MemoryPool::popFreeList()
    {
        Slot* oldHead = nullptr;
        while (true)
        {
            oldHead = freeList_.load(std::memory_order_acquire);
            if (oldHead == nullptr)
                return nullptr;

            Slot* newHead = oldHead->next.load(std::memory_order_relaxed);

            // try to replace head
            if (freeList_.compare_exchange_weak(oldHead, newHead,
                                                std::memory_order_acquire,
                                                std::memory_order_relaxed))
            {
                return oldHead;
            }
            // otherwise retry
        }
    }

// HashBucket methods unchanged (ensure getMemoryPool static array still used)
    void HashBucket::initMemoryPool()
    {
        for (int i = 0; i < MEMORY_POOL_NUM; ++i)
        {
            getMemoryPool(i).init((i + 1) * SLOT_BASE_SIZE);
        }
    }

    MemoryPool& HashBucket::getMemoryPool(int index)
    {
        static MemoryPool memoryPool[MEMORY_POOL_NUM];
        return memoryPool[index];
    }

} // namespace mp1
