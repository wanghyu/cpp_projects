//
// Created by wanghyu on 2026/2/9.
//

#include "redis_client.h"

bool RedisClient::Init(const RedisClient::Config &cfg) {
    try {
        sw::redis::ConnectionOptions opts;
        opts.host = cfg.host;
        opts.port = cfg.port;
        opts.password = cfg.password;
        opts.db = cfg.db;
        opts.socket_timeout = std::chrono::milliseconds(cfg.timeout_ms);

        sw::redis::ConnectionPoolOptions pool;
        pool.size = cfg.pool_size;
        pool.wait_timeout = std::chrono::milliseconds(cfg.timeout_ms);

        redis_.reset(new sw::redis::Redis(opts, pool));
        redis_->ping();
        return true;
    }catch(const std::exception& e) {
        printf("exception:%s\n", e.what());
        return false;
    }
}

RedisStatus RedisClient::Scan(const std::string& pattern, std::vector<std::string>& out) {
    try {
        auto cursor = 0ULL;
        while(true) {
            cursor = redis_->scan(cursor, pattern, std::inserter(out, out.begin()));
            if(cursor == 0) {
                break;
            }
        }
        return RedisStatus::OK();
    } catch(const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::Set(const std::string &key, const std::string &val, int ttl_sec) {
    try {
        if(ttl_sec > 0) {
            redis_->set(key, val, ttl_sec);
        } else {
            redis_->set(key, val);
        }
        return RedisStatus::OK();
    } catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::Get(const std::string &key, std::string &out) {
    try {
        auto res = redis_->get(key);
        if(!res) {
            return {RedisErr::NotFound, "key not exist"};
        }
        out = std::move(*res);
        return RedisStatus::OK();
    } catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::HSet(const std::string &key, const std::string &field, const std::string &val) {
    try {
        redis_->hset(key, field, val);
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::HGet(const std::string &key, const std::string &field, std::string &out) {
    try {
        auto res = redis_->hget(key, field);
        if(!res) {
            return {RedisErr::NotFound, "key or field not exist"};
        }
        out = std::move(*res);
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::HMSet(const std::string &key, const std::unordered_map<std::string, std::string>& kvs) {
    try {
        redis_->hmset(key, kvs.begin(), kvs.end());
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::HMGet(const std::string &key, const std::vector<std::string> &fields,
                               std::vector<std::pair<bool, std::string>> &out) {
    try {
        std::vector<sw::redis::OptionalString> tmp;
        tmp.reserve(fields.size());

        redis_->hmget(key, fields.begin(), fields.end(), std::back_inserter(tmp));

        out.clear();
        out.reserve(tmp.size());
        for(auto& v : tmp) {
            if(v) {
                out.emplace_back(true, std::move(*v));
            } else {
                out.emplace_back(false, std::string{});
            }
        }
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::HGetAll(const std::string &key, std::unordered_map<std::string, std::string> &out) {
    try {
        redis_->hgetall(key, std::inserter(out, out.end()));
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::Del(const std::string &key) {
    try {
        redis_->del(key);
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::DelBatch(const std::vector<std::string> &keys) {
    try {
        redis_->del(keys.begin(), keys.end());
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::Exists(const std::string &key, bool &exist) {
    try {
        exist = redis_->exists(key);
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::Pipeline(std::function<void(sw::redis::Pipeline &)> fn) {
    try {
        auto pipe = redis_->pipeline(false);
        fn(pipe);
        pipe.exec();
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}


RedisStatus RedisClient::Pipeline(std::function<void(sw::redis::Pipeline &)> fn,
                                  std::vector<PipelineReply> &out) {
    out.clear();
    try {
        auto pipe = redis_->pipeline(false);
        fn(pipe);
        auto replies =  pipe.exec();
        out.reserve(replies.size());

        for(size_t i = 0; i < replies.size(); ++i) {
            PipelineReply pr;
            try {
                replies.get(i); //有错的话会抛出异常
                pr.ok = true;
            } catch(const std::exception& e) {
                pr.ok = false;
                auto st = HandleException(e);
                pr.idx = i;
                pr.err = st.code;
                pr.msg = st.msg;
            }
            out.emplace_back(std::move(pr));
        }
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::ScriptLoad(const std::string &script, std::string &sha) {
    try {
        sha = redis_->script_load(script);
        return RedisStatus::OK();
    }catch (const std::exception& e) {
        return HandleException(e);
    }
}

RedisStatus RedisClient::HandleException(const std::exception &e) {
    if(dynamic_cast<const sw::redis::TimeoutError*>(&e))
        return {RedisErr::Timeout, e.what()};

    if(dynamic_cast<const sw::redis::ClosedError*>(&e))
        return {RedisErr::Closed, e.what()};

    if(dynamic_cast<const sw::redis::ReplyError*>(&e))
        return {RedisErr::ReplyError, e.what()};

    if(dynamic_cast<const sw::redis::IoError*>(&e))
        return {RedisErr::IOError, e.what()};

    return {RedisErr::Unknown, e.what()};
}