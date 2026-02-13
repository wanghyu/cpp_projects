//
// Created by wanghyu on 2026/2/10.
//

#ifndef AGORA_REDIS_TASKL_H
#define AGORA_REDIS_TASKL_H

#include "redis_client.h"
#include "async_executor.h"

struct SqlKlineField {
    EKlineType type;
    char tags[32];
    int32_t market;
    char symbol[16];
    int32_t trading_day;
    int32_t kline_time;
    char open[16];
    char high[16];
    char low[16];
    char close[16];
    char volume[16];
    char turn_over[16];

namespace agora {

class RedisTask {
public:
    struct Task {
        enum TaskType {
            TypeKline = 1,
            TypeKlineTmp = 2,
            TypeETFInfo = 3,
            TypeBondInfo = 4
        };

        TaskType type;
        //kline
        EKlineType klineType;
        std::vector<std::shared_ptr<SqlKlineField>> klineData;

        std::vector<std::pair<std::string, std::string>> kvItems;

        Task(TaskType type) : type(type) {}
    };

public:
    RedisTask(RedisClient& redis, AsyncExecutor& executor);
    ~RedisTask() {
    }

    bool Start();
    void Stop();

    void Push(Task&& task);

    RedisStatus ExecuteSync(Task&& task);

private:
    void process_task(const Task& task);

    void process_kline_task(const Task& task);
    void process_kline_tmp_task(const Task& task);
    void process_hash_task(const Task& task);


private:
    RedisClient& redis_;
    AsyncExecutor& executor_;
};


}

#endif //AGORA_REDIS_TASKL_H
