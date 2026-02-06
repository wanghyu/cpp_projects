//
// Created by wanghyu on 2025/11/25.
//

#include <ucontext.h>
#include <stdio.h>

void func1(void* args) {
    puts("1");
    puts("11");
}

void context_test() {
    char stack[1024 * 128];
    ucontext_t child, main;
    getcontext(&child);
    child.uc_stack.ss_sp = stack;
    child.uc_stack.ss_size = sizeof(stack);
    child.uc_stack.ss_flags = 0;
    child.uc_link = &main;
    makecontext(&child, (void(*)())func1, 0);
    swapcontext(&main, &child);
    puts("main");
}

int main() {
    context_test();
    return 0;
}