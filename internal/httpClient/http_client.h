//
// Created by wanghyu on 2026/2/5.
//

#ifndef CPP_PROJECTS_CLASS_IHTTPCLIENT_H
#define CPP_PROJECTS_CLASS_IHTTPCLIENT_H

#pragma once
#include "http_request.h"
#include "http_response.h"
#include "async_executor.h"

using HttpCallback = std::function<void(HttpResponse&&)>;

class AsyncPool;
class HttpClient {
public:
    HttpClient();
    explicit HttpClient(AsyncExecutor* executor);
    ~HttpClient();

    HttpResponse Do(const HttpRequest& req);
    void DoAsync(const HttpRequest& req, HttpCallback cb);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

#endif //CPP_PROJECTS_CLASS_IHTTPCLIENT_H
