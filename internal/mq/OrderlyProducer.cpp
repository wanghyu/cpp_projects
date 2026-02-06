//
// Created by wanghyu on 2025/12/26.
//

#include "OrderlyProducer.h"
#include <vector>
using namespace agora;

constexpr size_t MAX_BATCH = 1024;

OrderlyProducer::~OrderlyProducer() {
    Stop();
}

void OrderlyProducer::Init(const MQConfig &cfg) {
    producer_.reset(new rocketmq::DefaultMQProducer(cfg.Group));
    producer_->setNamesrvAddr(cfg.NameSrv);
    producer_->setSendMsgTimeout(60000);
    producer_->setRetryTimes(2);
    producer_->setRetryTimes4Async(2);

    selector_.reset(new SelectMessageQueueByHash());
    callback_.reset(new MySendCallback());

    shard_nums_ = 8;
    shard_workers_.resize(shard_nums_);

    try {
        producer_->start();
    } catch(const std::exception& e) {
        SYSLOGERROR("[OrderlyProducer] Init RocketMQ start failed:%s", e.what());
        return;
    }
}

void OrderlyProducer::Start() {
    if(running_) return;

    running_.store(true, std::memory_order_release);

    for(size_t i = 0; i < shard_nums_; ++i) {
        shard_workers_[i].worker = std::thread(&OrderlyProducer::shard_worker_async, this, i);
    }
}

void OrderlyProducer::Stop() {
    if(!running_.exchange(false)) return;

    for(auto& s : shard_workers_) {
        if(s.worker.joinable()) {
            s.worker.join();
        }
    }

    if(producer_) {
        producer_->shutdown();
    }
}

void OrderlyProducer::append(std::unique_ptr<MQItem> item) {
    if(!item || shard_nums_ == 0) return;

    uint64_t key = MakeShardKey(item->market, item->symbol);
    item->shard_key = key;

    size_t shard = key % shard_nums_;
    shard_workers_[shard].queue.push(std::move(item));
}

void OrderlyProducer::shard_worker_async(size_t shard_id) {
    auto& q = shard_workers_[shard_id].queue;

    std::vector<std::unique_ptr<MQItem>> items;
    items.reserve(MAX_BATCH);

    while(running_.load(std::memory_order_acquire)) {
        items.clear();
        q.pop_bulk(items, MAX_BATCH);

        for(auto& item : items) {
            rocketmq::MQMessage msg(topic_, item->tags, item->body);
            auto* cb = new LambdaSendCallback(item->symbol, item->kline_time);
            try {
                producer_->send(msg, selector_.get(), reinterpret_cast<void *>(static_cast<uintptr_t>(item->shard_key)),
                                cb);
            }  catch(std::exception& e) {
                SYSLOGERROR("[MQ] Producer send system error: %s", e.what());
                delete cb;
            }
        }
    }



}
