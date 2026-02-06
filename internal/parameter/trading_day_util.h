//
// Created by wanghyu on 2025/8/7.
//

#ifndef AGORA_TRADING_DAY_UTIL_H
#define AGORA_TRADING_DAY_UTIL_H

#include "listen/Listener.h"
#include <unordered_map>
#include <vector>
#include <set>
#include <map>
#include <memory>
#include "var.h"

namespace agora {

struct TradingDayGroup {
    // 自然周分组: key=周日日期(YYYYMMDD), value=该周交易日列表
    std::unordered_map<int, std::vector<std::string>> weeks;

    // 月分组: key=年月(YYYYMM), value=该月交易日列表
    std::unordered_map<int, std::vector<std::string>> months;

    // 年分组: key=年(YYYY), value=该年交易日列表
    std::unordered_map<int, std::vector<std::string>> years;

    // 日期到周日ID的映射
    std::unordered_map<std::string, int> date_to_week_id;
};

class TradingDayUtil {
public:
    void LoadConfigAndListen();
    void LoadConfig();

    ///int 0:date在交易日历有查到 -1:没查到 -2:location参数错误 bool:true 是交易日 false:不是
    std::pair<int, bool> IsTradingDay(int location, const std::string& date);
    ///查询date日期所在自然周的第一个交易日
    std::string GetFirstTradingDayOfWeek(int location, const std::string& date) const;
    ///查询date日期所在自然周的最后一个交易日
    std::string GetLastTradingDayOfWeek(int location, const std::string& date) const;
    ///date是否所属周的第一个交易日
    bool IsFirstTradingDayOfWeek(int location, const std::string& date) const;
    ///date是否所属周的最后一个交易日
    bool IsLastTradingDayOfWeek(int location, const std::string& date) const;

    ///查询date所在日期月的第一个交易日
    std::string GetFirstTradingDayOfMonth(int location, const std::string& date) const;
    ///查询date所在日期月内的最后一个交易日
    std::string GetLastTradingDayOfMonth(int location, const std::string& date) const;
    ///date是否所属周的第一个交易日
    bool IsFirstTradingDayOfMonth(int location, const std::string& date) const;
    ///date是否所属周的最后一个交易日
    bool IsLastTradingDayOfMonth(int location, const std::string& date) const;

    ///查询date所在日期年的第一个交易日
    std::string GetFirstTradingDayOfYear(int location, const std::string& date) const;
    ///查询date所在日期月内的最后一个交易日
    std::string GetLastTradingDayOfYear(int location, const std::string& date) const;
    ///date是否所属周的第一个交易日
    bool IsFirstTradingDayOfYear(int location, const std::string& date) const;
    ///date是否所属周的最后一个交易日
    bool IsLastTradingDayOfYear(int location, const std::string& date) const;

    //
    static time_t convert_yyyymmdd_to_time_t(int yyyymmdd);
    // 给定日期的前n个自然日，yyyymmdd
    static std::string NDaysBeforeDate(std::string date, int n);
    //
    static std::string TodayDate();
private:
    void config_update(const std::string& data_id, const std::string& group, const std::string& new_config);
    bool update(const std::string& configContent);

    bool isValidDate(const std::string& dateStr) const;
    int calculateWeekId(int date) const;
    bool isLeapYear(int year) const;
    void buildGroup(TradingDayGroup& group, const std::unordered_map<std::string, bool>& trading_days) const;
    std::pair<int, int> calculateNaturalWeekRange(const std::string& date) const;
    int getWeekId(int location, const std::string& date) const;
private:
    std::vector<uint64_t> mainland_dates_;
    std::vector<uint64_t> hk_dates_;
    std::set<uint64_t> all_dates_;

    std::unordered_map<std::string, bool> main_land_trading_days_;
    std::unordered_map<std::string, bool> hk_trading_days_;

    TradingDayGroup mainland_group_;
    TradingDayGroup hk_group_;
};

}

#endif //AGORA_TRADING_DAY_UTIL_H
