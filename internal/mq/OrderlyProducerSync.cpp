//
// Created by wanghyu on 2025/12/31.
//


#include "OrderlyProducerSync.h"
#include <vector>
using namespace agora;

constexpr size_t MAX_BATCH = 4096;

OrderlyProducerSync::~OrderlyProducerSync() {
    Stop();
}

void OrderlyProducerSync::Init(const MQConfig &cfg) {
    producer_.reset(new rocketmq::DefaultMQProducer(cfg.Group));
    producer_->setNamesrvAddr(cfg.NameSrv);
    producer_->setSendMsgTimeout(6000);
    producer_->setRetryTimes(2);
    producer_->setRetryTimes4Async(2);

    try {
        producer_->start();
        SYSLOG("[OrderlyProducerSync] producer start success");
    } catch(const std::exception& e) {
        SYSLOGERROR("[OrderlyProducerSync] Init RocketMQ start failed:%s", e.what());
        return;
    } catch(...) {
        SYSLOGERROR("[OrderlyProducerSync] Init RocketMQ start failed");
    }
}

void OrderlyProducerSync::Start() {
    if(running_) return;

    while(!warmup_queue()) {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    running_.store(true, std::memory_order_release);

    worker_ = std::thread(&OrderlyProducerSync::worker_sync, this);
}

void OrderlyProducerSync::Stop() {
    if(!running_.exchange(false)) return;

    if(worker_.joinable()) {
        worker_.join();
    }

    if(producer_) {
        producer_->shutdown();
    }
}

void OrderlyProducerSync::append(std::unique_ptr<MQItem> item) {
    if(!item) return;

    uint64_t key = MakeShardKey(item->market, item->symbol);
    item->shard_key = key;

    mpsc_queue_.push(std::move(item));
}

void OrderlyProducerSync::worker_sync() {
    std::vector<std::unique_ptr<MQItem>> items;
    items.reserve(MAX_BATCH);

    while(running_.load(std::memory_order_acquire)) {
        items.clear();

        if(mpsc_queue_.approximate_size() > 10000)
        {
            SYSLOG("[OrderlyProducerSync] worker_sync mpsc size:%zu", mpsc_queue_.approximate_size());
        }
        mpsc_queue_.pop_bulk(items, MAX_BATCH);

        const size_t qn = message_queue_route_.size();
        std::vector<std::vector<rocketmq::MQMessage>> batch_messages(qn);

        for(const auto& item : items) {
            size_t q_idx = hash_sharding(item->symbol, message_queue_route_.size());
            rocketmq::MQMessageQueue target_mq = message_queue_route_[q_idx];

            rocketmq::MQMessage msg(topic_, item->tags, item->body);
            msg.setKeys(item->symbol);

            batch_messages[q_idx].emplace_back(std::move(msg));
        }

        for(size_t i = 0; i < qn; ++i) {
            if(!batch_messages[i].empty()) {
                try {
                    producer_->send(batch_messages[i], message_queue_route_[i]);
                }
                catch(rocketmq::MQException& e) {
                    SYSLOGERROR("[OrderlyProducerSync] batch send msg fail, %s", e.what());
                }catch(const std::exception& e) {
                    SYSLOGERROR("[OrderlyProducerSync] batch send msg fail, exception, %s", e.what());
                }
            }
        }
    }
}

bool OrderlyProducerSync::warmup_queue() {
    rocketmq::MQMessage probe_msg(topic_, "Warmup", "probe_route");

    RouteSnatcherSelector snatcher;

    try{
        producer_->send(probe_msg, &snatcher, nullptr);
        if(snatcher.has_captured_ && !snatcher.queues_.empty()) {
            message_queue_route_ = snatcher.queues_;
            SYSLOG("[OrderlyProducerSync] warmup_queue, topic:%s, queues count:%zu", topic_.c_str(), snatcher.queues_.size());
            return true;
        }
        else {
            SYSLOGERROR("[OrderlyProducerSync] warmup_queue, topic:%s failed", topic_.c_str());
        }
    } catch (rocketmq::MQException& e) {
        SYSLOGERROR("[OrderlyProducerSync] warmup_queue MQException");
        if (snatcher.has_captured_ && !snatcher.queues_.empty()) {
            message_queue_route_ = snatcher.queues_;
            SYSLOG("[OrderlyProducerSync] warmup_queue, topic:%s, queues count:%zu", topic_.c_str(), snatcher.queues_.size());
            return true;
        } else {
            SYSLOGERROR("[OrderlyProducerSync] warmup_queue exception, topic:%s failed, %s", topic_.c_str(), e.what());
        }
    } catch(std::exception& e) {
        SYSLOGERROR("[OrderlyProducerSync] warmup_queue exception, %s", e.what());
    }
    return false;
}

size_t OrderlyProducerSync::hash_sharding(const std::string &key, size_t queue_count) {
    if(queue_count == 0) return 0;

    std::hash<std::string> hasher;
    return hasher(key) % queue_count;
}
