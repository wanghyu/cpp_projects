//
// Created by wanghyu on 2026/1/19.
//

#ifndef AGORA_NACOS_MANAGER_H
#define AGORA_NACOS_MANAGER_H

#include "Nacos.h"
#include "Properties.h"
#include "config/ConfigService.h"
#include <string>
#include <functional>
#include <memory>
#include <unordered_map>
#include <mutex>
#include <atomic>
#include <vector>

namespace agora {

class NacosManager {
public:
    struct NacosConfig {
        std::string server_addr;
        std::string namespace_id;
        std::string user_name;
        std::string password;
    };

    NacosManager();
    ~NacosManager();

    bool isConnected() const {
        return is_connected_;
    }

    using ConfigChangeCallback = std::function<void(const std::string& data_id, const std::string& group, const std::string& content)>;

    NacosManager(const NacosManager&) = delete;
    NacosManager& operator=(const NacosManager&) = delete;

    bool Init(const NacosConfig& cfg);

    std::string getConfig(const std::string& data_id, const std::string& group, int64_t timeout_ms = 3000);

    bool publishConfig(const std::string& data_id, const std::string& group, const std::string& content);
    bool deleteConfig(const std::string& data_id, const std::string& group);

    int addListener(const std::string& data_id, const std::string& group, ConfigChangeCallback callback);
    bool removeListener(int listener_id);

    std::string get_last_error() const {
        return last_error_;
    }

private:
    class InternalListener;

    struct ListenerInfo {
        int id;
        std::string data_id;
        std::string group;
        ConfigChangeCallback callback;
        //std::shared_ptr<InternalListener> internal_listener; //会core掉, 需要传裸指针给nacos， nacos负责生命周期
        InternalListener* listener;
    };
    void shutdown();
    bool testConnection();
    int generateListenerId();
private:
    std::unique_ptr<nacos::ConfigService> config_service_;
    std::unordered_map<int, ListenerInfo> listener_;

    std::atomic<int> next_listener_id_ {0};
    std::string last_error_;

    std::mutex mtx_;
    bool is_initialized_ {false};
    bool is_connected_ {false};
    bool is_shutdown_ {false};

    NacosConfig config_;
};

}

#endif //AGORA_NACOS_MANAGER_H
