//
// Created by wanghyu on 2026/2/5.
//

#ifndef CPP_PROJECTS_HTTP_TYPES_H
#define CPP_PROJECTS_HTTP_TYPES_H

#include <string>
#include <map>

const std::string CONTENT_TYPE_FORM = "Content-Type: application/x-www-form-urlencoded";
const std::string CONTENT_TYPE_JSON = "Content-Type: application/json";

enum class HttpMethod {
    GET,
    POST,
    PUT,
    DELETE
};

enum class BodyType {
    NONE,
    JSON,
    FORM,
    RAW
};


#endif //CPP_PROJECTS_HTTP_TYPES_H
