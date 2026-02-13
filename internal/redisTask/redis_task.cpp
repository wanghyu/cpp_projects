//
// Created by wanghyu on 2026/2/10.
//

#include "redis_task.h"
#include "logger.h"

using namespace agora;

RedisTask::RedisTask(RedisClient& redis, AsyncExecutor& executor) :
    redis_(redis), executor_(executor){
}

void RedisTask::Push(RedisTask::Task &&task) {
    executor_.Post([this, task]() {
        process_task(std::move(task));
    });
}

void RedisTask::process_task(const Task& task) {
    switch (task.type) {
        case Task::TypeKline:
            process_kline_task(task);
            break;
        case Task::TypeKlineTmp:
            process_kline_task(task);
            break;
        case Task::TypeBondInfo:
        case Task::TypeETFInfo:
            process_hash_task(task);
            break;
        default:
            SYSLOG("[RedisTask] unknown task type");
            break;
    }
}

void RedisTask::process_kline_task(const Task& task) {
    std::string key_prefix = KlineTools::get_kline_tags(task.klineType);
    //ex_symbol -> (field, value)
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> key_items;

    for(const auto& data : task.klineData) {
        std::string ex_symbol = std::to_string(data->market) + "@" + data->symbol;

        auto& fields = key_items[ex_symbol];

        std::string field;
        if(task.klineType == EKlineType::KLINE_1min ||
            task.klineType == EKlineType::KLINE_5min ||
            task.klineType == EKlineType::KLINE_15min ||
            task.klineType == EKlineType::KLINE_30min ||
            task.klineType == EKlineType::KLINE_60min) {
            field = std::to_string(data->kline_time);
        } else {
            field = ex_symbol;
        }

        fields.emplace(field, KlineTools::serialize(data));
    }

    std::vector<RedisClient::PipelineReply> replies;
    auto st = redis_.Pipeline([&](sw::redis::Pipeline& pipe) {
        for(const auto& item : key_items) {
            std::string key = (task.klineType == EKlineType::KLINE_1min ||
                     task.klineType == EKlineType::KLINE_5min ||
                     task.klineType == EKlineType::KLINE_15min ||
                     task.klineType == EKlineType::KLINE_30min ||
                     task.klineType == EKlineType::KLINE_60min)
                             ? key_prefix + "@" + item.first
                             : key_prefix;

            pipe.hmset(key, item.second.begin(), item.second.end());
        }
    }, replies);

    if(!st.ok()) {
        SYSLOG("[RedisTask] pipeline kline isTmp failed:%s", st.msg.c_str());
    }

    for(size_t i = 0; i <replies.size(); ++i) {
        if(!replies[i].ok) {
            SYSLOG("[RedisTask] hmset failed idx=%zu err=%s",
                   i, replies[i].msg.c_str());
        }
    }
}

void RedisTask::process_kline_tmp_task(const Task& task) {
    std::string key_prefix = "kline@tmp@";
    switch (task.klineType) {
        case EKlineType::KLINE_week: key_prefix += "week"; break;
        case EKlineType::KLINE_month: key_prefix += "month"; break;
        case EKlineType::KLINE_year: key_prefix += "year"; break;
        default:
            SYSLOG("[RedisTask] invalid tmp kline type");
            return;
    }

    //ex_symbol -> (field, value)
    std::unordered_map<std::string, std::unordered_map<std::string, std::string>> key_items;

    for(const auto& data : task.klineData) {
        std::string ex_symbol = std::to_string(data->market) + "@" + data->symbol;
        auto& fields = key_items[ex_symbol];
        fields.emplace(ex_symbol, KlineTools::serialize(data));
    }

    std::vector<RedisClient::PipelineReply> replies;
    auto st = redis_.Pipeline([&](sw::redis::Pipeline& pipe) {
        for(const auto& item : key_items) {
            std::string key = key_prefix;
            pipe.hmset(key, item.second.begin(), item.second.end());

        }
    }, replies);

    if(!st.ok()) {
        SYSLOG("[RedisTask] pipeline kline isTmp failed:%s", st.msg.c_str());
    }
}

void RedisTask::process_hash_task(const Task &task) {
    std::string key;
    if(task.type == Task::TypeETFInfo) {
        key = "AGORA_ETF_INFO";
    } else {
        key = "AGORA_BOND_INFO";
    }

    std::vector<RedisClient::PipelineReply> replies;
    auto st = redis_.Pipeline([&](sw::redis::Pipeline& pipe) {
        pipe.hmset(key, task.kvItems.begin(), task.kvItems.end());
    }, replies);

    if(!st.ok()) {
        SYSLOG("[RedisTask] pipeline hask task failed:%s", st.msg.c_str());
    }
}