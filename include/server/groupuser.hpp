#ifndef GROUPUSER_H
#define GROUPUSER_H

#include "user.hpp"
class GroupUser : public User
{
public:
    GroupUser(int userid = -1, string username = "", string userstate = "offline", string role = "normal")
        : User(userid, username, userstate)
    {
        this->_role = role;
    }
    void setRole(string role) { this->_role = role; }
    string getRole() { return this->_role; }

protected:
    string _role;
};

#endif