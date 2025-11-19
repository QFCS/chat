#ifndef USER_H
#define USER_H

#include <string>
using namespace std;

// 匹配User表的ORM类
class User
{
public:
    User(int id = -1, string name = "", string state = "offline", string pwd = "")
    {
        this->_id = id;
        this->_name = name;
        this->_state = state;
        this->_password = pwd;
    }
    void setId(int id) { this->_id = id; }
    void setName(string name) { this->_name = name; }
    void setState(string state) { this->_state = state; }
    void setPwd(string pwd) { this->_password = pwd; }
    
    int getId() { return this->_id; }
    string getName() { return this->_name; }
    string getState() { return this->_state; }
    string getPwd() { return this->_password; }

protected:
    int _id;
    string _name;
    string _state;

private:

    string _password;
};

#endif