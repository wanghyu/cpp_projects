//
// Created by wanghyu on 2025/6/10.
//

#ifndef AGORA_REDISCONN_H
#define AGORA_REDISCONN_H

#include <sw/redis++/redis++.h>
#include <string>

#define REDIS_SINGLE      //单节点
//#define REDIS_SENTINEL   //哨兵模式
//#define REDIS_CLUSTER    //集群模式

namespace agora {

class RedisConn {
public:
    struct RedisConfig {
        std::string Host; //
        uint16_t Port;
        std::string User;
        std::string Password;
        int DB;
    };

    RedisConn() = default;
    ~RedisConn() = default;

    bool Init(const RedisConfig &);

    //接口
    bool set(const std::string &key, const std::string &value);
    std::pair<bool, std::string> get(const std::string& key);

    void hset(const std::string& key, const std::string& field, const std::string& value);
    std::pair<bool, std::string> hget(const std::string& key, const std::string& field);

    //批量写入设置
    void hmset(const std::string &key, const std::unordered_map<int, std::string> &items);
    void hmset(const std::string &key, const std::unordered_map<std::string, std::string> &items);
    //批量获取
    //这个效率高一点点，避免了一层转换
    void hmget(const std::string& key, const std::vector<std::string>& fields, std::vector<sw::redis::OptionalString>& out);
    //这个效率低一点点，多一层转换
    void hmget(const std::string& key, const std::vector<std::string>& fields, std::vector<std::pair<bool, std::string>>& out);

    bool hgetall(const std::string& key, std::unordered_map<std::string, std::string>& results);

    void del(const std::string& key);
    void del(const std::vector<std::string>& key);

    sw::redis::Redis* redis() const {
        return redis_single_.get();
    }


private:
#ifdef REDIS_SINGLE
    //sw::redis::Redis *redis_single_;
    std::unique_ptr<sw::redis::Redis> redis_single_;
#endif

#ifdef REDIS_CLUSTER
    sw::redis::RedisCluster redis_cluster_;
#endif

};
}

#endif //AGORA_REDISCONN_H
