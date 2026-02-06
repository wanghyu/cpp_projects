//
// Created by wanghyu on 2025/11/25.
//
#include <stdio.h>
#include <ucontext.h>
#include <unistd.h>

struct alignas(64) Node {

};

int main() {
    ucontext_t context;
    getcontext(&context);
    puts("test");
    sleep(1);
    setcontext(&context);
    return 0;
}