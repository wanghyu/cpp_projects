//
// Created by wanghyu on 2024/7/17.
//

#include "mssql.h"

using namespace agora;


int msg_handler(DBPROCESS *dbproc, DBINT msgno, int msgstate, int severity,
            char *msgtext, char *srvname, char *procname, int line)
{
    enum {changed_database = 5701, changed_language = 5703 };

    if (msgno == changed_database || msgno == changed_language)
        return 0;

    if (msgno > 0) {
        SYSLOGERROR("[MSSql] msg_handler, Msg %ld, Level %d, State %d", (long) msgno, severity, msgstate);
        SYSLOGERROR("[MSSql] msg_handler srvname:%s, Procedure:%s, Line:%d"
                 , srvname, procname, line);
    }
    SYSLOGERROR("[MSSql] msg_handler msgtext:%s, severity:%d", msgtext, severity);
    return 0;
}

int err_handler(DBPROCESS * dbproc, int severity, int dberr, int oserr,
            char *dberrstr, char *oserrstr)
{
    if (dberr) {
        SYSLOGERROR("[MSSql] err_handler Msg:%d, Level:%d, dberrstr:%s-%s-%d", dberr, severity, dberrstr, oserrstr, oserr);
    } else {
        SYSLOGERROR("[MSSql] err_handler DB-LIBRARY error:%s", dberrstr);
    }
    return INT_CANCEL;
}


MssqlBase::~MssqlBase() {
    Close();
}

bool MssqlBase::Init(const Config& cfg) {
    cfg_ = cfg;

    if(dbinit() == FAIL) {
        SYSLOGERROR("[MssqlBase] Connect dbinit error");
        return false;
    }
    dbmsghandle(msg_handler);
    dberrhandle(err_handler);

    LOGINREC* loginrec = dblogin();
    if(loginrec == nullptr) {
        SYSLOGERROR("[MssqlBase] Connect dblogin error");
    }

    //设置用户和密码
    DBSETLUSER(loginrec, cfg.user.c_str());
    DBSETLPWD(loginrec, cfg.passwd.c_str());
    DBSETLCHARSET(loginrec, "utf8");

    dbprocess_ = dbopen(loginrec, cfg.server.c_str());
    if(dbprocess_ == nullptr)
    {
        SYSLOGERROR("[MssqlBase] open database error!");
        return false;
    }

    if(dbuse(dbprocess_, cfg.db.c_str()) == FAIL)
    {
        SYSLOGERROR("[MssqlBase] use db error!");
        Close();
        return false;
    }
    //增加析构
    dbloginfree(loginrec);
    return true;
}

bool MssqlBase::Reconnect() {
    Close();
    return Init(cfg_);
}

void MssqlBase::Close() {
    if(dbprocess_){
        dbclose(dbprocess_);
        dbprocess_ = nullptr;
    }
}

bool MssqlBase::ExecImp(const char *cmd) {
    if(!dbprocess_ || dbdead(dbprocess_)) {
        SYSLOG("[MssqlBase] mssql dead, reconnecting...");
        if(!Reconnect()) {
            SYSLOGERROR("[MssqlBase] mssql dead, reconnect fail");
            return false;
        }
    }

    //初始化检查
    if(dbcmd(dbprocess_, cmd) != SUCCEED) {
        SYSLOGERROR("[MssqlBase] dbcmd error! sql:%s", cmd);
        return false;
    }

    //执行sql
    if(dbsqlexec(dbprocess_) != SUCCEED) {
        SYSLOGERROR("[MssqlBase] exec error! sql:%s", cmd);
        return false;
    }
    return true;
}

bool MssqlBase::SetCharset(const char* str) {
    return true;
}