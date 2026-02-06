//
// Created by wanghyu on 2026/2/5.
//

#include <iostream>
#include <string>
#include "curl/curl.h"

size_t WriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    ((std::string*)userp)->append((char*)contents, size*nmemb);
    return size*nmemb;
}

int main() {

    CURL* curl;
    CURLcode res;
    std::string readBuf;

    curl = curl_easy_init();
    if(curl) {
        //std::string url = "http://10.1.1.85:18662/api/v1/user/login";
        std::string url = "http://8.135.10.183:12250/test";
        std::string jsonData = R"({
    "userName":"agora_user_1",
    "password":"123321"
})";

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        //curl_easy_setopt(curl, CURLOPT_POSTFIELDS, jsonData.c_str());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, "");
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, 0);

        struct curl_slist* headers = nullptr;
        headers = curl_slist_append(headers, "Content-Type:application/json");
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteCallback);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &readBuf);

        res = curl_easy_perform(curl);
        if(res != CURLE_OK) {
            std::cerr << "curl perform error:" << curl_easy_strerror(res) << std::endl;
        } else {
            std::cout << "curl perform success:" << readBuf << std::endl;
        }

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);


        return 0;
    }

    return 0;
}