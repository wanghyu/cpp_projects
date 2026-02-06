//
// Created by wanghyu on 2025/11/26.
//

#include "scheduler.h"
#include <iostream>
#include <memory>
#include <csignal>

static bool debug = true;

static thread_local Scheduler* t_scheduler = nullptr;

Scheduler* Scheduler::GetThis() {
    return t_scheduler;
}

void Scheduler::SetThis() {
    t_scheduler = this;
}

Scheduler::Scheduler(size_t threads, const std::string &name)
    : m_name(name) {
    assert(threads > 0 && Scheduler::GetThis() == nullptr);

    SetThis();
    Thread::SetName(m_name);

    m_threadCount = threads;
    if(debug) std::cout << "Scheduler::Scheduler() success\n";
}

Scheduler::~Scheduler() {
    if(GetThis() == this) {
        t_scheduler = nullptr;
    }
    if(debug) std::cout << "Scheduler::~Scheduler() success\n";
}
void Scheduler::start() {
    if(m_stopping) {
        std::cerr << "Scheduler is stopped" << std::endl;
        return;
    }

    assert(m_threads.empty());
    m_threads.resize(m_threadCount);
    for(size_t i = 0; i < m_threadCount; ++i) {
        m_threads[i] = std::make_shared<Thread>(std::bind(&Scheduler::run, this), m_name + "_" + std::to_string(i));
        m_threadIds.push_back(m_threads[i]->getId());
    }
    if(debug) std::cout << "Scheduler::start() success\n";
}

void Scheduler::run() {
    int thread_id = Thread::GetThreadId();
    if(debug) std::cout << "Scheduler::run starts in thread:" << thread_id << std::endl;

    SetThis();

    Fiber::GetThis();

    std::shared_ptr<Fiber> idle_fiber = std::make_shared<Fiber>(std::bind(&Scheduler::idle, this));
    ScheduleTask task;

    while(true) {
        task.reset();
        bool tickle_me = false;

        {
            auto it = m_tasks.begin();
            while(it != m_tasks.end()) {
                if(it->thread != -1 && it->thread != thread_id) {
                    ++it;
                    tickle_me = true;
                    continue;
                }

                assert(it->fiber || it->cb);
                task = *it;
                m_tasks.erase(it);
                break;
            }
            //如果队列还有未取出的任务或者某些任务被指定到其他线程，则可能需要 tickle() 激活其他线程
            tickle_me = tickle_me || (it != m_tasks.end());
        }

        if(tickle_me) {
            tickle();
        }

        //执行任务
        if(task.fiber) {
            {
                std::lock_guard<std::mutex> lock(task.fiber->m_mutex);
                if(task.fiber->getState() != Fiber::TERM) {
                    task.fiber->resume();
                }
            }
            task.reset();
        }
        else if(task.cb) {
            std::shared_ptr<Fiber> cb_fiber = std::make_shared<Fiber>(task.cb);
            {
                std::lock_guard<std::mutex> lock(cb_fiber->m_mutex);
                cb_fiber->resume();
            }
            task.reset();
        }
        //无任务
        else {
            if(idle_fiber->getState() == Fiber::TERM) {
                if(debug) std::cout << "Scheduler::run ends in thread:" << thread_id << std::endl;
                break;
            }
            idle_fiber->resume();
        }

    }
}

void Scheduler::stop() {
    if(debug) std::cout <<"Scheduler::stop starts in thread:" << Thread::GetThreadId() << std::endl;

    if(m_stopping) {
        return;
    }

    m_stopping = true;

    assert(GetThis() != this);

}

void Scheduler::tickle() {

}

void Scheduler::idle() {
    while(!m_stopping) {
        if(debug) std::cout << "Scheduler::idle(), sleeping in thread:" << Thread::GetThreadId() << std::endl;
        sleep(1);
        Fiber::GetThis()->yield();
    }
}

