//
// Created by wanghyu on 2025/11/13.
//

#include <map>
#include <stdio.h>

int main() {

    std::map<int, int> testMap;
    testMap[1] = 1;
    testMap[2] = 2;
    printf("before size:%zu\n", testMap.size());

    auto it = testMap[3];
    printf("int:%d size:%zu\n", it, testMap.size());

    return 0;
}