//
// Created by wanghyu on 2025/11/26.
//

#ifndef CPP_PROJECTS_THREAD_H
#define CPP_PROJECTS_THREAD_H

#include <mutex>
#include <condition_variable>
#include <functional>
#include <string>

class Semaphore {
private:
    std::mutex mtx;
    std::condition_variable cv;
    int count;

public:
    explicit Semaphore(int count = 0): count(count) {}
    //P
    void wait() {
        std::unique_lock<std::mutex> lock(mtx);
        while(count == 0) {
            cv.wait(lock);
        }
        --count;
    }
    //V
    void signal() {
        std::unique_lock<std::mutex> lock(mtx);
        count++;
        cv.notify_one();
    }
};

class Thread {
public:
    Thread(std::function<void()> func, const std::string& name);
    ~Thread();

    pid_t getId() const { return m_id; }
    const std::string& getName() const  {return m_name;}

    void join();

    static pid_t GetThreadId();
    static Thread* GetThis();

    static const std::string& GetName();
    static void SetName(const std::string& name);

private:
    static void* run(void* arg);
private:
    pid_t m_id = -1;
    pthread_t m_thread = 0;

    std::function<void()> m_func;
    std::string m_name;

    Semaphore m_semaphore;
};

#endif //CPP_PROJECTS_THREAD_H
