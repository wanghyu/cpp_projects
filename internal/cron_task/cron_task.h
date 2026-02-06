//
// Created by wanghyu on 2025/9/1.
//

#ifndef AGORA_CRON_TASK_H
#define AGORA_CRON_TASK_H

#include "croncpp.h"
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>


namespace agora {

class CronTask {
public:
    CronTask(const std::string& n, const std::string& expr, std::function<void()> f);

    CronTask(const CronTask&) = delete;
    CronTask operator=(const CronTask&) = delete;

    CronTask(CronTask&& other) noexcept;
    CronTask& operator=(CronTask&& other) noexcept;

    ~CronTask();


    std::string name;
    std::string expression;
    std::function<void()> func;
    std::thread worker;
    std::shared_ptr<std::atomic<bool>> running;
};

class CronScheduler {
public:
    /*
     * executeOnce = true, 保证func执行一次且成功后才会结束任务
     */
    void addTask(const std::string& name, const std::string& expr, std::function<bool()> func,
                 bool runImmediately = false, bool executeOnce = false);

    void addTask(const std::string& name, const std::string& expr, std::function<void()> func
                 , bool runImmediately = false);

    void stopAll();

    CronScheduler() : stopFlag_(false) {}
    ~CronScheduler();
private:
    std::vector<CronTask> tasks_;

    std::condition_variable cv_;
    std::mutex mtx_;
    std::atomic<bool> stopFlag_;
};


}

#endif //AGORA_CRON_TASK_H
