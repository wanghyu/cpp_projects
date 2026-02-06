//
// Created by wanghyu on 2025/6/10.
//

#include "redisConn.h"
#include "sw/redis++/connection.h"
#include "sw/redis++/connection_pool.h"
#include "logger.h"

using namespace agora;
using namespace sw::redis;

bool RedisConn::Init(const RedisConfig& config) {
#ifdef REDIS_SINGLE
    ConnectionOptions connectionOptions;
    connectionOptions.host = config.Host;
    connectionOptions.port = config.Port;
    //connectionOptions.user = config.User;
    connectionOptions.password = config.Password;
    connectionOptions.db = config.DB;

    ConnectionPoolOptions pool_options;
    pool_options.size = 6;
    pool_options.wait_timeout = std::chrono::milliseconds(100);

    try {
        auto tmp = std::unique_ptr<sw::redis::Redis>(new Redis(connectionOptions, pool_options));
        tmp->ping();
        redis_single_ = std::move(tmp);

    } catch (const ReplyError &err) {
        SYSLOGERROR("[RedisConn] Init ReplyError%s",err.what());
        return false ;
    }catch (const TimeoutError &err) {
        SYSLOGERROR("[RedisConn] Init TimeoutError%s",err.what());
        return false ;
    }catch (const ClosedError &err) {
        SYSLOGERROR("[RedisConn] Init ClosedError%s",err.what());
        return false ;
    }catch (const IoError &err) {
        SYSLOGERROR("[RedisConn] Init IoError%s",err.what());
        return false ;
    }catch (const Error &err) {
        SYSLOGERROR("[RedisConn] Init error:%s",err.what());
        return false ;
    }
#endif
    //SYSLOGERROR("[RedisConn] Redis:%s:%d connect success", config.Host.c_str(), config.Port);
    return true;
}

bool RedisConn::set(const std::string& key, const std::string& value) {
    try {
        return redis_single_->set(key, value);
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] set error:%s", e.what());
        return false;
    }
}

std::pair<bool, std::string> RedisConn::get(const std::string& key) {
    try {
        auto res =  redis_single_->get(key);
        return {bool(res), res.value()};
    }catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] get error:%s", e.what());
        return {false, ""};
    }
}

//≈˙¡ø…Ë÷√
void RedisConn::hmset(const std::string &key, const std::unordered_map<int, std::string> &items) {
    try {
        redis_single_->hmset(key, items.begin(), items.end());
    } catch(std::exception& e) {
        SYSLOGERROR("[RedisConn] hmset error:%s", e.what());
    }
}

void RedisConn::hmset(const std::string &key, const std::unordered_map<std::string, std::string> &items) {
    try {
        redis_single_->hmset(key, items.begin(), items.end());
    } catch(std::exception& e) {
        SYSLOGERROR("[RedisConn] hmset error:%s", e.what());
    }
}

void RedisConn::hset(const std::string& key, const std::string& field, const std::string& value) {
    try {
        redis_single_->hset(key, field, value);
    } catch(std::exception& e) {
        SYSLOGERROR("[RedisConn] hset error:%s", e.what());
    }
}

std::pair<bool, std::string> RedisConn::hget(const std::string& key, const std::string& field) {
    try {
        auto res = redis_single_->hget(key, field);
        return {bool(res), res.value()};
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] hget error:%s", e.what());
    }
    return {false, ""};
}

void RedisConn::hmget(const std::string& key, const std::vector<std::string>& fields, std::vector<sw::redis::OptionalString >& out) {
    try {
        redis_single_->hmget(key, fields.begin(), fields.end(), std::back_inserter(out));
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] hmget error:%s", e.what());
    }
}

void RedisConn::hmget(const std::string& key, const std::vector<std::string>& fields, std::vector<std::pair<bool, std::string>>& out) {
    try {
        std::vector<OptionalString> res;
        redis_single_->hmget(key, fields.begin(), fields.end(), std::back_inserter(res));
        for(const auto& os : res) {
            out.emplace_back(bool(os), os.value());
        }
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] hmget pair error:%s", e.what());
    }
}

void RedisConn::del(const std::string& key) {
    try {
        redis_single_->del(key);
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] del error:%s", e.what());
    }
}

void RedisConn::del(const std::vector<std::string>& key) {
    try {
        redis_single_->del(key.begin(), key.end());
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] del vector error:%s", e.what());
    }
}

bool RedisConn::hgetall(const std::string& key, std::unordered_map<std::string, std::string>& results) {
    try {
        redis_single_->hgetall(key, std::inserter(results, results.end()));
    } catch (std::exception& e) {
        SYSLOGERROR("[RedisConn] del vector error:%s", e.what());
        return false;
    }
    return true;
}