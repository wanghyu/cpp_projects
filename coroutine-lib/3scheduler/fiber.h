//
// Created by wanghyu on 2025/11/26.
//

#ifndef CPP_PROJECTS_FIBER_H
#define CPP_PROJECTS_FIBER_H

#include <functional>
#include <ucontext.h>
#include <memory>
#include <atomic>
#include <assert.h>
#include <mutex>

class Fiber : public std::enable_shared_from_this<Fiber> {
public:
    enum State {
        READY,
        RUNNING,
        TERM
    };

private:
    //这个是创建主协程
    Fiber();

    static void MainFunc();
public:
    explicit Fiber(std::function<void()> cb, size_t stackSize = 0, bool runInScheduler = true);
    ~Fiber();

    void reset(std::function<void()> cb);
    void resume();
    void yield();

    static void SetThis(Fiber* f);
    static std::shared_ptr<Fiber> GetThis();
    void SetSchedulerFiber(Fiber* f);

    State getState() const { return m_state; }
private:
    uint64_t m_id = 0;
    uint32_t m_stackSize = 0;
    void* m_stack = nullptr;
    State m_state = READY;
    ucontext_t m_ctx;
    std::function<void()> m_cb;
    bool m_runInScheduler;

public:
    std::mutex m_mutex;
};

#endif //CPP_PROJECTS_FIBER_H
