//
// Created by wanghyu on 2025/12/26.
//

#ifndef AGORA_ORDERLYPRODUCER_H
#define AGORA_ORDERLYPRODUCER_H

#include "Arg_helper.h"
#include "DefaultMQProducer.h"
#include "MQSelector.h"
#include "MQMessageQueue.h"
#include <thread>
#include "../common/kline_struct.h"
#include "data_pipe.h"
#include "uvio_loop.h"
#include "logger.h"
#include "mq_item.h"

namespace agora {

class SelectMessageQueueByHash : public rocketmq::MessageQueueSelector {
public:
    rocketmq::MQMessageQueue select(const std::vector<rocketmq::MQMessageQueue>& mqs,
                                    const rocketmq::MQMessage&, void* arg) override {
        uint64_t key = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(arg));
        size_t idx = static_cast<size_t>(key) % mqs.size();
        return mqs[idx];
    }
};

class MySendCallback : public rocketmq::SendCallback {
public:
    virtual ~MySendCallback() {}
    void onSuccess(rocketmq::SendResult& sendResult) override {}
    void onException(rocketmq::MQException& e) override
    {
        SYSLOGERROR("[RocketMQ] MySendCallback send call back exception:%s", e.what());
    }

private:
    int market;
    std::string symbol;
    int32_t kline_time;
};


class LambdaSendCallback : public rocketmq::SendCallback {
public:
    std::string symbol;
    int32_t kline_time;
    virtual ~LambdaSendCallback() {
        printf("~LambdaSendCallback\n");
    }
    LambdaSendCallback(const std::string& s, int32_t t)
            : symbol(s), kline_time(t) {}

    void onSuccess(rocketmq::SendResult& sendResult) override {
        //delete this;
    }

    void onException(rocketmq::MQException& e) override {
        SYSLOGERROR("[MQ] send failed, symbol=%s, time=%d, error:%s",
                    symbol.c_str(), kline_time, e.what());
        //delete this;
    }
};

class OrderlyProducer {
public:
    OrderlyProducer() = default;
    ~OrderlyProducer();

    OrderlyProducer(const OrderlyProducer&) = delete;
    OrderlyProducer& operator=(const OrderlyProducer&) = delete;

    OrderlyProducer(OrderlyProducer&&) = default;
    OrderlyProducer& operator=(OrderlyProducer&&) = default;

    void Init(const MQConfig& cfg);
    void Start();
    void Stop();
    void set_topic(const std::string& topic) {
        topic_ = topic;
    }

    void append(std::unique_ptr<MQItem> item);

private:
    void shard_worker_async(size_t shard_id);

    static inline uint64_t MakeShardKey(int32 market, const std::string& symbol) {
        return std::hash<int32_t>{}(market) ^ (std::hash<std::string>{}(symbol));
    }
private:
    std::unique_ptr<rocketmq::DefaultMQProducer> producer_{nullptr};
    std::unique_ptr<rocketmq::MessageQueueSelector> selector_{nullptr};
    std::unique_ptr<MySendCallback> callback_;
    std::string topic_;

    size_t shard_nums_;
    std::vector<ShardWorker> shard_workers_;
    std::atomic<bool> running_{false};
};



}

#endif //AGORA_ORDERLYPRODUCER_H
