//
// Created by wanghyu on 2026/2/6.
//

#ifndef CPP_PROJECTS_HTTP_RESPONSE_H
#define CPP_PROJECTS_HTTP_RESPONSE_H

#include "http_types.h"

struct HttpResponse {
    int http_status = 0;
    int error_code = 0;
    std::string error_msg;
    std::string body;
    std::map<std::string, std::string> headers;

    bool ok() const {
        return error_code == 0 && http_status >= 200 && http_status < 300;
    }
};


#endif //CPP_PROJECTS_HTTP_RESPONSE_H
