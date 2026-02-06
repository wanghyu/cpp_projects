//
// Created by wanghyu on 2026/1/22.
//

#ifndef AGORA_NACOS_CONFIG_H
#define AGORA_NACOS_CONFIG_H

#include <string>
#include <unordered_set>
#include "nlohmann/json.hpp"

namespace agora {

struct TagFilter {
    bool enabled = false;
    std::vector<std::string> excluded_tags;

    std::unordered_set<std::string> excluded_tags_cache;

    static TagFilter merge(const TagFilter& global, const TagFilter& sub) {
        TagFilter result;
        result.enabled = global.enabled || sub.enabled;

        if(result.enabled) {
            std::unordered_set<std::string> tag_set;

            if(global.enabled) {
                for(const auto& tag : global.excluded_tags) {
                    tag_set.insert(tag);
                }
            }

            if(sub.enabled) {
                for(const auto& tag : sub.excluded_tags) {
                    tag_set.insert(tag);
                }
            }

            result.excluded_tags.assign(tag_set.begin(), tag_set.end());
        }
        return result;
    }

    void buildCache() {
        excluded_tags_cache.clear();
        for(const auto& tag : excluded_tags) {
            excluded_tags_cache.insert(tag);
        }
    }

    bool isTagExcluded(const std::string& tag) const {
        return enabled && excluded_tags_cache.find(tag) != excluded_tags_cache.end();
    }
};

struct MarketFilter {
    bool enabled = false;
    std::vector<std::string> excluded_markets;

    std::unordered_set<std::string> excluded_markets_cache;

    static MarketFilter merge(const MarketFilter& global, const MarketFilter& sub) {
        MarketFilter result;
        result.enabled = global.enabled || sub.enabled;

        if (result.enabled) {
            // 合并排除市场，去重
            std::unordered_set<std::string> market_set;

            if (global.enabled) {
                for (const auto& market : global.excluded_markets) {
                    market_set.insert(market);
                }
            }

            if (sub.enabled) {
                for (const auto& market : sub.excluded_markets) {
                    market_set.insert(market);
                }
            }

            result.excluded_markets.assign(market_set.begin(), market_set.end());
        }
        return result;
    }

    void buildCache() {
        for(const auto& market : excluded_markets) {
            excluded_markets_cache.insert(market);
        }
    }

    bool isMarketExcluded(const std::string& market) const {
        return enabled && excluded_markets_cache.find(market) != excluded_markets_cache.end();
    }
};

struct Blacklist {
    bool enabled = false;
    std::vector<std::string> codes;

    std::unordered_set<std::string> codes_cache;

    static Blacklist merge(const Blacklist& global, const Blacklist& sub) {
        Blacklist result;
        result.enabled = global.enabled || sub.enabled;

        if (result.enabled) {
            std::unordered_set<std::string> code_set;

            if (global.enabled) {
                for (const auto& code : global.codes) {
                    code_set.insert(code);
                }
            }

            if (sub.enabled) {
                for (const auto& code : sub.codes) {
                    code_set.insert(code);
                }
            }

            result.codes.assign(code_set.begin(), code_set.end());
        }
        return result;
    }

    void buildCache() {
        for(const auto& code : codes) {
            codes_cache.insert(code);
        }
    }

    bool isCodeBlacklist(const std::string& code) const {
        return enabled && codes_cache.find(code) != codes_cache.end();
    }
};

struct GlobalFilter {
    TagFilter tag_filter;
    MarketFilter market_filter;
    Blacklist black_list;
};

struct SubFilter {
    std::string type;
    bool enabled = false;
    TagFilter tag_filter;
    MarketFilter market_filter;
    Blacklist blacklist;

    SubFilter mergeWithGlobal(const GlobalFilter& global) const {
        SubFilter result = *this;

        result.tag_filter = TagFilter::merge(global.tag_filter, this->tag_filter);
        result.market_filter = MarketFilter::merge(global.market_filter, this->market_filter);
        result.blacklist = Blacklist::merge(global.black_list, this->blacklist);

        return result;
    }

    bool shouldFilter(const std::string& market, const std::string& code,
                      const std::string& tag) const {
        if(!enabled) {
            return false;
        }

        if(market_filter.isMarketExcluded(market)) {
            printf("MarketExcluded\n");
            return true;
        }

        if(tag_filter.isTagExcluded(tag)) {
            printf("TagExcluded\n");
            return true;
        }

        if(blacklist.isCodeBlacklist(code)) {
            printf("Blacklist\n");
            return true;
        }
        return false;
    }

    void buildCache() {
        tag_filter.buildCache();
        market_filter.buildCache();
        blacklist.buildCache();
    }
};

struct PublishFilterConf {
    bool enable_push = false;
    GlobalFilter global_filter;
    std::vector<SubFilter> sub_filters;

    std::vector<SubFilter> merged_sub_filters;
    std::unordered_map<std::string, SubFilter> type_to_filter_map;


    void init() {
        merged_sub_filters.clear();
        for(const auto& sub : sub_filters) {
            if(sub.enabled)
            {
                SubFilter merged = sub.mergeWithGlobal(global_filter);
                merged.buildCache();
                merged_sub_filters.push_back(merged);
            }
        }

        buildCache();
    }

    void buildCache() {
        type_to_filter_map.clear();
        for(const auto& sub : merged_sub_filters) {
            type_to_filter_map[sub.type] = sub;
        }
    }

    const SubFilter* getFilterByType(const std::string& type) const {
        auto it = type_to_filter_map.find(type);
        if(it != type_to_filter_map.end()) {
            return &(it->second);
        }
        return nullptr;
    }

    //是否应该被过滤掉
    bool shouldFilter(const std::string& type,
                      const std::string& market,
                      const std::string& code,
                      const std::string& tag) const {
        if(!enable_push) {
            return true;
        }
        const SubFilter* filter = getFilterByType(type);
        if(!filter) {
            return false;
        }

        return filter->shouldFilter(market, code, tag);
    }
};

inline void from_json(const nlohmann::json& j, TagFilter& tf) {
    if(j.contains("enabled")) {
        tf.enabled = j["enabled"].get<bool>();
    }

    if(j.contains("excluded_tags")) {
        tf.excluded_tags = j["excluded_tags"].get<std::vector<std::string>>();
    }
}

inline void from_json(const nlohmann::json& j, MarketFilter& mf) {
    if(j.contains("enabled")) {
        mf.enabled = j["enabled"].get<bool>();
    }

    if(j.contains("excluded_markets")) {
        mf.excluded_markets = j["excluded_markets"].get<std::vector<std::string>>();
    }
}

inline void from_json(const nlohmann::json& j, Blacklist& bl) {
    if(j.contains("enabled")) {
        bl.enabled = j["enabled"].get<bool>();
    }

    if(j.contains("codes")) {
        bl.codes = j["codes"].get<std::vector<std::string>>();
    }
}

inline void from_json(const nlohmann::json& j, GlobalFilter& gf) {
    if(j.contains("tag_filter")) {
        gf.tag_filter = j["tag_filter"].get<TagFilter>();
    }

    if(j.contains("market_filter")) {
        gf.market_filter = j["market_filter"].get<MarketFilter>();
    }

    if(j.contains("blacklist")) {
        gf.black_list = j["blacklist"].get<Blacklist>();
    }
}

inline void from_json(const nlohmann::json& j, SubFilter& sf) {
    if (j.contains("type")) {
        sf.type = j["type"].get<std::string>();
    }
    if (j.contains("enabled")) {
        sf.enabled = j["enabled"].get<bool>();
    }
    if (j.contains("tag_filter")) {
        sf.tag_filter = j["tag_filter"].get<TagFilter>();
    }
    if (j.contains("market_filter")) {
        sf.market_filter = j["market_filter"].get<MarketFilter>();
    }
    if (j.contains("blacklist")) {
        sf.blacklist = j["blacklist"].get<Blacklist>();
    }
}

inline void from_json(const nlohmann::json& j, PublishFilterConf& pc) {
    if (j.contains("enable_push")) {
        pc.enable_push = j["enable_push"].get<bool>();
    }
    if (j.contains("global_filter")) {
        pc.global_filter = j["global_filter"].get<GlobalFilter>();
    }
    if (j.contains("sub_filter")) {
        pc.sub_filters = j["sub_filter"].get<std::vector<SubFilter>>();
    }

    pc.init();
}

class PublishFilter {
public:
    void LoadConfigAndListen();
    void LoadConfig();

    bool shouldPush(const std::string& type, const std::string& market,
                    const std::string& code, const std::string& tag);

private:
    void config_update(const std::string& data_id, const std::string& group, const std::string& new_config);
    bool update(const std::string& content);
private:
    PublishFilterConf config_;
};




}

#endif //AGORA_NACOS_CONFIG_H
