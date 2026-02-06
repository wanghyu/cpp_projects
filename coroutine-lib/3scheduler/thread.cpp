//
// Created by wanghyu on 2025/11/26.
//

#include "thread.h"
#include <sys/syscall.h>
#include <unistd.h>
#include <iostream>


static thread_local Thread* t_thread = nullptr;
static thread_local std::string t_thread_name = "UNKNOWN";

pid_t Thread::GetThreadId() {
    return syscall(SYS_gettid);
}

Thread* Thread::GetThis() {
    return t_thread;
}

Thread::Thread(std::function<void()> func, const std::string &name)
    : m_func(func), m_name(name){

    int rt = pthread_create(&m_thread, nullptr, &Thread::run, this);
    if(rt) {
        std::cerr << "pthread_create fail" << std::endl;
        throw std::logic_error("pthread_create error");
    }
    m_semaphore.wait();
}

Thread::~Thread() {
    if(m_thread) {
        pthread_detach(m_thread);
        m_thread = 0;
    }
}

void* Thread::run(void* arg) {
    Thread* thread = (Thread*)arg;
    t_thread = thread;
    t_thread_name = thread->m_name;
    thread->m_id = GetThreadId();

    pthread_setname_np(pthread_self(), thread->m_name.c_str());

    std::function<void()> cb;
    cb.swap(thread->m_func);

    thread->m_semaphore.signal();
    cb();
    return 0;
}

void Thread::join() {
    if(m_thread) {
        int rt = pthread_join(m_thread, nullptr);
        if(rt) {
            std::cerr << "pthread join fail, rt = " << rt << ", name=" << m_name << std::endl;
            throw std::logic_error("pthread join error");
        }
        m_thread = 0;
    }
}
