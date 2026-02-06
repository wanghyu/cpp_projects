//
// Created by wanghyu on 2025/9/1.
//

#include "cron_task.h"
#include "chrono"
#include "logger.h"

using namespace agora;

CronTask::CronTask(const std::string &n, const std::string &expr, std::function<void()> f)
    : name(n), expression(expr), func(f), running(std::make_shared<std::atomic<bool>>(true)){

}

CronTask::CronTask(agora::CronTask &&other) noexcept
    : name(std::move(other.name)) , expression(std::move(other.expression))
    , func(std::move(other.func)), worker(std::move(other.worker))
    , running(std::move(other.running)){

}

CronTask& CronTask::operator=(agora::CronTask &&other) noexcept {
    if(this != &other) {
        if(worker.joinable()) {
            *running = false;
            worker.join();
        }

        name = std::move(other.name);
        expression = std::move(other.expression);
        func = std::move(other.func);
        worker = std::move(other.worker);
        running = std::move(other.running);
    }
    return *this;
}

CronTask::~CronTask() {
    if(worker.joinable()) {
        *running = false;
        worker.join();
    }
}


CronScheduler::~CronScheduler() {
    tasks_.clear();
}

void CronScheduler::addTask(const std::string& name, const std::string& expr, std::function<void()> func
        , bool runImmediately) {
    CronTask task(name, expr, func);
    auto cron = cron::make_cron(expr);
    auto running = task.running;

    task.worker = std::thread([this, name, cron, func, running, runImmediately]() mutable {
        if(func && runImmediately) {
            func();
        }

        auto tp = std::chrono::system_clock::now();
        while(*running) {
            tp = cron::cron_next(cron, tp);
            auto delay = tp - std::chrono::system_clock::now();

            std::unique_lock<std::mutex> lk(mtx_);
            if (cv_.wait_for(lk, delay, [this] { return stopFlag_.load(); })) {
                break;
            }

//            if(delay > std::chrono::system_clock::duration::zero()) {
//                std::this_thread::sleep_for(delay);
//            }
            if(*running) func();
        }
    });

    tasks_.push_back(std::move(task));
}

void CronScheduler::addTask(const std::string &name, const std::string &expr, std::function<bool()> func
                            , bool runImmediately, bool executeOnce) {
    CronTask task(name, expr, func);
    auto cron = cron::make_cron(expr);
    auto running = task.running;

    task.worker = std::thread([this, name, cron, func, running, runImmediately, executeOnce]() mutable {
        if(func && runImmediately) {
            if(func() &&    executeOnce) {
                *running = false;
                return;
            }
        }

        auto tp = std::chrono::system_clock::now();
        while(*running) {
            tp = cron::cron_next(cron, tp);
            auto delay = tp - std::chrono::system_clock::now();

            std::unique_lock<std::mutex> lk(mtx_);
            if (cv_.wait_for(lk, delay, [this] { return stopFlag_.load(); })) {
                break;
            }

//            if(delay > std::chrono::system_clock::duration::zero()) {
//                std::this_thread::sleep_for(delay);
//            }
            if(*running) {
                if(func() && executeOnce) {
                    *running = false;
                    return;
                }
            }
        }
    });

    tasks_.push_back(std::move(task));
}

void CronScheduler::stopAll() {
    {
        std::lock_guard<std::mutex> lock(mtx_);
        stopFlag_ = true;
    }

    cv_.notify_all();
    tasks_.clear();
}


