#include "usermodel.hpp"
#include "db.hpp"
#include <memory>
#include <iostream>
using namespace std;
bool UserModel::insert(User &user)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    // 组装sql语句
    string sql_stn = "INSERT INTO user(name, password, state) VALUES(?, ?, ?)";
    vector<string> params = {user.getName(), user.getPwd(), user.getState()};
    int id = 0;

    if (mysql.newUpdate(sql_stn, params, &id))
    {
        user.setId(id);
        return true;
    }
    return false;
}
// user表的查询方法
User UserModel::query(int userid)
{
    User user;
    MySQL mysql;
    if (!mysql.connect())
        return user;

    string sql_stn = "SELECT id, name, state, password FROM user WHERE id = ?";
    vector<string> params = {to_string(userid)};

    auto rows = mysql.newQuery(sql_stn, params);
    for (auto &r : rows)
    {
        user.setId(std::stoi(r[0]));
        user.setName(r[1]);
        user.setState(r[2]);
        user.setPwd(r[3]);
    }
    return user;
}

bool UserModel::updateState(User &user)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    // 组装sql语句
    string sql_stn = "UPDATE user SET state = ? WHERE id = ?";
    vector<string> params = {user.getState(), to_string(user.getId())};

    return mysql.newUpdate(sql_stn, params);
}

// 重置用户状态信息
void UserModel::resetState()
{
    // 组装sql语句
    char sql_stn[1024] = "UPDATE user SET state = 'offline' WHERE state = 'online'";

    MySQL mysql;
    if (mysql.connect()) // 连接成功
    {
        mysql.update(sql_stn);
    }
}