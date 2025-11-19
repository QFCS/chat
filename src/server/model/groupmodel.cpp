#include "groupmodel.hpp"
#include "db.hpp"
#include <memory>
#include <unordered_map>

// 创建群组
bool GroupModel::createGroup(Group &group)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    string sql_stn = "INSERT INTO allgroup(groupname, groupdesc) VALUES(?, ?)";
    vector<string> params = {group.getName(), group.getDesc()};
    int id = 0;

    if (mysql.newUpdate(sql_stn, params, &id))
    {
        group.setId(id);
        return true;
    }
    return false;
}

// 加入群组
bool GroupModel::addGroup(int userid, int groupid, string role)
{
    MySQL mysql;
    if (!mysql.connect())
        return false;

    string sql_stn = "INSERT INTO groupuser(groupid, userid, grouprole) VALUES(?, ?, ?)";
    vector<string> params = {to_string(groupid), to_string(userid), role};

    return mysql.newUpdate(sql_stn, params);
}

// 查询用户所在群组信息及群组包含的用户信息
vector<Group> GroupModel::queryGroups(int userid)
{
    vector<Group> groupVec;
    MySQL mysql;
    if (!mysql.connect())
        return groupVec;

    string sql_stn = "SELECT a.id, a.groupname, a.groupdesc "
                     "FROM allgroup a INNER JOIN groupuser b ON a.id = b.groupid "
                     "WHERE b.userid = ?";
    vector<string> params = {to_string(userid)};

    auto rows = mysql.newQuery(sql_stn, params);
    for (auto &r : rows)
    {
        groupVec.emplace_back(stoi(r[0]), r[1], r[2]);
    }

    if (groupVec.empty())
        return groupVec;

    string sql_stn2 = "SELECT b.groupid, a.id, a.name, a.state, b.grouprole "
                      "FROM user a INNER JOIN groupuser b ON a.id = b.userid "
                      "WHERE b.groupid IN(";

    vector<string> params2;
    for (size_t i = 0; i < groupVec.size(); ++i)
    {
        sql_stn2 += "?";
        if (i < groupVec.size() - 1)
            sql_stn2 += ", ";
        params2.push_back(to_string(groupVec[i].getId()));
    }
    sql_stn2 += ") ORDER BY b.groupid, a.id";

    auto rows2 = mysql.newQuery(sql_stn2, params2);
    unordered_map<int, vector<GroupUser>> groupMembers;
    for (auto &r : rows2)
    {
        groupMembers[stoi(r[0])].emplace_back(stoi(r[1]), r[2], r[3], r[4]);
    }
    for (auto &group : groupVec)
    {
        auto it = groupMembers.find(group.getId());
        if (it != groupMembers.end())
        {
            group.getUsers() = std::move(it->second);
        }
    }
    return groupVec;
}

// 根据指定的groupid查询群组用户id列表
vector<int> GroupModel::queryGroupUsers(int groupid)
{
    vector<int> groupUserVec;
    MySQL mysql;
    if (!mysql.connect())
        return groupUserVec;

    string sql_stn = "SELECT userid FROM groupuser WHERE groupid = ?";
    vector<string> params = {to_string(groupid)};

    auto rows = mysql.newQuery(sql_stn, params);
    for (auto &r : rows)
    {
        groupUserVec.push_back(stoi(r[0]));
    }
    return groupUserVec;
}