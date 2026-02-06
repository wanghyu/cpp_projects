//
// Created by wanghyu on 2026/2/5.
//

#include "http_client.h"
#include "memory"

int main() {
    printf("test http client\n");

    AsyncPool pool;
    pool.Start();
    AsyncPoolExecutor executor(pool);

    std::unique_ptr<HttpClient> client(new HttpClient(&executor));



    HttpRequest req;
    req.url = "http://8.135.10.183:12250/api/v1/user/login";
    //req.url = "http://10.1.1.85:18662/api/v1/user/login";
    req.method = HttpMethod::POST;
    //req.add_params("key1", "val1").add_params("key2", "val2");

    req.add_header("head1", "va1").add_header("head2", "val2");
    req.set_body("body");

//    req.body = R"({
//    "userName":"agora_user_1",
//    "password":"123321"
//})";

    HttpResponse resp = client->Do(req);
    if (!resp.ok()) {
        printf("http client error\n");
        return -1;
    }

    client->DoAsync(req, [](HttpResponse&& rsp) {
        if(rsp.error_code != 0) {
            printf("error\n");
            return;
        }
        printf("http status:%d, body:[%s]\n", rsp.http_status, rsp.body.c_str());
    });

    printf("http client success,[%s]\n", resp.body.c_str());
    return 0;
}