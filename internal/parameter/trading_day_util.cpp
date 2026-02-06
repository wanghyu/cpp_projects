//
// Created by wanghyu on 2025/8/7.
//

#include "trading_day_util.h"
#include "var.h"
#include "util.h"
#include "nlohmann/json.hpp"
#include "nacos_manager.h"

using namespace agora;
using json = nlohmann::json;


void TradingDayUtil::LoadConfigAndListen() {
    auto configContent = Singleton<NacosManager>::Instance().getConfig(parameter::TRADING_DAY_DATA_ID,
                                                  parameter::GROUP_NAME);
    if(!update(configContent)) {
        exit(-1);
    }
    SYSLOG("[TradingDayUtil] Update config content success");

    auto callback = std::bind(&TradingDayUtil::config_update, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3);
    Singleton<NacosManager>::Instance().addListener(parameter::TRADING_DAY_DATA_ID,
                                                    parameter::GROUP_NAME,
                                                    callback);
}

void TradingDayUtil::LoadConfig() {
    auto configContent = Singleton<NacosManager>::Instance().getConfig(parameter::TRADING_DAY_DATA_ID, parameter::GROUP_NAME);
    if(!update(configContent)) {
        exit(-1);
    }
    SYSLOG("[TradingDayUtil] update success");
}

void TradingDayUtil::config_update(const std::string &data_id, const std::string &group,
                                   const std::string &content) {
    SYSLOG("[TradingDayUtil] config_update data_id:%s, group:%s, content:%s", data_id.c_str(), group.c_str(), content.c_str());
    if(!update(content)) {
        SYSLOGERROR("[TradingDayUtil] nacos update error");
        return;
    }
    SYSLOG("[TradingDayUtil] nacos update success");
}

bool TradingDayUtil::update(const std::string& configContent) {
    nlohmann::json tradingDayJson = json::parse(configContent);
    if(!tradingDayJson.contains("mainland") || !tradingDayJson.contains("hk")) {
        SYSLOGERROR("[TradingDayUtil] LoadFromNacos trading day config error");
        return false;
    }

    mainland_dates_.clear();
    hk_trading_days_.clear();
    all_dates_.clear();
    for (const auto& item : tradingDayJson["mainland"]) {
        mainland_dates_.push_back(item.get<uint64_t>());
        all_dates_.insert(item.get<uint64_t>());
    }
    for (const auto& item : tradingDayJson["hk"]) {
        hk_dates_.push_back(item.get<uint64_t>());
        all_dates_.insert(item.get<uint64_t>());
    }

    for(const auto& item : all_dates_) {
        auto itemStr = std::to_string(item);
        if(itemStr.size() != 9) {
            SYSLOGERROR("[TradingDayUtil] LoadFromNacos date format error, %d", item);
            return false;
        }
        auto dateStr = itemStr.substr(0, 8);
        auto boolStr = itemStr.substr(8, 1);
        if(boolStr != "0" && boolStr != "1") {
            SYSLOGERROR("[TradingDayUtil] LoadFromNacos date format error, %d", item);
            return false;
        }

        if(!isValidDate(dateStr)) {
            SYSLOGERROR("[TradingDayUtil] LoadFromNacos date format error, %d", item);
            return false;
        }
    }

    for(const auto& item : mainland_dates_) {
        auto itemStr = std::to_string(item);
        auto dateStr = itemStr.substr(0, 8);
        auto boolStr = itemStr.substr(8, 1);

        main_land_trading_days_.emplace(dateStr, boolStr == "1" ? true : false);
    }

    for(const auto& item : hk_dates_) {
        auto itemStr = std::to_string(item);
        auto dateStr = itemStr.substr(0, 8);
        auto boolStr = itemStr.substr(8, 1);

        hk_trading_days_.emplace(dateStr, boolStr == "1" ? true : false);
    }

    buildGroup(mainland_group_, main_land_trading_days_);
    buildGroup(hk_group_, hk_trading_days_);
    return true;
}

void TradingDayUtil::buildGroup(TradingDayGroup& group,
                                const std::unordered_map<std::string, bool>& trading_days) const
{
    group.weeks.clear();
    group.months.clear();
    group.years.clear();
    group.date_to_week_id.clear();

    std::unordered_map<int, std::vector<std::string>> weeks_by_monday;

    std::vector<std::string> trading_days_list;
    for (const auto& item : trading_days) {
        if (item.second) {
            trading_days_list.push_back(item.first);
        }
    }
    std::sort(trading_days_list.begin(), trading_days_list.end());

    // 按自然周分组
    for (const auto& date : trading_days_list) {
        int date_int = std::stoi(date);
        auto monday_sunday = calculateNaturalWeekRange(date);

        if (monday_sunday.first == -1 || monday_sunday.second == -1) continue;
        weeks_by_monday[monday_sunday.first].push_back(date);

        int month_key = date_int / 100; // YYYYMM
        group.months[month_key].push_back(date);

        int year_key = date_int / 10000; // YYYY
        group.years[year_key].push_back(date);
    }

    for (auto& item : weeks_by_monday) {
        auto sunday = calculateNaturalWeekRange(std::to_string(item.first)).second;
        std::sort(item.second.begin(), item.second.end());
        group.weeks[sunday] = item.second;

        for (const auto& date : item.second) {
            group.date_to_week_id[date] = sunday;
        }
    }

    for (auto& item : group.months) {
        std::sort(item.second.begin(), item.second.end());
    }
    for (auto& item : group.years) {
        std::sort(item.second.begin(), item.second.end());
    }
}

std::pair<int, bool> TradingDayUtil::IsTradingDay(int location, const std::string &date) {
    if(location == parameter::LOCATION_MAINLAND) {
        auto it = main_land_trading_days_.find(date);
        if(it != main_land_trading_days_.end()) {
            return {0, it->second};
        }
        return {-1, it->second};
    } else if(location == parameter::LOCATION_HK) {
        auto it = hk_trading_days_.find(date);
        if(it != hk_trading_days_.end()) {
            return {0, it->second};
        }
        return {-1, it->second};
    } else {
        return {-2, false};
    }
}

// 获取日期所在的周ID（周日日期）
int TradingDayUtil::getWeekId(int location, const std::string& date) const {
    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return -1;

    // 首先尝试从映射中获取
    auto it = group->date_to_week_id.find(date);
    if ( it != group->date_to_week_id.end()) {
        return it->second;
    }

    // 对于非交易日，计算其所在周的ID
    return calculateNaturalWeekRange(date).second;
}

std::string TradingDayUtil::GetFirstTradingDayOfWeek(int location, const std::string& date) const {
    int weekId = getWeekId(location, date);
    if (weekId == -1) return "";

    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return "";

    auto it = group->weeks.find(weekId);
    if ( it != group->weeks.end() && !it->second.empty()) {
        return it->second.front();
    }
    return "";
}

bool TradingDayUtil::IsFirstTradingDayOfWeek(int location, const std::string& date) const {
    return date == GetFirstTradingDayOfWeek(location, date);
}

std::string TradingDayUtil::GetLastTradingDayOfWeek(int location, const std::string& date) const {
    int weekId = getWeekId(location, date);
    if (weekId == -1) return "";

    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return "";

    auto it = group->weeks.find(weekId);
    if (it != group->weeks.end() && !it->second.empty()) {
        return it->second.back();
    }
    return "";
}

bool TradingDayUtil::IsLastTradingDayOfWeek(int location, const std::string& date) const {
    return date == GetLastTradingDayOfWeek(location, date);
}

std::string TradingDayUtil::GetFirstTradingDayOfMonth(int location, const std::string &date) const {
    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return "";

    auto month_key = std::stoi(date.substr(0, 6));
    auto it = group->months.find(month_key);
    if(it != group->months.end() && !it->second.empty()) {
        return it->second.front();
    }
    return "";
}

bool TradingDayUtil::IsFirstTradingDayOfMonth(int location, const std::string &date) const {
    return date == GetFirstTradingDayOfMonth(location, date);
}

std::string TradingDayUtil::GetLastTradingDayOfMonth(int location, const std::string &date) const {
    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return "";

    auto month_key = std::stoi(date.substr(0, 6));
    auto it = group->months.find(month_key);
    if(it != group->months.end() && !it->second.empty()) {
        return it->second.back();
    }
    return "";
}

bool TradingDayUtil::IsLastTradingDayOfMonth(int location, const std::string &date) const {
    return date == GetLastTradingDayOfMonth(location, date);
}

std::string TradingDayUtil::GetFirstTradingDayOfYear(int location, const std::string &date) const {
    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return "";

    auto year_key = std::stoi(date.substr(0, 4));
    auto it = group->years.find(year_key);
    if(it != group->years.end() && !it->second.empty()) {
        return it->second.front();
    }
    return "";
}

bool TradingDayUtil::IsFirstTradingDayOfYear(int location, const std::string &date) const {
    return date == GetFirstTradingDayOfYear(location, date);
}

std::string TradingDayUtil::GetLastTradingDayOfYear(int location, const std::string &date) const {
    const TradingDayGroup* group = nullptr;
    if (location == parameter::LOCATION_MAINLAND) group = &mainland_group_;
    else if (location == parameter::LOCATION_HK) group = &hk_group_;
    else return "";

    auto year_key = std::stoi(date.substr(0, 4));
    auto it = group->years.find(year_key);
    if(it != group->years.end() && !it->second.empty()) {
        return it->second.back();
    }
    return "";
}

bool TradingDayUtil::IsLastTradingDayOfYear(int location, const std::string &date) const {
    return date == GetLastTradingDayOfYear(location, date);
}

time_t TradingDayUtil::convert_yyyymmdd_to_time_t(int yyyymmdd) {
    // 提取年、月、日
    int year = yyyymmdd / 10000;
    int month = (yyyymmdd / 100) % 100;
    int day = yyyymmdd % 100;

    // 填充 struct tm 结构体
    struct tm tm_time = {0};
    tm_time.tm_year = year - 1900;  // tm_year 是从1900年开始的年数
    tm_time.tm_mon = month - 1;     // tm_mon 是从0开始的月份（0表示1月）
    tm_time.tm_mday = day;          // tm_mday 是月份中的日期

    // 使用 mktime 将 struct tm 转换为 time_t
    time_t time = mktime(&tm_time);

    return time;
}

// 给定日期的前n个自然日
std::string TradingDayUtil::NDaysBeforeDate(std::string date_str, int n) {
    uint32_t date = std::stoul(date_str);
    time_t date_ = convert_yyyymmdd_to_time_t(date);
    date_ -= 86400*n;
    tm t;
    localtime_r(&date_, &t);
    auto year = t.tm_year + 1900;
    auto month = t.tm_mon + 1;
    auto day = t.tm_mday;
    uint32_t res = year*10000 + month*100 + day;
    return std::to_string(res);
}

std::string TradingDayUtil::TodayDate() {
    time_t now = time(NULL);
    tm t;
    localtime_r(&now, &t);
    auto year = t.tm_year + 1900;
    auto month = t.tm_mon + 1;
    auto day = t.tm_mday;
    uint32_t date = year*10000 + month*100 + day;
    return std::to_string(date);
}

bool TradingDayUtil::isValidDate(const std::string& dateStr) const {
    if (dateStr.length() != 8) {
        return false;
    }

    for (char c : dateStr) {
        if (!std::isdigit(static_cast<unsigned char>(c))) {
            return false;
        }
    }

    int year = std::stoi(dateStr.substr(0, 4));
    int month = std::stoi(dateStr.substr(4, 2));
    int day = std::stoi(dateStr.substr(6, 2));

    if (year < 1900 || year > 9999) return false; // 合理年份范围
    if (month < 1 || month > 12) return false;

    const std::vector<int> daysInMonth = {
            31, 28, 31, 30, 31, 30,
            31, 31, 30, 31, 30, 31
    };

    int febDays = 28;
    if (isLeapYear(year)) {
        febDays = 29;
    }

    if (month == 2) {
        if (day < 1 || day > febDays) return false;
    } else {
        if (day < 1 || day > daysInMonth[month-1]) return false;
    }
    return true;
}

// 返回给定日期所在周的周一和周日日期（整数格式YYYYMMDD）
std::pair<int, int> TradingDayUtil::calculateNaturalWeekRange(const std::string& date) const {
    if (date.size() != 8) return {-1, -1};
    int year = std::stoi(date.substr(0, 4));
    int month = std::stoi(date.substr(4, 2));
    int day = std::stoi(date.substr(6, 2));

    struct tm timeinfo = {0};
    timeinfo.tm_year = year - 1900;
    timeinfo.tm_mon = month - 1;
    timeinfo.tm_mday = day;
    mktime(&timeinfo);

    // 计算周一日期
    int mondayOffset = (timeinfo.tm_wday == 0) ? -6 : 1 - timeinfo.tm_wday;
    tm monday = timeinfo;
    monday.tm_mday += mondayOffset;
    mktime(&monday);

    // 计算周日日期
    tm sunday = monday;
    sunday.tm_mday += 6;
    mktime(&sunday);

    int mondayInt = (monday.tm_year + 1900) * 10000 +
                    (monday.tm_mon + 1) * 100 +
                    monday.tm_mday;

    int sundayInt = (sunday.tm_year + 1900) * 10000 +
                    (sunday.tm_mon + 1) * 100 +
                    sunday.tm_mday;

    return {mondayInt, sundayInt};
}

int TradingDayUtil::calculateWeekId(int date) const {
    int year = date / 10000;
    int month = (date % 10000) / 100;
    int day = date % 100;

    // 计算年内天数
    int daysInMonth[] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (isLeapYear(year)) daysInMonth[2] = 29;

    int dayOfYear = day;
    for (int m = 1; m < month; ++m) {
        dayOfYear += daysInMonth[m];
    }

    // 计算星期几 (Zeller's congruence)
    int m = month;
    int y = year;
    if (m < 3) {
        m += 12;
        y -= 1;
    }
    int century = y / 100;
    y = y % 100;
    int weekday = (day + (13*(m+1))/5 + y + y/4 + century/4 + 5*century) % 7;
    weekday = (weekday + 5) % 7 + 1;  // 转换为ISO星期 (1=周一, 7=周日)

    // 基于周四的ISO周计算
    int thu_doy = dayOfYear + 4 - weekday;  // 找到本周四的年内天数
    int year_thu = year;

    // 处理跨年情况
    if (thu_doy < 1) {
        year_thu--;
        int prevDays = isLeapYear(year_thu) ? 366 : 365;
        thu_doy += prevDays;
    }
    else {
        int curDays = isLeapYear(year_thu) ? 366 : 365;
        if (thu_doy > curDays) {
            year_thu++;
            thu_doy -= curDays;
        }
    }

    // 计算周序号
    int week = (thu_doy + 6) / 7;
    return year_thu * 100 + week;
}

bool TradingDayUtil::isLeapYear(int year) const {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}