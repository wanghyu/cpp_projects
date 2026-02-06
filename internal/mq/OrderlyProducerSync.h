//
// Created by wanghyu on 2025/12/31.
//

#ifndef AGORA_OrderlyProducerSyncSYNC_H
#define AGORA_OrderlyProducerSyncSYNC_H

#include "Arg_helper.h"
#include "DefaultMQProducer.h"
#include "MQSelector.h"
#include "MQMessageQueue.h"
#include <thread>
#include "../common/kline_struct.h"
#include "data_pipe.h"
#include "uvio_loop.h"
#include "mpsc_queue_opti.h"
#include "logger.h"
#include "mq_item.h"

namespace agora {

class RouteSnatcherSelector : public rocketmq::MessageQueueSelector {
public:
    rocketmq::MQMessageQueue select(const std::vector<rocketmq::MQMessageQueue>& mqs, const rocketmq::MQMessage& msg, void* arg) override {
        if(mqs.empty()) {
            return rocketmq::MQMessageQueue();
        }

        if(!has_captured_ && !mqs.empty()) {
            queues_ = mqs;
            has_captured_ = true;
        }

        return mqs[0];
    }
public:
    std::vector<rocketmq::MQMessageQueue> queues_;
    bool has_captured_{false};
};

class OrderlyProducerSync {
public:
    OrderlyProducerSync() = default;
    ~OrderlyProducerSync();

    OrderlyProducerSync(const OrderlyProducerSync&) = delete;
    OrderlyProducerSync& operator=(const OrderlyProducerSync&) = delete;

    OrderlyProducerSync(OrderlyProducerSync&&) = default;
    OrderlyProducerSync& operator=(OrderlyProducerSync&&) = default;

    void Init(const MQConfig& cfg);
    void Start();
    void Stop();
    void set_topic(const std::string& topic) {
        topic_ = topic;
    }

    void append(std::unique_ptr<MQItem> item);

private:
    void worker_sync();

    bool warmup_queue();

    size_t hash_sharding(const std::string& key, size_t queue_count);

    static inline uint64_t MakeShardKey(int32 market, const std::string& symbol) {
        return std::hash<int32_t>{}(market) ^ (std::hash<std::string>{}(symbol));
    }
private:
    std::unique_ptr<rocketmq::DefaultMQProducer> producer_{nullptr};
    std::string topic_;

    MPSCQueue<MQItem> mpsc_queue_;
    std::thread worker_;

    std::vector<rocketmq::MQMessageQueue> message_queue_route_;
    std::atomic<bool> running_{false};
};



}


#endif //AGORA_OrderlyProducerSyncSYNC_H
