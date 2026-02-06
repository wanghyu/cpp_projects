//
// Created by wanghyu on 2025/11/26.
//

#include "fiber.h"
#include <vector>
#include <iostream>

class Scheduler {
public:
    void schedule(std::shared_ptr<Fiber> fiber)
    {
        m_tasks.push_back(fiber);
    }

    void run() {
        std::cout << " number " << m_tasks.size() << std::endl;

        std::shared_ptr<Fiber> task;
        auto it = m_tasks.begin();
        while(it != m_tasks.end()) {
            task = *it;
            task->resume();
            ++it;
        }
        m_tasks.clear();
    }

private:
    std::vector<std::shared_ptr<Fiber>> m_tasks;
};

void test_fiber(int i) {
    std::cout << "hello " << i << std::endl;
}

//int main() {
//    Fiber::GetThis();
//
//    //auto schedulerFiber = Fiber::GetThis();
//
//    Scheduler sc;
//    for(auto i = 0; i < 20; ++i) {
//        std::shared_ptr<Fiber> fiber = std::make_shared<Fiber>(std::bind(test_fiber, i), 0, false);
//        sc.schedule(fiber);
//    }
//
//    sc.run();
//    return 0;
//}

void test_fiber2(int i) {
    std::cout << "fiber start: " << i << std::endl;

    // 关键：切回主协程
    Fiber::GetThis()->yield();

    std::cout << "fiber end: " << i << std::endl;
}

int main() {
    // ⚠️ Fiber::GetThis() 内部主协程构造函数若不调用 getcontext，这里必崩
    Fiber::GetThis();

    std::shared_ptr<Fiber> fiber = std::make_shared<Fiber>(std::bind(test_fiber2, 123));

    std::cout << "main resume fiber" << std::endl;
    fiber->resume();

    std::cout << "main resume fiber again" << std::endl;
    fiber->resume();     // <= 第二次 resume 会 crash（swap 到未初始化的主上下文）

    return 0;
}