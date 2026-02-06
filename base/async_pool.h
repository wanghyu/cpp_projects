#ifndef __HSR__ASYNC_POOL_H__
#define __HSR__ASYNC_POOL_H__

#include <stdint.h>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>
#include <queue>
#include <functional>

class AsyncPool {
public:
    AsyncPool() { run_ = false; }
    virtual ~AsyncPool() { Stop(); }

    void Start(size_t thread_num = std::thread::hardware_concurrency()) {
        std::lock_guard<std::mutex> lk(mutex_);
        if (run_) return;

        run_ = true;
        stop_ = false;

        threads_.reserve(thread_num);
        for (size_t idx = 0; idx < thread_num; ++idx) {
            threads_.emplace_back(&AsyncPool::work_loop, this);
        }
    }

    void Stop() {
        {
            std::lock_guard<std::mutex> lk(mutex_);
            if(!run_) return;

            stop_ = true;
            run_ = false;
        }

        cv_.notify_all();
        for(auto& t: threads_) {
            if(t.joinable())
                t.join();
        }

        threads_.clear();
    }

    template <class Func, class... Args>
    bool Post(Func&& func, Args&& ... args) {
        std::function<void()> task = std::bind(std::forward<Func>(func), std::forward<Args>(args)...);
        return PostTask(task);
    }

    bool PostTask(std::function<void()> task) {
        {
            std::lock_guard<std::mutex> lk(mutex_);
            if(!run_) {
                return false;
            }

            tasks_.push_back(std::move(task));
        }
        cv_.notify_all();
        return true;
    }

private:
    void work_loop() {
        pthread_setname_np(pthread_self(), "AsyncPool");
        while (true ) {
            std::function<void()> task;

            {
                std::unique_lock<std::mutex> lk(mutex_);
                cv_.wait(lk, [this] {
                    return stop_ || !tasks_.empty();
                });

                if(stop_ && tasks_.empty()) {
                   return;
                }

                task = std::move(tasks_.front());
                tasks_.pop_front();
            }
            try {
                task();
            } catch(const std::exception& e) {
                //LOG
            } catch(...) {

            }
        }
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    bool run_;
    bool stop_;

    std::vector<std::thread> threads_;
    std::deque<std::function<void(void)>> tasks_;
};


#endif // __HSR__ASYNC_POOL_H__