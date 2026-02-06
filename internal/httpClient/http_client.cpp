//
// Created by wanghyu on 2026/2/6.
//

#pragma once
#include "http_client.h"
#include "curl/curl.h"

size_t write_callback(void *content, size_t size, size_t nmemb, void *userdata) {
    size_t total = size * nmemb;
    auto* body = static_cast<std::string*>(userdata);
    body->append((char*)content, total);
    return total;
}

struct HttpClient::Impl {
    Impl() { curl_global_init(CURL_GLOBAL_DEFAULT); }
    ~Impl() { curl_global_cleanup(); }

    AsyncExecutor* executor = nullptr;

    static std::string build_params(CURL* curl, const std::map<std::string, std::string>& params) {
        std::string out;
        bool first = true;
        for(auto& kv : params) {
            char* k = curl_easy_escape(curl, kv.first.c_str(), 0);
            char* v = curl_easy_escape(curl, kv.second.c_str(), 0);

            if(!first) out += "&";
            first = false;

            out += std::string(k) + "=" + std::string(v);

            curl_free(k);
            curl_free(v);
        }
        return out;
    }

    HttpResponse Do(const HttpRequest& req) {
        HttpResponse resp;

        CURL* curl = curl_easy_init();
        if(!curl) {
            resp.error_code = -1;
            resp.error_msg = "curl init failed";
            return resp;
        }

        std::string url = req.url;
        std::string body;
        struct curl_slist* headers = nullptr;

        //headers
        for(auto& kv : req.headers) {
            std::string h = kv.first + ":" + kv.second;
            headers = curl_slist_append(headers, h.c_str());
        }

        //params
        if(!req.params.empty()) {
            std::string encoded = build_params(curl, req.params);
            if(req.method == HttpMethod::GET) {
                url += (url.find('?') == std::string::npos ? "?" : "&");
                url += encoded;
            } else if(req.body_type == BodyType::FORM) {
                headers = curl_slist_append(headers, CONTENT_TYPE_FORM.c_str());
            }
        }

        //body
        if(req.body_type == BodyType::JSON) {
            body = req.body;
            headers = curl_slist_append(headers, CONTENT_TYPE_JSON.c_str());
        } else if(req.body_type == BodyType::RAW) {
            body = req.body;
        }

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT_MS, req.connect_timeout_ms);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT_MS, req.timeout_ms);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, req.follow_redirect ? 1L : 0L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

        if(req.method != HttpMethod::GET) {
            curl_easy_setopt(curl, CURLOPT_POST, 1L);
            if(!body.empty()) {
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.data());
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, body.size());
            } else {
                curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
                curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 0L);
            }
        }

        CURLcode code = curl_easy_perform(curl);
        if(code != CURLE_OK) {
            resp.error_code = static_cast<int>(code);
            resp.error_msg = curl_easy_strerror(code);
        }

        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.http_status);

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        return resp;
    }

    void DoAsync(const HttpRequest& req, HttpCallback cb) {
        if(!executor) {
            HttpResponse resp;
            resp.error_msg = "async executor not set";
            resp.error_code = -2;
            cb(std::move(resp));
            return;
        }

        //c++14支持 初始化捕获
        executor->Post([this, req, cb = std::move(cb)]() mutable {
           HttpResponse resp = Do(req);
           cb(std::move(resp));
        });
    }


};

HttpClient::HttpClient()
    : impl_(new Impl){}

HttpClient::HttpClient(AsyncExecutor *executor)
    : impl_(new Impl){
    impl_->executor = executor;
}

HttpClient::~HttpClient() = default;

HttpResponse HttpClient::Do(const HttpRequest &req) {
    return impl_->Do(req);
}

void HttpClient::DoAsync(const HttpRequest &req, HttpCallback cb) {
    impl_->DoAsync(req, std::move(cb));
}


