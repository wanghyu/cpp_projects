//
// Created by wanghyu on 2026/2/9.
//

#include "redis_client.h"
#include "iostream"
#include "assert.h"


void print_status(const std::string& func,RedisStatus status) {
    printf("func:%s, code:%d, msg:%s\n", func.c_str(), static_cast<int>(status.code), status.msg.c_str());
}

static void Check(const char* name, const RedisStatus& s) {
    if (s.ok()) {
        std::cout << "[OK] " << name << std::endl;
    } else {
        std::cout << "[ERR] " << name
                  << " code=" << static_cast<int>(s.code)
                  << " msg=" << s.msg << std::endl;
    }
}

int main() {
//    RedisConn::RedisConfig config;
//    config.Host = "127.0.0.1";
//    config.Port = 6379;
//    config.Password = "Redis123456";
//    config.DB = 0;
//
//    RedisConn redisConn;
//    redisConn.Init(config);

    RedisClient redis;

    RedisClient::Config cfg;
    cfg.host = "127.0.0.1";
    cfg.port = 6379;
    cfg.password = "Redis123456";
    cfg.db = 0;
    cfg.pool_size = 4;

    if (!redis.Init(cfg)) {
        std::cerr << "Redis init failed" << std::endl;
        return -1;
    }

    std::cout << "Redis init success\n";


    std::vector<std::string> fields{"1"};
    std::vector<std::pair<bool, std::string>> out;

    auto redisStatus = redis.HMGet("wanghyu", fields, out);
    if(!redisStatus.ok()) {
        printf("err:%s\n", redisStatus.msg.c_str());
    }

    Check("HMGET",
          redis.HMGet("wanghyu", fields, out));
    printf("out.size:%zu\n", out.size());
    printf("res:%d-%s\n", out[0].first, out[0].second.c_str());


    return 0;


    std::vector<std::string> allkeys;
    auto rs = redis.Scan("*", allkeys);
    Check("SCAN", rs);
    printf("size:%zu\n", allkeys.size());
    for(const auto& k : allkeys) {
        printf("key:%s\n", k.c_str());
    }
    // --------------------------------------------------
    // String
    // --------------------------------------------------
    {
        Check("SET",
              redis.Set("demo:str", "hello", 10));

        std::string val;
        auto st = redis.Get("demo:str", val);
        Check("GET", st);
        if (st.ok()) {
            std::cout << "GET value=" << val << std::endl;
        }
    }

    // --------------------------------------------------
    // Hash
    // --------------------------------------------------
    {
        Check("HSET f1",
              redis.HSet("demo:hash", "f1", "v1"));
        Check("HSET f2",
              redis.HSet("demo:hash", "f2", "v2"));

        std::string v;
        auto st = redis.HGet("demo:hash", "f1", v);
        Check("HGET f1", st);
        if (st.ok()) {
            std::cout << "HGET f1=" << v << std::endl;
        }
    }

    // --------------------------------------------------
    // HMSET / HMGET
    // --------------------------------------------------
    {
        std::unordered_map<std::string, std::string> kvs{
                {"a", "1"},
                {"b", "2"},
                {"c", "3"}
        };

        Check("HMSET",
              redis.HMSet("demo:hm", kvs));

        std::vector<std::string> fields{"a", "b", "x"};
        std::vector<std::pair<bool, std::string>> out;

        Check("HMGET",
              redis.HMGet("demo:hm", fields, out));

        for (size_t i = 0; i < fields.size(); ++i) {
            std::cout << "field=" << fields[i]
                      << " exist=" << out[i].first
                      << " val=" << out[i].second << std::endl;
        }
    }

    // --------------------------------------------------
    // HGETALL
    // --------------------------------------------------
    {
        std::unordered_map<std::string, std::string> all;
        Check("HGETALL",
              redis.HGetAll("demo:hm", all));

        for (auto& kv : all) {
            std::cout << kv.first << " => " << kv.second << std::endl;
        }
    }

    // --------------------------------------------------
    // EXISTS / DEL
    // --------------------------------------------------
    {
        bool exists = false;
        Check("EXISTS",
              redis.Exists("demo:str", exists));
        std::cout << "demo:str exists=" << exists << std::endl;

        Check("DEL",
              redis.Del("demo:str"));
    }

    // --------------------------------------------------
    // Pipeline
    // --------------------------------------------------
    {
        auto st = redis.Pipeline([&](sw::redis::Pipeline& p) {
            p.set("demo:p1", "v1");
            p.set("demo:p2", "v2");
            p.hset("demo:ph", "f1", "1");
            p.hset("demo:ph", "f2", "2");
        });

        Check("PIPELINE", st);
    }

    // --------------------------------------------------
    // Pipeline
    // --------------------------------------------------
    {
        std::vector<PipelineReply> out;
        auto st = redis.Pipeline([&](sw::redis::Pipeline& p) {
            p.set("demo:p1", "v1");
            p.set("demo:p2", "v2");
            p.hset("demo:ph", "f1", "1");
            p.hset("demo:ph", "f2", "2");
        }, out);

        Check("PIPELINE", st);
    }

    // --------------------------------------------------
    // Lua eval
    // --------------------------------------------------
    {
        const std::string script = R"(
            local v = redis.call("INCR", KEYS[1])
            if v == 1 then
                redis.call("EXPIRE", KEYS[1], ARGV[1])
            end
            return v
        )";

        long long out;

        auto st = redis.Eval<long long>(script,
                             {"demo:lua:cnt"},
                             {"5"},
                             out);

        Check("EVAL", st);
        if (st.ok()) {
            std::cout << "lua result=" << out << std::endl;
        }
    }

    // --------------------------------------------------
    // Lua script_load + evalsha
    // --------------------------------------------------
    {
        const std::string script = R"(
            return redis.call("GET", KEYS[1])
        )";

        std::string sha;
        Check("SCRIPT LOAD",
              redis.ScriptLoad(script, sha));

        printf("sha:%s\n", sha.c_str());

        std::string out;
        auto st = redis.EvalSha<std::string>(sha, {"demo:p4"}, {}, out);
        Check("EVALSHA", st);
        if(st.ok()) {
            std::cout << "evalsha result=" << out << std::endl;
        }

        sw::redis::OptionalString out1;
        st = redis.EvalSha<sw::redis::OptionalString >(sha, {"demo:p4"}, {}, out1);
        Check("EVALSHA", st);
        if(st.ok() && out1) {
            std::cout << "evalsha result=" << *out1 << std::endl;
        }


//        sw::redis::OptionalString out;
//        auto st = redis.EvalSha<sw::redis::OptionalString>(sha,
//                                {"demo:p1"},
//                                {},
//                                out);
//
//        Check("EVALSHA", st);
//        if (st.ok() && out) {
//            std::cout << "evalsha result=" << *out << std::endl;
//        }
    }

    std::cout << "Demo finished\n";

    sw::redis::ConnectionOptions opts;
    opts.host = cfg.host;
    opts.port = cfg.port;
    opts.password = cfg.password;
    opts.db = cfg.db;
    opts.socket_timeout = std::chrono::milliseconds(cfg.timeout_ms);

    sw::redis::ConnectionPoolOptions pool;
    pool.size = cfg.pool_size;
    pool.wait_timeout = std::chrono::milliseconds(cfg.timeout_ms);

    sw::redis::Redis redis_ =  sw::redis::Redis(opts, pool);

    auto key1 = "k1";
    auto key2 = "k2";
    std::string script = "redis.call('set', KEYS[1], 1);"
                         "redis.call('set', KEYS[2], 2);"
                         "local first = redis.call('get', KEYS[1]);"
                         "local second = redis.call('get', KEYS[2]);"
                         "return first + second";

    std::initializer_list<sw::redis::StringView> keys = {key1, key2};
    std::initializer_list<sw::redis::StringView> empty_list = {};
    auto num = redis_.eval<long long>(script, keys, empty_list);
    assert(num == 3);

// 示例1：简单的脚本
    std::vector<std::string> keys1 = {"mykey1", "mykey2"};
    std::vector<std::string> args1 = {"value1", "value2"};

// 执行脚本并获取字符串结果
    auto result1 = redis_.eval<std::string>(
            "return KEYS[1] .. ':' .. KEYS[2] .. ARGV[1] .. ARGV[2]",
            keys1.begin(), keys1.end(),
            args1.begin(), args1.end()
    );

    std::vector<std::string> keys2 = {"counter"};
    std::vector<std::string> args2 = {"5", "10"};
    auto result2 = redis_.eval<long long>(
            "return tonumber(ARGV[1]) + tonumber(ARGV[2])",
            keys2.begin(), keys2.end(),
            args2.begin(), args2.end()
    );

// 示例3：获取数组结果
    std::vector<std::string> keys3 = {"key1", "key2", "key3"};
    std::vector<std::string> args3 = {"arg1"};
    auto result3 = redis_.eval<std::vector<std::string>>(
            "return {KEYS[1], KEYS[2], KEYS[3], ARGV[1]}",
            keys3.begin(), keys3.end(),
            args3.begin(), args3.end()
    );

// 示例1：使用 string 特化版本
    std::string str_result;
    auto status = redis.Eval(
            "return 'Hello, ' .. ARGV[1]",
            {},  // 没有 KEYS
            {"World"},
            str_result
    );

    if (status.ok()) {
        std::cout << "String result: " << str_result << std::endl;
    }

    // 示例2：使用 OptionalString 特化版本
    sw::redis::OptionalString opt_result;
    status = redis.Eval(
            "if ARGV[1] == 'true' then return 'found' else return nil end",
            {},
            {"false"},  // 会返回 nil
            opt_result
    );

    if (status.ok()) {
        if (opt_result) {
            std::cout << "OptionalString has value: " << *opt_result << std::endl;
        } else {
            std::cout << "OptionalString is empty (nil)" << std::endl;
        }
    }

    // 示例3：使用模板版本（其他类型）
    long long int_result;
    status = redis.Eval<long long>(
            "return tonumber(ARGV[1]) + tonumber(ARGV[2])",
            {},
            {"10", "20"},
            int_result
    );

    if (status.ok()) {
        std::cout << "Integer result: " << int_result << std::endl;
    }

    // 示例4：使用 EvalSha
    script = "return redis.call('GET', KEYS[1]) or 'default'";
    std::string sha;

    // 先加载脚本
    status = redis.ScriptLoad(script, sha);
    if (status.ok()) {
        std::cout << "Script loaded, SHA: " << sha << std::endl;

        // 使用 SHA 执行
        std::string sha_result;
        status = redis.EvalSha(sha, {"test_key"}, {}, sha_result);

        if (status.ok()) {
            std::cout << "EvalSha result: " << sha_result << std::endl;
        } else if (status.code == RedisErr::NotFound) {
            std::cout << "Script not found, need to reload" << std::endl;
        }
    }

    return 0;
}