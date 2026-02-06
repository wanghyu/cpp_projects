//
// Created by wanghyu on 2025/6/10.
//

#ifndef AGORA_REDISTASK_H
#define AGORA_REDISTASK_H

#include "kline_struct.h"
#include <vector>
#include <thread>
#include <deque>
#include <atomic>
#include <util.h>
#include "redisConn.h"

#define REDIS_THREAD_NUM  1

namespace agora {
class RedisTask {
public:

    struct Task {
        enum TaskType {
            TypeKline = 0,      //k线信息
            TypeETFInfo = 1,    //ETF信息
            TypeBondInfo = 2,   //债券信息
        };

        TaskType TaskType = TypeKline;
        //非平凡类型不适用union
        bool isTmpType = false;
        EKlineType type;
        std::vector<std::shared_ptr<SqlKlineField>> vec;

        //ETF信息/债券信息
        std::vector<std::pair<std::string, std::string>> etfItems;
    };
public:
    ~RedisTask() {
        run_ = false;
        delete redis_;
        for(int i = 0; i < REDIS_THREAD_NUM; ++i) {
            if(thread_[i].joinable()) {
                thread_[i].join();
            }
        }
    }
    void Init(const RedisConn::RedisConfig& cfg);

    void Push(Task&& task) {
        lock_.lock();
        tasks_.emplace_back(std::move(task));
        lock_.unlock();
    }

    void Start();
    void Stop();
private:
    void process_task(const Task& task);

    void process_kline_task(const Task& task);
    void process_etf_task(const Task& task);
private:
    std::thread thread_[REDIS_THREAD_NUM];
    std::deque<Task> tasks_;
    SpinLock lock_;  //guard task_
    std::atomic_bool run_;
    RedisConn* redis_;
};

}

#endif //AGORA_REDISTASK_H
