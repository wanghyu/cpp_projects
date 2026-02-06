//
// Created by wanghyu on 2025/12/26.
//

#ifndef AGORA_MQ_ITEM_H
#define AGORA_MQ_ITEM_H

#include <string>
#include "mpsc_queue_opti.h"

namespace agora {

struct MQConfig {
    std::string NameSrv;
    std::string Group;
};

#define TEST_KLINE

struct MQItem {
    uint64_t shard_key;
    std::string tags;
    int32_t market;
    std::string symbol;
#ifdef TEST_KLINE
    int32_t kline_time;
#endif
    std::string body;
};

struct ShardWorker {
    MPSCQueue<MQItem> queue;
    std::thread worker;

    // 默认构造函数
    ShardWorker(): worker(){
    }

    // 移动构造函数
    ShardWorker(ShardWorker&& other) noexcept
            :worker(std::move(other.worker)) {

    }
    // 禁止拷贝
    ShardWorker(const ShardWorker&) = delete;
    ShardWorker& operator=(const ShardWorker&) = delete;

};


}

#endif //AGORA_MQ_ITEM_H
