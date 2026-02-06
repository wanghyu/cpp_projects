//
// Created by wanghyu on 2024/7/17.
//

#ifndef MSSQL_H
#define MSSQL_H

#include <sqldb.h>
#include <string>
#include "logger.h"

namespace agora {

class MssqlBase {
public:
    using this_type = MssqlBase;
    struct Config {
        std::string user;
        std::string passwd;
        std::string server;
        std::string db;
    };
public:
    MssqlBase() = default;
    virtual ~MssqlBase();

    MssqlBase(const MssqlBase&) = delete;
    MssqlBase& operator=(const MssqlBase&) = delete;

    bool Init(const Config& cfg);
    bool Reconnect();

    void Close();
//protected:
    bool ExecImp(const char* cmd);

    bool SetCharset(const char* str);
  
protected:
    //FreeTDS¾ä±ú
    DBPROCESS* dbprocess_ = nullptr;
    Config cfg_;
};

} //namespace agora end

#endif //MSSQL_H