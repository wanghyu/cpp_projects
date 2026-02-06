//
// Created by wanghyu on 2026/2/6.
//

#ifndef CPP_PROJECTS_ASYNC_EXECUTOR_H
#define CPP_PROJECTS_ASYNC_EXECUTOR_H

#include <functional>
#include "../../base/async_pool.h"

class AsyncExecutor {
public:
    virtual ~AsyncExecutor() = default;
    virtual bool Post(std::function<void()>) = 0;
};

class AsyncPoolExecutor : public AsyncExecutor {
public:
    explicit AsyncPoolExecutor(AsyncPool& pool) : pool_(pool) {}

    bool Post(std::function<void()> fn) override {
        return pool_.PostTask(fn);
    }

private:
    AsyncPool& pool_;
};

#endif //CPP_PROJECTS_ASYNC_EXECUTOR_H
