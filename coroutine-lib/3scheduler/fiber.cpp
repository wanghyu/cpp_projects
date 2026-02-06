//
// Created by wanghyu on 2025/11/26.
//
#include "fiber.h"
#include <iostream>
#include <utility>

static bool debug = true;

//正在运行得协程
static thread_local Fiber* t_fiber = nullptr;
//主协程
static thread_local std::shared_ptr<Fiber> t_thread_fiber = nullptr;
//调度协程
static thread_local Fiber* t_scheduler_fiber = nullptr;

static std::atomic<uint64_t> s_fiber_id{0};
static std::atomic<uint64_t> s_fiber_count{0};


void Fiber::SetThis(Fiber *f) {
    t_fiber = f;
}

std::shared_ptr<Fiber> Fiber::GetThis() {
    if(t_fiber) {
        printf("Fiber::GetThis\n");
        return t_fiber->shared_from_this();
    }

    //还没创建普通协程时，当前协程一定就是主协程
    std::shared_ptr<Fiber> main_fiber(new Fiber());
    t_thread_fiber = main_fiber;
    t_scheduler_fiber = main_fiber.get();

    assert(t_fiber == main_fiber.get());
    return t_fiber->shared_from_this();
}

void Fiber::SetSchedulerFiber(Fiber *f) {
    t_scheduler_fiber = f;
}

Fiber::Fiber() {
    SetThis(this);
    m_state = RUNNING;
    if(getcontext(&m_ctx))
    {
        std::cerr << "Fiber() failed\n";
        pthread_exit(nullptr);
    }

    m_id = s_fiber_id++;
    s_fiber_count++;
    if(debug) std::cout << "Fiber(): main id = " << m_id << std::endl;
}

Fiber::Fiber(std::function<void()> cb, size_t stackSize, bool runInScheduler)
    : m_cb(std::move(cb)), m_runInScheduler(runInScheduler) {
    m_state = READY;
    m_stackSize = stackSize ? stackSize : 102400;
    m_stack = malloc(m_stackSize);

    if(getcontext(&m_ctx)) {
        std::cerr << "Fiber(func) failed\n";
        pthread_exit(nullptr);
    }

    m_ctx.uc_link = nullptr;
    m_ctx.uc_stack.ss_size = m_stackSize;
    m_ctx.uc_stack.ss_sp = m_stack;
    makecontext(&m_ctx, &Fiber::MainFunc, 0);

    m_id = s_fiber_id++;
    s_fiber_count++;
    if(debug) std::cout << "Fiber(func): child id = " << m_id << std::endl;
}

Fiber::~Fiber(){
    s_fiber_count--;
    if(m_stack) {
        free(m_stack);
    }
    if(debug) std::cout << "~Fiber(): id = " << m_id << std::endl;
}

void Fiber::reset(std::function<void()> cb) {
    m_state = READY;
    m_cb  = cb;
    if(getcontext(&m_ctx)) {
        std::cerr << "reset() failed\n";
        pthread_exit(NULL);
    }

    m_ctx.uc_link = nullptr;
    m_ctx.uc_stack.ss_size = m_stackSize;
    m_ctx.uc_stack.ss_sp = m_stack;
    makecontext(&m_ctx, &Fiber::MainFunc, 0);
}

void Fiber::resume() {
    m_state = RUNNING;

    if(m_runInScheduler) {
        SetThis(this);
        if(swapcontext(&(t_scheduler_fiber->m_ctx), &m_ctx)) {
            std::cerr << "resume() to t_scheduler_fiber failed\n";
            pthread_exit(NULL);
        }
    } else {
        SetThis(this);
        if(swapcontext(&(t_thread_fiber->m_ctx), &m_ctx)) {
            std::cerr << "resume() to t_thread_fiber failed\n";
            pthread_exit(NULL);
        }
    }
}

void Fiber::yield() {
    if(m_state != TERM) {
        m_state = READY;
    }

    if(m_runInScheduler) {
        SetThis(t_scheduler_fiber);
        if(swapcontext(&m_ctx, &(t_scheduler_fiber->m_ctx))) {
            std::cerr << "yield() to t_scheduler_fiber failed\n";
            pthread_exit(NULL);
        }
    } else {
        SetThis(t_thread_fiber.get());
        if(swapcontext(&m_ctx, &(t_thread_fiber->m_ctx))) {
            std::cerr << "yield() to t_thread_fiber failed\n";
            pthread_exit(NULL);
        }
    }
}

void Fiber::MainFunc() {
    std::shared_ptr<Fiber> curr = GetThis();
    assert(curr != nullptr);

    curr->m_cb();
    curr->m_cb = nullptr;
    curr->m_state = TERM;

    auto rawPtr = curr.get();
    curr.reset();
    rawPtr->yield();
}

