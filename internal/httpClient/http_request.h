//
// Created by wanghyu on 2026/2/6.
//

#ifndef CPP_PROJECTS_HTTP_REQUEST_H
#define CPP_PROJECTS_HTTP_REQUEST_H

#include "http_types.h"

struct HttpRequest {
    std::string url;
    HttpMethod method = HttpMethod::GET;
    BodyType body_type = BodyType::NONE;

    std::map<std::string, std::string> headers;
    std::map<std::string, std::string> params;
    std::string body;

    int connect_timeout_ms = 3000;
    int timeout_ms = 5000;
    bool follow_redirect = true;

    HttpRequest& add_header(const std::string& k, const std::string& v) {
        headers.emplace(k, v);
        return *this;
    }

    HttpRequest& add_params(const std::string& k, const std::string& v) {
        params.emplace(k, v);
        return *this;
    }

    HttpRequest& set_body(const std::string& b, BodyType type = BodyType::RAW) {
        body = b;
        body_type = type;
        return *this;
    }
};



#endif //CPP_PROJECTS_HTTP_REQUEST_H
