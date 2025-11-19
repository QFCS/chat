#ifndef FRIENDMODEL_H
#define FRIENDMODEL_H

#include <vector>
#include "user.hpp"
using namespace std;
class FriendModel
{
public:
// 好友关系的创建方法
bool insert(int userid, int friendid);
// 好友关系的查询方法
vector<User> query(int userid);
// // 好友关系的删除方法
// bool erase();
};

#endif