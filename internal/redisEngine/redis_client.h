//
// Created by wanghyu on 2026/2/9.
//

#ifndef CPP_PROJECTS_REDIS_CLIENT_H
#define CPP_PROJECTS_REDIS_CLIENT_H

#include <sw/redis++/redis++.h>
#include <memory>
#include <unordered_map>
#include <vector>

enum class RedisErr {
    OK = 0,
    NotFound,
    Timeout,
    Closed,
    ReplyError,
    IOError,
    Unknown
};

struct RedisStatus {
    RedisErr code;
    std::string msg;

    bool ok() const  { return code == RedisErr::OK; };

    static RedisStatus OK() { return {RedisErr::OK, ""}; }
    static RedisStatus Err(RedisErr c, std::string m) {return {c, std::move(m)}; }
};

struct PipelineReply{
    bool ok = true;
    RedisErr err = RedisErr::OK;
    int idx;
    std::string msg;
};

class RedisClient {
public:
    struct Config {
        std::string host;
        uint16_t port = 6379;
        std::string password;
        int db = 0;

        size_t pool_size = 8;
        int timeout_ms = 100;
    };

    RedisClient() = default;
    ~RedisClient() = default;

    bool Init(const Config& cfg);

    RedisStatus Scan(const std::string& pattern, std::vector<std::string>& out);

    RedisStatus Set(const std::string& key, const std::string& val, int ttl_sec = -1);
    RedisStatus Get(const std::string& key, std::string& out);

    RedisStatus HSet(const std::string& key, const std::string& field, const std::string& val);
    RedisStatus HGet(const std::string& key, const std::string& field, std::string& out);

    RedisStatus HMSet(const std::string& key, const std::unordered_map<std::string, std::string>& kvs);
    RedisStatus HMGet(const std::string& key, const std::vector<std::string>& fields,
                      std::vector<std::pair<bool, std::string>>& out);

    RedisStatus HGetAll(const std::string& key,
                        std::unordered_map<std::string, std::string>& out);

    RedisStatus Del(const std::string& key);
    RedisStatus DelBatch(const std::vector<std::string>& keys);

    RedisStatus Exists(const std::string& key, bool& exist);

    RedisStatus Pipeline(std::function<void(sw::redis::Pipeline&)> fn);
    RedisStatus Pipeline(std::function<void(sw::redis::Pipeline &)> fn,
                         std::vector<PipelineReply>& replies);

    RedisStatus ScriptLoad(const std::string& script, std::string& sha);


    template<typename Result>
    RedisStatus Eval(const std::string& script,
                     const std::vector<std::string>& keys,
                     const std::vector<std::string>& args,
                     Result& out);

    template<typename Result>
    RedisStatus EvalSha(const std::string& sha,
                        const std::vector<std::string>& keys,
                        const std::vector<std::string>& args,
                        Result& out);

private:
    RedisStatus HandleException(const std::exception& e);
private:
    std::unique_ptr<sw::redis::Redis> redis_;
};

template<typename Result>
RedisStatus RedisClient::Eval(const std::string &script,
                              const std::vector<std::string> &keys,
                              const std::vector<std::string> &args,
                              Result& out) {
    try {
        out = redis_->eval<Result>(script, keys.begin(), keys.end(), args.begin(), args.end());
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

template<typename Result>
RedisStatus RedisClient::EvalSha(const std::string &sha, const std::vector<std::string> &keys,
                                 const std::vector<std::string> &args, Result &out) {
    try {
        out = redis_->evalsha<Result>(sha, keys.begin(), keys.end(), args.begin(), args.end());
        return RedisStatus::OK();
    } catch(const std::exception& e) {
        return HandleException(e);
    }
}

#endif //CPP_PROJECTS_REDIS_CLIENT_H
