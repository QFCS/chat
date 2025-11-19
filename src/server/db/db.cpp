#include "db.hpp"
#include <muduo/base/Logging.h>
#include <fstream>
#include "json.hpp"

using json = nlohmann::json;

// 读取JSON配置文件
json readConfigFile(const std::string &filename)
{
    std::ifstream config_file(filename);
    if (!config_file.is_open())
    {
        throw runtime_error("无法打开配置文件: " + filename + "，请修改config/config.example.json并重命名为" + filename);
    }

    json config;
    config_file >> config;

    return config;
}

MySQL::MySQL()
{
    _conn = mysql_init(nullptr);
}

MySQL::~MySQL()
{
    if (_conn != nullptr)
        mysql_close(_conn);
}

bool MySQL::connect()
{
    try
    {
        // 读取配置文件。注意：这里的路径需要根据你的可执行文件位置调整
        json config = readConfigFile("../config/config.json");

        // 从JSON对象中提取配置项
        const string host = config["database"]["host"];
        const int port = config["database"]["port"];
        const string user = config["database"]["user"];
        const string password = config["database"]["password"];
        const string dbname = config["database"]["dbname"];

        MYSQL *p = mysql_real_connect(_conn, host.c_str(), user.c_str(),
                                      password.c_str(), dbname.c_str(), 3306, nullptr, 0);
        if (p != nullptr)
        {
            mysql_query(_conn, "set names utf8mb4");
            // LOG_INFO << "connect mysql success!";
        }
        else
        {
            LOG_ERROR << "connect mysql fail!";
        }
        return p;
    }
    catch (const exception &e)
    {
        LOG_ERROR << "配置读取错误: " << e.what();
        return false;
    }
}

bool MySQL::update(std::string sql)
{
    if (mysql_query(_conn, sql.c_str()))
    {
        LOG_ERROR << __FILE__ << ":" << __LINE__ << ":" << sql << "更新失败！";
        return false;
    }
    return true;
}

MYSQL_RES *MySQL::query(std::string sql)
{
    if (mysql_query(_conn, sql.c_str()))
    {
        LOG_INFO << __FILE__ << ":" << __LINE__ << ":" << sql << "查询失败！";
        return nullptr;
    }
    return mysql_use_result(_conn);
}

bool MySQL::newUpdate(string &sql, vector<string> &params, int *insert_id)
{
    if (!_conn)
        return false;

    MYSQL_STMT *stmt = mysql_stmt_init(_conn);
    if (!stmt)
        return false;

    if (mysql_stmt_prepare(stmt, sql.c_str(), sql.size()))
    {
        LOG_ERROR << "mysql_stmt_prepare failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return false;
    }

    vector<MYSQL_BIND> binds(params.size());
    memset(binds.data(), 0, sizeof(MYSQL_BIND) * params.size());

    for (size_t i = 0; i < params.size(); ++i)
    {
        binds[i].buffer_type = MYSQL_TYPE_STRING;
        binds[i].buffer = (void *)params[i].c_str();
        binds[i].buffer_length = params[i].length();
    }

    if (mysql_stmt_bind_param(stmt, binds.data()))
    {
        LOG_ERROR << "mysql_stmt_bind_param failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt))
    {
        LOG_ERROR << "mysql_stmt_execute failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return false;
    }

    if (insert_id)
    {
        *insert_id = mysql_stmt_insert_id(stmt);
    }

    mysql_stmt_close(stmt);
    return true;
}

vector<vector<string>> MySQL::newQuery(string &sql, vector<string> &params)
{
    vector<vector<string>> res;
    if (!_conn)
        return res;

    MYSQL_STMT *stmt = mysql_stmt_init(_conn);
    if (!stmt)
        return res;

    if (mysql_stmt_prepare(stmt, sql.c_str(), sql.size()))
    {
        LOG_ERROR << "mysql_stmt_prepare failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return res;
    }

    vector<MYSQL_BIND> binds(params.size());
    memset(binds.data(), 0, sizeof(MYSQL_BIND) * params.size());

    for (size_t i = 0; i < params.size(); ++i)
    {
        binds[i].buffer_type = MYSQL_TYPE_STRING;
        binds[i].buffer = (void *)params[i].c_str();
        binds[i].buffer_length = params[i].length();
    }

    if (mysql_stmt_bind_param(stmt, binds.data()))
    {
        LOG_ERROR << "mysql_stmt_bind_param failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return res;
    }

    if (mysql_stmt_execute(stmt))
    {
        LOG_ERROR << "mysql_stmt_execute failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return res;
    }

    MYSQL_RES *meta = mysql_stmt_result_metadata(stmt);
    if (!meta)
    {
        LOG_ERROR << "mysql_stmt_result_metadata failed: " << mysql_stmt_error(stmt);
        mysql_stmt_close(stmt);
        return res;
    }

    int field_count = mysql_num_fields(meta);
    vector<MYSQL_BIND> result_binds(field_count);
    vector<vector<char>> buffers(field_count);
    vector<unsigned long> lengths(field_count);

    for (int i = 0; i < field_count; ++i)
    {
        buffers[i].resize(1024);
        memset(&result_binds[i], 0, sizeof(MYSQL_BIND));
        result_binds[i].buffer_type = MYSQL_TYPE_STRING;
        result_binds[i].buffer = buffers[i].data();
        result_binds[i].buffer_length = buffers[i].size();
        result_binds[i].length = &lengths[i];
    }

    if (mysql_stmt_bind_result(stmt, result_binds.data()))
    {
        LOG_ERROR << "mysql_stmt_bind_result failed: " << mysql_stmt_error(stmt);
        mysql_free_result(meta);
        mysql_stmt_close(stmt);
        return res;
    }

    while (true)
    {
        int status = mysql_stmt_fetch(stmt);
        if (status == MYSQL_NO_DATA)
            break;
        else if (status == 1)
        {
            LOG_ERROR << "mysql_stmt_fetch failed: " << mysql_stmt_error(stmt);
            break;
        }

        vector<string> row;
        row.reserve(field_count);
        for (int i = 0; i < field_count; ++i)
        {
            row.emplace_back(buffers[i].data(), lengths[i]);
        }
        res.push_back(move(row));
    }

    mysql_free_result(meta);
    mysql_stmt_close(stmt);
    return res;
}

MYSQL *MySQL::getConnection()
{
    return _conn;
}