#include "offlinemessagemodel.hpp"
#include "db.hpp"
#include <iostream>
#include <memory>

using namespace std;
// 存储用户的离线消息
bool OfflineMsgModel::insert(int userid, string msg)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    string sql_stn = "INSERT INTO offlinemessage(userid, message) VALUES(?, ?)";
    vector<string> params = {to_string(userid), msg};

    return mysql.newUpdate(sql_stn, params);
}

// 删除用户离线消息
bool OfflineMsgModel::remove(int userid)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    string sql_stn = "DELETE FROM offlinemessage WHERE userid = ?";
    vector<string> params = {to_string(userid)};

    return mysql.newUpdate(sql_stn, params);
}

// 查询用户的离线消息
vector<string> OfflineMsgModel::query(int userid)
{
    vector<string> offLineMsgVec;
    MySQL mysql;
    if (!mysql.connect())
        return offLineMsgVec;

    string sql_stn = "SELECT message FROM offlinemessage WHERE userid = ?";
    vector<string> params = {to_string(userid)};

    auto rows = mysql.newQuery(sql_stn, params);
    for (auto &r : rows)
    {
        offLineMsgVec.push_back(r[0]);
    }
    return offLineMsgVec;
}