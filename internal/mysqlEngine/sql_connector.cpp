//
// Created by wanghyu on 2025/8/14.
//

#include "sql_connector.h"
using namespace agora;


/// Transaction
SQLConnector::Transaction::Transaction(SQLConnector::ConnectionPool::Guard&& guard)
    : guard_(std::move(guard)), commited_(false), roll_back_(false) {
    guard_.get()->setAutoCommit(false);
}

SQLConnector::Transaction::~Transaction() {
    if(!commited_ && !roll_back_) {
        try {
            guard_.get()->rollback();
        } catch (...) {

        }
    }
}

void SQLConnector::Transaction::commit() {
    guard_.get()->commit();
    commited_ = true;
}

void SQLConnector::Transaction::rollback() {
    guard_.get()->rollback();
    roll_back_ = true;
}

SQLConnector::Transaction SQLConnector::beginTransaction() {
    auto guard = pool_->acquire();
    return Transaction(std::move(guard));
}

SQLConnector::Transaction::Transaction(agora::SQLConnector::Transaction &&other) noexcept
    : guard_(std::move(other.guard_)), commited_(other.commited_), roll_back_(other.roll_back_) {
    other.commited_ = true;
    other.roll_back_ = true;
}


/// ConnectionPool
SQLConnector::ConnectionPool::ConnectionPool(const SQLConnector::Config& cfg)
    : cfg_(cfg), driver_(sql::mysql::get_driver_instance()) {

    std::lock_guard<std::mutex> lock(mutex_);
    connections_.clear();
    for(int i = 0; i < cfg_.PoolSize; ++i) {
        connections_.push_back(create_connection());
    }
}

SQLConnector::ConnectionPool::~ConnectionPool() {
    std::lock_guard<std::mutex> lock(mutex_);
    connections_.clear();
}

SQLConnector::ConnectionPool::Guard SQLConnector::ConnectionPool::acquire() {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait(lock, [&] {
        return !connections_.empty();
    });

    auto uPtr = std::move(connections_.front());
    connections_.pop_front();
    lock.unlock();

    if(!isConnectionValid(uPtr.get())) {
        SYSLOGERROR("[SQLConnector] invalid conn found!!!");
        uPtr = create_connection();
    }
    return Guard(this, std::move(uPtr));
}

void SQLConnector::ConnectionPool::release(std::unique_ptr<sql::Connection>&& conn) {
    if(!conn) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if(!isConnectionValid(conn.get()))
    {
        conn->close();
        conn.reset();
        conn = create_connection();
    }
    connections_.push_back(std::move(conn));
    cv_.notify_one();
}

std::unique_ptr<sql::Connection> SQLConnector::ConnectionPool::create_connection() {
    std::unique_ptr<sql::Connection> conn(driver_->connect(cfg_.Host, cfg_.User, cfg_.Password));
    conn->setSchema(cfg_.Database);
    conn->setAutoCommit(false);
    return conn;
}

bool SQLConnector::ConnectionPool::isConnectionValid(sql::Connection* conn) const {
    try {
        if(!conn) return false;

        //conn->prepareStatement("SELECT 1");
        return conn->isValid();
    } catch(...) {
        return false;
    }
}

/// Guard
SQLConnector::ConnectionPool::Guard::Guard(ConnectionPool* pool, std::unique_ptr<sql::Connection>&& conn)
    : pool_(pool), conn_(std::move(conn)){
}

SQLConnector::ConnectionPool::Guard::Guard(Guard&& other)  noexcept
    : pool_(other.pool_), conn_(std::move(other.conn_)) {
    other.pool_ = nullptr;
}

SQLConnector::ConnectionPool::Guard& SQLConnector::ConnectionPool::Guard::operator=(Guard&& other) noexcept {
    if(this != &other) {
        release();
        pool_ = other.pool_;
        conn_ = std::move(other.conn_);
        other.pool_ = nullptr;
    }
    return *this;
}

void SQLConnector::Init(const Config &cfg) {
    pool_ = std::unique_ptr<ConnectionPool>(new ConnectionPool(cfg));
}


