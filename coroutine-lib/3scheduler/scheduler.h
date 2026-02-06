//
// Created by wanghyu on 2025/11/26.
//

#ifndef CPP_PROJECTS_SCHEDULER_H
#define CPP_PROJECTS_SCHEDULER_H

#include "fiber.h"
#include "thread.h"

#include <mutex>
#include <vector>

class Scheduler
{
public:
    Scheduler(size_t threads = 1, const std::string& name = "Scheduler");
    virtual ~Scheduler();

    const std::string& getName() const { return m_name; }

    static Scheduler* GetThis();
    void SetThis();

    void start();
    void stop();


protected:
    virtual void tickle();
    virtual void run();
    virtual void idle();

private:
    struct ScheduleTask {
        std::shared_ptr<Fiber> fiber;
        std::function<void()> cb;
        int thread;

        ScheduleTask() {
            fiber = nullptr;
            cb = nullptr;
            thread = -1;
        }

        ScheduleTask(std::shared_ptr<Fiber> f, int th) {
            fiber = f; thread = th;
        }

        ScheduleTask(std::shared_ptr<Fiber>* f, int th) {
            fiber.swap(*f); thread = th;
        }

        ScheduleTask(std::function<void()> f, int thr)
        {
            cb = f;
            thread = thr;
        }

        ScheduleTask(std::function<void()>* f, int thr)
        {
            cb.swap(*f);
            thread = thr;
        }

        void reset() {
            fiber = nullptr;
            cb = nullptr;
            thread = -1;
        }

    };
private:
    std::string m_name;
    //线程池
    std::vector<std::shared_ptr<Thread>> m_threads;
    //任务队列
    std::vector<ScheduleTask> m_tasks;
    //存储工作线程得id
    std::vector<int> m_threadIds;
    //需要额外创建得线程数
    size_t m_threadCount = 0;

    //记录主线程ID
    int m_rootThread = -1;
    //是否正在关闭
    bool m_stopping = false;




};

#endif //CPP_PROJECTS_SCHEDULER_H
