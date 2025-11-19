#include "friendmodel.hpp"
#include "db.hpp"
#include <memory>

// 好友关系的创建方法
bool FriendModel::insert(int userid, int friendid)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    string sql = "INSERT INTO friend(userid, friendid) VALUES(?, ?), (?, ?)";
    vector<string> params = {
        to_string(userid), to_string(friendid),
        to_string(friendid), to_string(userid)};

    return mysql.newUpdate(sql, params);
}
// 好友关系的查询方法
vector<User> FriendModel::query(int userid)
{
    // sprintf(sql_stn,
    //         "SELECT id, name, state FROM user "
    //         "WHERE id IN (SELECT friendid FROM friend WHERE userid=%d)",
    //         userid);
    // 优化：使用了内连接查询
    vector<User> friendListVec;
    MySQL mysql;
    if (!mysql.connect())
        return friendListVec;

    string sql_stn = "SELECT a.id, a.name, a.state "
            "FROM user a INNER JOIN friend b ON b.friendid = a.id "
            "WHERE b.userid = ?";
    vector<string> params = {to_string(userid)};

    auto rows = mysql.newQuery(sql_stn, params);
    for (auto &r : rows)
    {
        friendListVec.push_back(stoi(r[0]));
    }
    return friendListVec;
}