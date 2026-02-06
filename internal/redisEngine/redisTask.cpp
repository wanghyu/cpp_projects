//
// Created by wanghyu on 2025/6/20.
//

#include "redisTask.h"

using namespace agora;

void RedisTask::Init(const RedisConn::RedisConfig& cfg) {
    redis_ = new RedisConn;
    if(!redis_->Init(cfg)) {
        SYSLOG("[RedisTask] redis init error");
        exit(-1);
    }
    SYSLOG("[RedisTask] redis init success");
}

void RedisTask::Start() {
    run_ = true;
    for(int i = 0; i < REDIS_THREAD_NUM; ++i) {
        thread_[i] = std::thread([this] {
            while (run_) {
                lock_.lock();
                if (tasks_.size() > 2000) {
                    SYSLOG("[RedisTask] size:%zu", tasks_.size());
                }
                if (tasks_.empty()) {
                    lock_.unlock();
                    std::this_thread::yield();
                    continue;
                }
                Task task(std::move(tasks_.front()));
                tasks_.pop_front();
                lock_.unlock();
                process_task(task);
            }
        });
    }
}

void RedisTask::Stop() {
    run_ = false;
    for(int i = 0; i < REDIS_THREAD_NUM; ++i) {
        thread_[i].join();
    }
}

void RedisTask::process_task(const Task& task) {
    switch(task.TaskType) {
        case Task::TypeKline:
        {
            process_kline_task(task);
            break;
        }
        case Task::TypeETFInfo:
        case Task::TypeBondInfo:
        {
            process_etf_task(task);
            break;
        }
        default:
        {
            SYSLOG("[RedisTask] process_task type err");
        }
    }
}

void RedisTask::process_kline_task(const agora::RedisTask::Task &task) {
    if(!task.isTmpType) {
        std::string key_prefix = KlineTools::get_kline_tags(task.type);
        switch (task.type) {
            case EKlineType::KLINE_1min:
            case EKlineType::KLINE_5min:
            case EKlineType::KLINE_15min:
            case EKlineType::KLINE_30min:
            case EKlineType::KLINE_60min: {
                std::map<std::string, std::unordered_map<int, std::string>> key_items;
                for (const auto &data: task.vec) {
                    std::string ex_symbol = std::to_string(data->market) + "@" + data->symbol;
                    auto &items = key_items[ex_symbol];
                    auto str = KlineTools::serialize(data);
                    items.emplace(data->kline_time, str);
                }

                try {
                    auto pipe = redis_->redis()->pipeline();
                    for (const auto &item: key_items) {
                        auto key = key_prefix + "@" + item.first;
                        //redis_->hmset(key, item.second);
                        pipe.hmset(key, item.second.begin(), item.second.end());
                    }

                    pipe.exec();
                    //SYSLOG("[RedisTask] redis exec %d, %d", reply.size(), reply.template get<bool>(0));
                } catch (std::exception &e) {
                    SYSLOG("[RedisTask] redis exception, error:%s", e.what());
                }
                break;
            }
            case EKlineType::KLINE_day:
            case EKlineType::KLINE_week:
            case EKlineType::KLINE_month:
            case EKlineType::KLINE_year: {
                //ex-symbol -> map[ex-symbol, data]
                std::map<std::string, std::unordered_map<std::string, std::string>> key_items;
                for (const auto &data: task.vec) {
                    std::string ex_symbol = std::to_string(data->market) + "@" + data->symbol;
                    auto &items = key_items[ex_symbol];
                    auto serializeStr = KlineTools::serialize(data);
                    items.emplace(ex_symbol, serializeStr);
                }

                auto pipe = redis_->redis()->pipeline();
                for (const auto &item: key_items) {
                    //redis_->hmset(key_prefix, item.second);
                    pipe.hmset(key_prefix, item.second.begin(), item.second.end());
                }
                pipe.exec();
                break;
            }
            default: {
                SYSLOG("[RedisTask] process task type unknown");
                break;
            }
        }
    } else {
        std::string key_prefix = std::string("kline@tmp@");
        switch (task.type) {
            case EKlineType::KLINE_week:
            case EKlineType::KLINE_month:
            case EKlineType::KLINE_year:
            {
                if(task.type == EKlineType::KLINE_week) key_prefix += "week";
                else if(task.type == EKlineType::KLINE_month) key_prefix += "month";
                else if(task.type == EKlineType::KLINE_year) key_prefix += "year";

                //ex-symbol -> map[ex-symbol, data]
                std::map<std::string, std::unordered_map<std::string, std::string>> key_items;
                for(const auto& data : task.vec) {
                    std::string ex_symbol = std::to_string(data->market) + "@" + data->symbol;
                    auto& items = key_items[ex_symbol];
                    auto serializeStr = KlineTools::serialize(data);
                    items.emplace(ex_symbol, serializeStr);
                }

                auto pipe = redis_->redis()->pipeline();
                for(const auto& item : key_items) {
                    //redis_->hmset(key_prefix, item.second);
                    pipe.hmset(key_prefix, item.second.begin(), item.second.end());
                }
                pipe.exec();
                break;
            }
            default:
            {
                SYSLOG("[RedisTask] process task type unknown");
                break;
            }
        }
    }
}

void RedisTask::process_etf_task(const agora::RedisTask::Task &task) {
    std::string key;
    if(task.TaskType == Task::TypeETFInfo) {
        key = "AGORA_ETF_INFO";
    } else if(task.TaskType == Task::TypeBondInfo) {
        key = "AGORA_BOND_INFO";
    }

    auto pipe = redis_->redis()->pipeline();
    pipe.hmset(key, task.etfItems.begin(), task.etfItems.end());
    auto reply = pipe.exec();

}