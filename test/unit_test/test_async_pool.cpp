//
// Created by wanghyu on 2026/2/6.
//
#include <iostream>
#include <chrono>
#include <random>
#include <atomic>
#include "../../base/async_pool.h"

int main() {
    AsyncPool pool;  // 最大队列大小100
    std::atomic<int> completed_tasks{0};
    std::atomic<int> failed_tasks{0};

    // 启动线程池（使用4个线程）
    pool.Start(4);
    std::cout << "Thread pool started with "  << " 4 threads" << std::endl;

    // 提交任务
    auto start_time = std::chrono::high_resolution_clock::now();

    for (int i = 0; i < 50; ++i) {
        bool success = pool.PostTask([i, &completed_tasks, start_time]() {
            // 模拟一些工作
            std::this_thread::sleep_for(std::chrono::milliseconds(10 + (i % 20)));

            auto now = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                    now - start_time).count();

            std::cout << "Task " << i << " completed at " << elapsed << "ms"
                      << " (thread: " << std::this_thread::get_id() << ")" << std::endl;

            completed_tasks++;
        });

        if (!success) {
            failed_tasks++;
            std::cout << "Failed to post task " << i << std::endl;
        }
    }

    // 等待所有任务完成
    std::this_thread::sleep_for(std::chrono::seconds(2));

    // 测试异常处理
    pool.Post([]() {
        throw std::runtime_error("Test exception in task");
    });

    // 测试停止功能
    std::cout << "\nStopping thread pool (waiting for completion)..." << std::endl;
    pool.Stop();  // 等待任务完成

    std::cout << "Completed tasks: " << completed_tasks << std::endl;
    std::cout << "Failed to post tasks: " << failed_tasks << std::endl;

    // 测试停止后提交任务
    bool can_post = pool.PostTask([]() {
        std::cout << "This should not print" << std::endl;
    });

    if (!can_post) {
        std::cout << "Correctly rejected task after stop" << std::endl;
    }

    // 重新启动测试
    std::cout << "\nRestarting thread pool..." << std::endl;
    pool.Start(2);

    // 提交更多任务
    for (int i = 0; i < 10; ++i) {
        pool.PostTask([i]() {
            std::cout << "Restarted pool task " << i << std::endl;
        });
    }

    // 立即停止（不等待任务完成）
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    pool.Stop();

    std::cout << "\nTest completed successfully!" << std::endl;

    return 0;
}