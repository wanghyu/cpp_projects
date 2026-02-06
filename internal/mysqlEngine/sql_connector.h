//
// Created by wanghyu on 2025/8/14.
// 重构mysql对象，将数据和接口分离
//

#ifndef AGORA_SQL_CONNECTOR_H
#define AGORA_SQL_CONNECTOR_H

#include <jdbc/mysql_driver.h>
#include <jdbc/cppconn/resultset.h>
#include <jdbc/cppconn/prepared_statement.h>
#include <vector>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <sstream>
#include <logger.h>

namespace agora {

class SQLConnector {
public:
    struct Config {
        std::string Host;
        std::string User;
        std::string Password;
        std::string Database;
        int PoolSize = 5;
    };


    void Init(const Config& cfg);
    ~SQLConnector() = default;

    /*
     * 以下都是简单模式，内部自动事务
     */
    template<typename Result>
    bool query(const std::string& sql,
           const std::function<void(sql::PreparedStatement*)>& binder,
           const std::function<Result(sql::ResultSet*)>& mapper,
           std::vector<Result>& results);

    template<typename Record>
    int execute(const std::string& sql, const Record& record);

    template<typename Record>
    bool batchInsert(const std::string& table,
                     const std::vector<Record>& items,
                     const std::vector<std::string>& columns,
                     const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                     size_t batch_size = 5000);

    template<typename Record>
    bool batchInsertPtr(const std::string& table,
                     const std::vector<std::shared_ptr<Record>>& items,
                     const std::vector<std::string>& columns,
                     const std::function<std::vector<std::string>(const std::shared_ptr<Record>&)>& value_extractor,
                     size_t batch_size = 5000);

    template<typename Record>
    bool batchInsertPtr(const std::string& table,
                        const std::vector<std::unique_ptr<Record>>& items,
                        const std::vector<std::string>& columns,
                        const std::function<std::vector<std::string>(const std::unique_ptr<Record>&)>& value_extractor,
                        size_t batch_size = 5000);


    template<typename Record>
    bool batchInsertOrUpdate(const std::string& table,
                            const std::vector<Record>& items,
                            const std::vector<std::string>& columns,
                            const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                            const std::vector<std::string>& key_columns,
                            const std::vector<std::string>& update_columns = {},
                            size_t batch_size = 5000);

    template<typename Record>
    bool batchInsertOrUpdatePtr(const std::string& table,
                             const std::vector<std::shared_ptr<Record>>& items,
                             const std::vector<std::string>& columns,
                             const std::function<std::vector<std::string>(const std::shared_ptr<Record>&)>& value_extractor,
                             const std::vector<std::string>& key_columns,
                             const std::vector<std::string>& update_columns = {},
                             size_t batch_size = 5000);

    template<typename Record>
    bool batchInsertOrUpdatePtr(const std::string& table,
                                const std::vector<std::unique_ptr<Record>>& items,
                                const std::vector<std::string>& columns,
                                const std::function<std::vector<std::string>(const std::unique_ptr<Record>&)>& value_extractor,
                                const std::vector<std::string>& key_columns,
                                const std::vector<std::string>& update_columns = {},
                                size_t batch_size = 5000);

private:
    class ConnectionPool {
    public:
        explicit ConnectionPool(const Config& cfg);
        ~ConnectionPool();

        class Guard {
        public:
            Guard(ConnectionPool* pool, std::unique_ptr<sql::Connection>&& conn);
            Guard(Guard&& other)  noexcept;
            Guard& operator=(Guard&& other) noexcept;
            Guard(const Guard&) = delete;
            Guard& operator=(const Guard&) = delete;
            ~Guard() { release(); }

            sql::Connection* get() const { return conn_.get(); }
        private:
            void release() {
                if(pool_ && conn_) pool_->release(std::move(conn_));
            }

            ConnectionPool* pool_;
            std::unique_ptr<sql::Connection> conn_;
        };

        Guard acquire();
    private:
        std::unique_ptr<sql::Connection> create_connection();
        bool isConnectionValid(sql::Connection* conn) const;
        void release(std::unique_ptr<sql::Connection>&&);
    private:
        Config cfg_;
        sql::Driver* driver_;
        std::deque<std::unique_ptr<sql::Connection>> connections_;
        std::mutex mutex_;
        std::condition_variable cv_;
    };

    class AutoCommitSaver {
    public:
        explicit AutoCommitSaver(sql::Connection& c) : conn_(c) {
            try { old_ = conn_.getAutoCommit(); } catch (...) { old_ = false; }
            try { conn_.setAutoCommit(false); } catch (...) {}
        }
        ~AutoCommitSaver() {
            try { conn_.setAutoCommit(old_); } catch (...) {}
        }
    private:
        sql::Connection& conn_;
        bool old_{};
    };

public:
    class Transaction {
    public:
        explicit Transaction(ConnectionPool::Guard&& guard);
        ~Transaction();

        void commit();
        void rollback();

        sql::Connection* get() const { return guard_.get(); }

        Transaction(const Transaction&) = delete;
        Transaction& operator=(const Transaction&) = delete;
        Transaction(Transaction&& other) noexcept;
        Transaction& operator=(Transaction&& other) = delete;

    private:
        ConnectionPool::Guard guard_;
        bool commited_;
        bool roll_back_;
    };

    Transaction beginTransaction();

    /// ----- WithConn  事务专用 ----
    template<typename Record>
    int executeWithConn(Transaction& tx,
                                      const std::string& sql,
                                      const Record& record);

    template<typename Record>
    void batchInsertWithConn(Transaction& trans,
                             const std::string& table,
                             const std::vector<Record>& items,
                             const std::vector<std::string>& columns,
                             const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                             size_t batch_size = 5000);

    template<typename Record>
    void batchInsertOrUpdateWithConn(Transaction& trans,
                                     const std::string& table,
                                     const std::vector<Record>& items,
                                     const std::vector<std::string>& columns,
                                     const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                                     const std::vector<std::string>& key_columns,
                                     const std::vector<std::string>& update_columns,
                                     size_t batch_size = 5000);

private:
    std::unique_ptr<ConnectionPool> pool_;
};


/// ================  以下为实现 =================
template<typename Result>
bool SQLConnector::query(const std::string& sql,
                          const std::function<void(sql::PreparedStatement*)>& binder,
                          const std::function<Result(sql::ResultSet*)>& mapper,
                          std::vector<Result>& results) {

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    try{
        std::unique_ptr<sql::PreparedStatement> pStmt(conn->prepareStatement(sql));
        if(binder) binder(pStmt.get());
        std::unique_ptr<sql::ResultSet> res(pStmt->executeQuery());

        results.clear();
        while(res->next()) {
            results.push_back(mapper(res.get()));
        }
        return true;
    } catch (sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] query error: %s", e.what());
        return false;
    }
}

//单纯插入
template<typename Record>
int SQLConnector::execute(const std::string& sql, const Record& record) {
    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        std::unique_ptr<sql::PreparedStatement> pStmt(conn->prepareStatement(sql));

        record.bind(pStmt.get());
        int affected = pStmt->executeUpdate();
        conn->commit();
        return affected;
    } catch(sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] execute error: %s", e.what());
        try {
            conn->rollback();
        } catch(...) {

        }
        return -1;
    }
}

template<typename Record>
bool SQLConnector::batchInsert(const std::string& table,
                 const std::vector<Record>& items,
                 const std::vector<std::string>& columns,
                 const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                 size_t batch_size) {
    if(items.empty()) return true;

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        size_t total_items = items.size();
        size_t processed = 0;
        while(processed < total_items) {
            size_t current_batch = std::min(batch_size, total_items-processed);

            std::ostringstream sql;
            sql << "INSERT INTO " << table << "(";

            for(size_t i = 0; i < columns.size(); ++i) {
                sql << columns[i];
                if(i < columns.size() -1) sql << ", ";
            }

            sql << ") VALUES ";

            for(size_t i = 0; i < current_batch; ++i) {
                const Record& item = items[processed + i];
                auto values = value_extractor(item);

                sql << "(";
                for (size_t j = 0; j < values.size(); ++j) {
                    sql << "'" << values[j] << "'";
                    if(j < values.size() - 1) sql << ",";
                }
                sql << ")";

                if(i < current_batch - 1) sql << ",";
            }
            try {
                std::unique_ptr<sql::Statement> stmt(conn->createStatement());
                stmt->execute(sql.str());
                processed += current_batch;
            } catch(sql::SQLException& e) {
                SYSLOGERROR("[SQLConnector] Batch insert error, %s, sql:%s", e.what(), sql.str().c_str());
                conn->rollback();
                return false;
            }
        }
        conn->commit();
    } catch (sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] Batch insert error, %s", e.what());
        try {
            conn->rollback();
        } catch (...) {
            SYSLOGERROR("[SQLConnector] Batch insert commit error, %s", e.what());
        }
        return false;
    }
    return true;
}

template<typename Record>
bool SQLConnector::batchInsertPtr(const std::string& table,
                 const std::vector<std::shared_ptr<Record>>& items,
                 const std::vector<std::string>& columns,
                 const std::function<std::vector<std::string>(const std::shared_ptr<Record>&)>& value_extractor,
                 size_t batch_size) {
    if(items.empty()) return true;

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        size_t totol_items = items.size();
        size_t processed = 0;
        while(processed < totol_items) {
            size_t current_batch = std::min(batch_size, totol_items - processed);

            std::ostringstream sql;
            sql << "INSERT INTO " << table << "(";

            for(size_t i = 0; i < columns.size(); ++i) {
                sql << columns[i];
                if (i < columns.size() - 1) sql << ", ";
            }

            sql << ") VALUES ";

            for(size_t i = 0; i < current_batch; ++i) {
                const std::shared_ptr<Record>& item = items[processed + i];
                auto values = value_extractor(item);
                sql << "(";
                for(size_t j = 0; j < values.size(); ++j) {
                    sql << "'" << values[j] << "'";
                    if (j < values.size() - 1) sql <<",";
                }
                sql << ")";

                if(i < current_batch - 1) sql << ",";
            }

            try {
                std::unique_ptr<sql::Statement> stmt(conn->createStatement());
                stmt->execute(sql.str());
                processed += current_batch;
            }catch (sql::SQLException& e) {
                SYSLOGERROR("[SQLConnector] Batch insert error, %s, sql:%s", e.what(), sql.str().c_str());
                conn->rollback();
                return false;
            }
        }
        conn->commit();
    } catch(sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] Batch insert error, %s", e.what());
        try {
            conn->rollback();
        } catch (...) {
            SYSLOGERROR("[SQLConnector] Batch insert commit error, %s", e.what());
        }
        return false;
    }
    return true;
}


template<typename Record>
bool SQLConnector::batchInsertPtr(const std::string& table,
                                  const std::vector<std::unique_ptr<Record>>& items,
                                  const std::vector<std::string>& columns,
                                  const std::function<std::vector<std::string>(const std::unique_ptr<Record>&)>& value_extractor,
                                  size_t batch_size) {
    if(items.empty()) return true;

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        size_t totol_items = items.size();
        size_t processed = 0;
        while(processed < totol_items) {
            size_t current_batch = std::min(batch_size, totol_items - processed);

            std::ostringstream sql;
            sql << "INSERT INTO " << table << "(";

            for(size_t i = 0; i < columns.size(); ++i) {
                sql << columns[i];
                if (i < columns.size() - 1) sql << ", ";
            }

            sql << ") VALUES ";

            for(size_t i = 0; i < current_batch; ++i) {
                const std::unique_ptr<Record>& item = items[processed + i];
                auto values = value_extractor(item);
                sql << "(";
                for(size_t j = 0; j < values.size(); ++j) {
                    sql << "'" << values[j] << "'";
                    if (j < values.size() - 1) sql <<",";
                }
                sql << ")";

                if(i < current_batch - 1) sql << ",";
            }

            try {
                std::unique_ptr<sql::Statement> stmt(conn->createStatement());
                stmt->execute(sql.str());
                processed += current_batch;
            }catch (sql::SQLException& e) {
                SYSLOGERROR("[SQLConnector] Batch insert error, %s, sql:%s", e.what(), sql.str().c_str());
                conn->rollback();
                return false;
            }
        }
        conn->commit();
    } catch(sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] Batch insert error, %s", e.what());
        try {
            conn->rollback();
        } catch (...) {
            SYSLOGERROR("[SQLConnector] Batch insert commit error, %s", e.what());
        }
        return false;
    }
    return true;
}


template<typename Record>
bool SQLConnector::batchInsertOrUpdate(const std::string& table,
                        const std::vector<Record>& items,
                        const std::vector<std::string>& columns,
                        const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                        const std::vector<std::string>& key_columns,
                        const std::vector<std::string>& update_columns,
                        size_t batch_size) {
    if(items.empty()) return true;

    std::vector<std::string> columns_to_update;
    if(!update_columns.empty()) {
        columns_to_update = update_columns;
    } else {
        for(const auto& col : columns) {
            if(std::find(key_columns.begin(), key_columns.end(), col) == key_columns.end()) {
                columns_to_update.push_back(col);
            }
        }
    }

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        size_t total_items = items.size();
        size_t processed = 0;

        while(processed < total_items) {
            size_t current_batch = std::min(batch_size, total_items-processed);

            std::ostringstream sql;
            sql << "INSERT INTO " << table << " (";

            for(size_t i = 0; i < columns.size(); ++i) {
                sql << columns[i];
                if(i < columns.size() - 1) sql << ",";
            }
            sql << ") VALUES ";

            for(size_t i = 0; i < current_batch; ++i) {
                const Record& item = items[processed + i];
                auto values = value_extractor(item);

                sql << "(";
                for(size_t j = 0; j < values.size(); ++j) {
                    sql << "'" << values[j] << "'";
                    if(j < values.size() - 1) sql << ",";
                }
                sql << ")";

                if(i < current_batch - 1) sql << ",";
            }

            sql << " ON DUPLICATE KEY UPDATE ";

            for(size_t i = 0; i < columns_to_update.size(); ++i) {
                sql << columns_to_update[i] << " = VALUES(" << columns_to_update[i] << ")";
                if(i < columns_to_update.size() - 1) sql << ",";
            }

            try {
                std::unique_ptr<sql::Statement> stmt(conn->createStatement());
                stmt->execute(sql.str());
                processed += current_batch;
            } catch (sql::SQLException& e) {
                SYSLOGERROR("[SQLConnector] BatchOrUpdate error, %s, sql:%s", e.what(), sql.str().c_str());
                conn->rollback();
                return false;
            }
        }
        conn->commit();
    } catch (sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] BatchOrUpdate commit error, %s", e.what());
        conn->rollback();
        return false;
    }
    return true;
}

template<typename Record>
bool SQLConnector::batchInsertOrUpdatePtr(const std::string& table,
                                       const std::vector<std::shared_ptr<Record>>& items,
                                       const std::vector<std::string>& columns,
                                       const std::function<std::vector<std::string>(const std::shared_ptr<Record>&)>& value_extractor,
                                       const std::vector<std::string>& key_columns,
                                       const std::vector<std::string>& update_columns,
                                       size_t batch_size) {
    if(items.empty()) return true;

    std::vector<std::string> columns_to_update;
    if(!update_columns.empty()) {
        columns_to_update = update_columns;
    } else {
        for(const auto& col : columns) {
            if(std::find(key_columns.begin(), key_columns.end(), col) == key_columns.end()) {
                columns_to_update.push_back(col);
            }
        }
    }

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        size_t total_items = items.size();
        size_t processed = 0;

        while(processed < total_items) {
            size_t current_batch = std::min(batch_size, total_items-processed);

            std::ostringstream sql;
            sql << "INSERT INTO " << table << " (";

            for(size_t i = 0; i < columns.size(); ++i) {
                sql << columns[i];
                if(i < columns.size() - 1) sql << ",";
            }
            sql << ") VALUES ";

            for(size_t i = 0; i < current_batch; ++i) {
                const std::shared_ptr<Record>& item = items[processed + i];
                auto values = value_extractor(item);

                sql << "(";
                for(size_t j = 0; j < values.size(); ++j) {
                    sql << "'" << values[j] << "'";
                    if(j < values.size() - 1) sql << ",";
                }
                sql << ")";

                if(i < current_batch - 1) sql << ",";
            }

            sql << " ON DUPLICATE KEY UPDATE ";

            for(size_t i = 0; i < columns_to_update.size(); ++i) {
                sql << columns_to_update[i] << " = VALUES(" << columns_to_update[i] << ")";
                if(i < columns_to_update.size() - 1) sql << ",";
            }

            try {
                std::unique_ptr<sql::Statement> stmt(conn->createStatement());
                stmt->execute(sql.str());
                processed += current_batch;
            } catch (sql::SQLException& e) {
                SYSLOGERROR("[SQLConnector] BatchOrUpdate error, %s, sql:%s", e.what(), sql.str().c_str());
                conn->rollback();
                return false;
            }
        }
        conn->commit();
    } catch (sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] BatchOrUpdate commit error, %s", e.what());
        conn->rollback();
        return false;
    }
    return true;
}


template<typename Record>
bool SQLConnector::batchInsertOrUpdatePtr(const std::string& table,
                                          const std::vector<std::unique_ptr<Record>>& items,
                                          const std::vector<std::string>& columns,
                                          const std::function<std::vector<std::string>(const std::unique_ptr<Record>&)>& value_extractor,
                                          const std::vector<std::string>& key_columns,
                                          const std::vector<std::string>& update_columns,
                                          size_t batch_size) {
    if(items.empty()) return true;

    std::vector<std::string> columns_to_update;
    if(!update_columns.empty()) {
        columns_to_update = update_columns;
    } else {
        for(const auto& col : columns) {
            if(std::find(key_columns.begin(), key_columns.end(), col) == key_columns.end()) {
                columns_to_update.push_back(col);
            }
        }
    }

    auto guard = pool_->acquire();
    sql::Connection* conn = guard.get();
    AutoCommitSaver acs(*conn);
    try {
        size_t total_items = items.size();
        size_t processed = 0;

        while(processed < total_items) {
            size_t current_batch = std::min(batch_size, total_items-processed);

            std::ostringstream sql;
            sql << "INSERT INTO " << table << " (";

            for(size_t i = 0; i < columns.size(); ++i) {
                sql << columns[i];
                if(i < columns.size() - 1) sql << ",";
            }
            sql << ") VALUES ";

            for(size_t i = 0; i < current_batch; ++i) {
                const std::unique_ptr<Record>& item = items[processed + i];
                auto values = value_extractor(item);

                sql << "(";
                for(size_t j = 0; j < values.size(); ++j) {
                    sql << "'" << values[j] << "'";
                    if(j < values.size() - 1) sql << ",";
                }
                sql << ")";

                if(i < current_batch - 1) sql << ",";
            }

            sql << " ON DUPLICATE KEY UPDATE ";

            for(size_t i = 0; i < columns_to_update.size(); ++i) {
                sql << columns_to_update[i] << " = VALUES(" << columns_to_update[i] << ")";
                if(i < columns_to_update.size() - 1) sql << ",";
            }

            try {
                std::unique_ptr<sql::Statement> stmt(conn->createStatement());
                stmt->execute(sql.str());
                processed += current_batch;
            } catch (sql::SQLException& e) {
                SYSLOGERROR("[SQLConnector] BatchOrUpdate error, %s, sql:%s", e.what(), sql.str().c_str());
                conn->rollback();
                return false;
            }
        }
        conn->commit();
    } catch (sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] BatchOrUpdate commit error, %s", e.what());
        conn->rollback();
        return false;
    }
    return true;
}


template<typename Record>
int SQLConnector::executeWithConn(Transaction& tx,
                                  const std::string& sql,
                                  const Record& record) {
    sql::Connection* conn = tx.get();
    try {
        std::unique_ptr<sql::PreparedStatement> pStmt(conn->prepareStatement(sql));
        record.bind(pStmt.get());
        return pStmt->executeUpdate();
    } catch (sql::SQLException& e) {
        SYSLOGERROR("[SQLConnector] executeWithConn error: %s", e.what());
        throw;
    }
}

template<typename Record>
void SQLConnector::batchInsertWithConn(Transaction& trans,
                                       const std::string &table,
                                       const std::vector<Record> &items,
                                       const std::vector<std::string> &columns,
                                       const std::function<std::vector<std::string>(const Record &)> &value_extractor,
                                       size_t batch_size) {

    if(items.empty()) return;

    sql::Connection* conn = trans.get();

    size_t total_items = items.size();
    size_t processed = 0;
    while(processed < total_items) {
        size_t current_batch = std::min(batch_size, total_items - processed);

        std::ostringstream sql;

        sql << "INSERT INTO " << table << " (";
        for(size_t i = 0; i < columns.size(); ++i) {
            sql << columns[i];
            if(i < columns.size() - 1) sql << ", ";
        }

        sql << ") VALUES ";

        for(size_t i = 0; i < current_batch; ++i) {
            const Record& item = items[processed + i];
            auto values = value_extractor(item);

            sql << "(";
            for(size_t j = 0; j < values.size(); ++j) {
                sql << "'" << values[j] << "'";
                if(j < values.size() - 1) sql << ",";
            }
            sql << ")";
            if(i < current_batch - 1) sql << ",";
        }

        try {
            std::unique_ptr<sql::Statement> stmt(conn->createStatement());
            stmt->execute(sql.str());
            processed += current_batch;
        } catch (sql::SQLException& e) {
            SYSLOGERROR("[SQLConnector] Batch insert with conn error, %s, sql:%s",
                        e.what(), sql.str().c_str());
            throw;
        }
    }
    return;
}

template<typename Record>
void SQLConnector::batchInsertOrUpdateWithConn(Transaction& trans, const std::string& table,
                                       const std::vector<Record>& items,
                                       const std::vector<std::string>& columns,
                                       const std::function<std::vector<std::string>(const Record&)>& value_extractor,
                                       const std::vector<std::string>& key_columns,
                                       const std::vector<std::string>& update_columns,
                                       size_t batch_size) {
    if(items.empty()) return;

    sql::Connection* conn = trans.get();

    std::vector<std::string> columns_to_update;
    if(!update_columns.empty()) {
        columns_to_update = update_columns;
    } else {
        for(const auto& col : columns) {
            if(std::find(key_columns.begin(), key_columns.end(), col) == key_columns.end()) {
                columns_to_update.push_back(col);
            }
        }
    }

    size_t total_items = items.size();
    size_t processed = 0;

    while(processed < total_items) {
        size_t current_batch = std::min(batch_size, total_items-processed);

        std::ostringstream sql;
        sql << "INSERT INTO " << table << " (";

        for(size_t i = 0; i < columns.size(); ++i) {
            sql << columns[i];
            if(i < columns.size() - 1) sql << ",";
        }
        sql << ") VALUES ";

        for(size_t i = 0; i < current_batch; ++i) {
            const Record& item = items[processed + i];
            auto values = value_extractor(item);

            sql << "(";
            for(size_t j = 0; j < values.size(); ++j) {
                sql << "'" << values[j] << "'";
                if(j < values.size() - 1) sql << ",";
            }
            sql << ")";

            if(i < current_batch - 1) sql << ",";
        }

        sql << " ON DUPLICATE KEY UPDATE ";

        for(size_t i = 0; i < columns_to_update.size(); ++i) {
            sql << columns_to_update[i] << " = VALUES(" << columns_to_update[i] << ")";
            if(i < columns_to_update.size() - 1) sql << ",";
        }

        try {
            std::unique_ptr<sql::Statement> stmt(conn->createStatement());
            stmt->execute(sql.str());
            processed += current_batch;
        } catch (sql::SQLException& e) {
            SYSLOGERROR("[SQLConnector] BatchOrUpdate error, %s, sql:%s", e.what(), sql.str().c_str());
            throw;
        }
    }
    return;
}


}

#endif //AGORA_SQL_CONNECTOR_H
