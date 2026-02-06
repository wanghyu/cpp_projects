//
// Created by wanghyu on 2026/1/19.
//

#include "nacos_manager.h"
#include "memory"
#include "Nacos.h"
#include "constant/ConfigConstant.h"
#include "factory/NacosFactoryFactory.h"
#include "listen/Listener.h"
#include "constant/PropertyKeyConst.h"
#include "logger.h"

using namespace agora;

class NacosManager::InternalListener : public nacos::Listener {
public:
    InternalListener(const std::string& data_id, const std::string& group,  NacosManager::ConfigChangeCallback callback)
    : data_id_(data_id), group(group), callback_(std::move(callback)), enabled_(true) {
    }

    void disable() {
        enabled_.store(false, std::memory_order_release);
    }

    void receiveConfigInfo(const NacosString &configInfo) override {
        if(!enabled_.load(std::memory_order_acquire)) {
            return;
        }

        try {
            if(callback_) {
                callback_(data_id_, group, configInfo);
            }

        }catch(const std::exception& e) {
            SYSLOG("[Nacos] InternalListener receiveConfigInfo error, %s", e.what());
        }
    }

private:
    std::string data_id_;
    std::string group;
    NacosManager::ConfigChangeCallback callback_;
    std::atomic<bool> enabled_;
};


NacosManager::NacosManager() {

}

NacosManager::~NacosManager() {
    shutdown();
}

bool NacosManager::Init(const agora::NacosManager::NacosConfig &cfg) {
    std::lock_guard<std::mutex> lock(mtx_);
    if(is_initialized_) {
        return false;
    }

    try {
        config_ = cfg;

        nacos::Properties props;
        props[nacos::PropertyKeyConst::SERVER_ADDR] = cfg.server_addr;
        props[nacos::PropertyKeyConst::NAMESPACE] = cfg.namespace_id;
        props[nacos::PropertyKeyConst::AUTH_USERNAME] = cfg.user_name;
        props[nacos::PropertyKeyConst::AUTH_PASSWORD] = cfg.password;

        nacos::INacosServiceFactory* factory = nacos::NacosFactoryFactory::getNacosFactory(props);
        config_service_.reset(factory->CreateConfigService());

        if(!testConnection()) {
            return false;
        }
        is_initialized_ = true;
        is_connected_ = true;
        return true;
    } catch (const nacos::NacosException& e) {
        SYSLOGERROR("[Nacos] Init NacosException error:%s", e.what());
    } catch(const std::exception& e) {
        SYSLOGERROR("[Nacos] Init exception error:%s", e.what());
    }

    is_initialized_ = false;
    is_connected_=  false;
    return false;
}

void NacosManager::shutdown() {
    std::lock_guard<std::mutex> lock(mtx_);

    if(is_shutdown_) return;
    is_shutdown_ = true;

    try {
        for (auto &kv: listener_) {
            config_service_->removeListener(kv.second.data_id, kv.second.group, kv.second.listener);
        }
    } catch(...){}
    listener_.clear();

    std::this_thread::sleep_for(std::chrono::seconds(1));

    is_initialized_ = false;
    is_connected_ = false;
    config_service_.reset();
    last_error_.clear();
}

std::string NacosManager::getConfig(const std::string &data_id, const std::string &group, int64_t timeout_ms) {
    std::lock_guard<std::mutex> lock(mtx_);

    if(!is_initialized_ || !is_connected_) {
        last_error_ = "nacos not initialized";
        return "";
    }

    if(data_id.empty()) {
        last_error_ = "data id is empty";
        return "";
    }

    try {
        NacosString content = config_service_->getConfig(data_id, group, timeout_ms);
        last_error_ = "";
        return content;
    } catch(const nacos::NacosException& e) {
        last_error_ = std::string("NacosException ") + e.what();
        return "";
    } catch(const std::exception& e) {
        last_error_ = std::string("exception ") + e.what();
        return "";
    }
}

bool NacosManager::publishConfig(const std::string &data_id, const std::string &group, const std::string &content) {
    std::lock_guard<std::mutex> lock(mtx_);

    if(!is_initialized_ || !is_connected_) {
        last_error_ = "nacos not initialized";
        return false;
    }

    if(data_id.empty()) {
        last_error_ = "data id is empty";
        return false;
    }

    try {
        bool result = config_service_->publishConfig(data_id, group, content);
        if(!result) {
            last_error_ = "publish config failed";
        } else {
            last_error_ = "";
        }
        return result;
    } catch(const nacos::NacosException& e) {
        last_error_ = std::string("publish config failed, NacosException ") + e.what();
    } catch(std::exception& e) {
        last_error_ = std::string("publish config failed, exception ") + e.what();
    }
    return false;
}

bool NacosManager::deleteConfig(const std::string &data_id, const std::string &group) {
    std::lock_guard<std::mutex> lock(mtx_);

    if(!is_initialized_ || !is_connected_) {
        last_error_ = "nacos not initialized";
        return false;
    }

    try {
        bool result = config_service_->removeConfig(data_id, group);
        if(!result) {
            last_error_ = "remove config failed";
        } else {
            last_error_ = "";
        }
        return result;
    } catch(const nacos::NacosException& e) {
        last_error_ = std::string("remove config failed, NacosException ") + e.what();
    } catch(std::exception& e) {
        last_error_ = std::string("remove config failed, exception ") + e.what();
    }
    return false;
}

int NacosManager::addListener(const std::string &data_id, const std::string &group,
                              agora::NacosManager::ConfigChangeCallback callback) {
    std::lock_guard<std::mutex> lock(mtx_);

    if(!is_initialized_ || !is_connected_) {
        last_error_ = "nacos not initialized";
        return false;
    }

    if(data_id.empty() || !callback) {
        last_error_ = "data id emptry or callback is null";
        return false;
    }

    try {
        int listener_id = generateListenerId();

            auto* listener = new InternalListener(data_id, group, callback);
            config_service_->addListener(data_id, group, listener);

            listener_[listener_id] = {
                    listener_id,
                    data_id,
                    group,
                    callback,
                    listener,
            };

        SYSLOG("[Nacos] addListener id:%d, [%s][%s] success", listener_id, data_id.c_str(), group.c_str());
        last_error_ = "";
        return listener_id;
    } catch(const nacos::NacosException& e) {
        last_error_ = std::string("addListener failed, NacosException ") + e.what();
    } catch(std::exception& e) {
        last_error_ = std::string("addListener failed, exception ") + e.what();
    }
    return -1;
}

bool NacosManager::removeListener(int listener_id) {
    std::lock_guard<std::mutex> lock(mtx_);

    if(!is_initialized_ || !is_connected_) {
        last_error_ = "nacos not initialized";
        return false;
    }

    auto it= listener_.find(listener_id);
    if(it == listener_.end()) {
        last_error_ = std::string("listener_id:") + std::to_string(listener_id) + " not exist";
        return false;
    }

    //it->second.internal_listener->disable();

    ListenerInfo& info = it->second;
    try {
        if(info.listener) {
            info.listener->disable();
        }
        config_service_->removeListener(info.data_id, info.group, info.listener);
        listener_.erase(it);
        last_error_.clear();
        return true;

    } catch(const nacos::NacosException& e) {
        last_error_ = std::string("remove listener failed,") + e.what();
        SYSLOGERROR("[Nacos] remove listener failed, %s", e.what());
        return false;
    } catch(const std::exception& e) {
        last_error_ = std::string("remove listener failed,") + e.what();
        SYSLOGERROR("[Nacos] remove listener failed, %s", e.what());
        return false;
    }
}

bool NacosManager::testConnection() {
    if(!config_service_) {
        return false;
    }

    try {
        auto now = std::chrono::system_clock::now();
        auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();

        std::string test_data_id = "nacos.test." + std::to_string(timestamp);
        std::string test_content = "test content from agora server [NacosManager]";

        bool publish_ok = config_service_->publishConfig(test_data_id, "DEFAULT_GROUP", test_content);
        if(publish_ok) {
            bool delete_ok = config_service_->removeConfig(test_data_id, "DEFAULT_GROUP");

            if(delete_ok) {
                SYSLOG("[Nacos] connection test success with read-write permission");
                return true;
            } else {
                SYSLOG("[Nacos] connection success, but no delete permission");
                return false;
            }
        } else {
            std::string server_config = config_service_->getConfig("nacos-config-test", "DEFAULT_GROUP", 3000);
            if(!server_config.empty()) {
                SYSLOG("[Nacos] connection test success(read only)");
                return true;
            }
            return false;
        }
    } catch(const nacos::NacosException& e) {
        SYSLOGERROR("[Nacos] connection test failed, err:%s", e.what());
        return false;
    }
}

int NacosManager::generateListenerId() {
    return ++next_listener_id_;
}