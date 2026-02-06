//
// Created by wanghyu on 2025/11/28.
//

#include <ucontext.h>
#include <stdio.h>
#include <stdlib.h>
static ucontext_t uctx_main, uctx_func1, uctx_func2;

#define handle_error(msg) \
    do {                  \
        perror(msg);          \
        exit(EXIT_FAILURE);                  \
    }while(0)

static void func1(void) {
    printf("func1: started\n");
    printf("func1: swapcontex(&uctx_func1, &uctx_func2)\n");
    if(swapcontext(&uctx_func1, &uctx_func2) == -1) {
        handle_error("swapcontext");
    }

    printf("func1:returning\n");
}

static void func2(void) {
    printf("func2: started\n");
    printf("func2: swapcontex(&uctx_func2, &uctx_func1)\n");
    // 激活uctx_func1上下文，相当于跳转到func1中执行
    if (swapcontext(&uctx_func2, &uctx_func1) == -1)
        handle_error("swapcontext");
    printf("func2:returning\n");
    // func2结束时会恢复uctx_func1的上下文，相当于func2结束后会继续执行func1
}
int main(int argc, char* argv[]) {
    char func1_stack[16384];
    char func2_stack[16384];

    if(getcontext(&uctx_func1) == -1) {
        handle_error("getcontext");
    }

    uctx_func1.uc_link = &uctx_main;
    uctx_func1.uc_stack.ss_size = sizeof(func1_stack);
    uctx_func1.uc_stack.ss_sp = func1_stack;
    makecontext(&uctx_func1, func1, 0);

    if(getcontext(&uctx_func2) == -1) {
        handle_error("getcontext");
    }

    uctx_func2.uc_link = argc > 1 ? nullptr : &uctx_func1;
    uctx_func2.uc_stack.ss_size = sizeof(func2_stack);
    uctx_func2.uc_stack.ss_sp = func2_stack;
    makecontext(&uctx_func2, func2, 0);

    printf("main: swapcontext(&uctx_main, &uctx_func2)\n");
    if (swapcontext(&uctx_main, &uctx_func2) == -1)
        handle_error("swapcontext");

    // func1结束，uctx_main被激活，main函数继续运行
    printf("main: exiting\n");
    exit(EXIT_SUCCESS);
}