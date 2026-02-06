//
// Created by wanghyu on 2026/1/22.
//

#include "publish_filter_conf.h"
#include "nacos_manager.h"
#include "util.h"
#include "var.h"

using namespace agora;

void PublishFilter::LoadConfig() {
    auto configContent = Singleton<NacosManager>::Instance().getConfig(parameter::PUBLISH_FILTER_DATA_ID,
                                                                       parameter::GROUP_NAME);
    if(!update(configContent)) {
        exit(-1);
    }
    SYSLOG("[PublishFilter] update success");
}

void PublishFilter::LoadConfigAndListen() {
    auto configContent = Singleton<NacosManager>::Instance().getConfig(parameter::PUBLISH_FILTER_DATA_ID,
                                                                       parameter::GROUP_NAME);
    if(!update(configContent)) {
        exit(-1);
    }
    SYSLOG("[PublishFilter] update config content success");

    auto callback = std::bind(&PublishFilter::config_update, this,
                              std::placeholders::_1,
                              std::placeholders::_2,
                              std::placeholders::_3);
    Singleton<NacosManager>::Instance().addListener(parameter::PUBLISH_FILTER_DATA_ID,
                                                    parameter::GROUP_NAME,
                                                    callback);
}

bool PublishFilter::shouldPush(const std::string& type, const std::string& market,
                               const std::string& code, const std::string& tag) {

    return !config_.shouldFilter(type, market, code, tag);
}

void PublishFilter::config_update(const std::string &data_id, const std::string &group, const std::string &new_config) {
    if(!update(new_config)) {
        SYSLOGERROR("[PublishFilter] config update fail");
        return;
    }
    SYSLOG("[PublishFilter] config update success");
}

bool PublishFilter::update(const std::string &content) {
    try {
        nlohmann::json j = nlohmann::json::parse(content);
        config_ = j.get<PublishFilterConf>();
        return true;
    } catch(nlohmann::json::exception& e) {
        SYSLOGERROR("[PublishFilter] update json exception:%s", e.what());
        return false;
    } catch(const std::exception& e) {
        SYSLOGERROR("[PublishFilter] update exception:%s", e.what());
        return false;
    }
}