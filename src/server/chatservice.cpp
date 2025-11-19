#include "chatservice.hpp"
#include "public.hpp"
#include <muduo/base/Logging.h>
#include <vector>
using namespace muduo;
using namespace std;

// 获取单例对象的接口函数
ChatService *ChatService::instance()
{
    static ChatService service;
    return &service;
}

// 注册消息以及对应的Handler回调操作
ChatService::ChatService()
{
    _msgHandlerMap.insert({LOGIN_MSG, std::bind(&ChatService::login, this, _1, _2, _3)});
    _msgHandlerMap.insert({REG_MSG, std::bind(&ChatService::reg, this, _1, _2, _3)});
    _msgHandlerMap.insert({ONE_CHAT_MSG, std::bind(&ChatService::oneChat, this, _1, _2, _3)});
    _msgHandlerMap.insert({ADD_FRIEND_MSG, std::bind(&ChatService::addFriend, this, _1, _2, _3)});
    _msgHandlerMap.insert({CREATE_GTOUP_MSG, std::bind(&ChatService::createGroup, this, _1, _2, _3)});
    _msgHandlerMap.insert({ADD_GROUP_MSG, std::bind(&ChatService::addGroup, this, _1, _2, _3)});
    _msgHandlerMap.insert({GROUP_CHAT_MSG, std::bind(&ChatService::groupChat, this, _1, _2, _3)});
    _msgHandlerMap.insert({LOGINOUT_MSG, std::bind(&ChatService::logout, this, _1, _2, _3)});

    if (_redis.connect())
    {
        _redis.init_notify_handler(bind(&ChatService::handleRedisSubscribeMessage, this, _1, _2));
    }
}

// 获取消息对应的处理器
MsgHandler ChatService::getHandler(int msgid)
{
    // 记录错误日志（msgid没有对应的事件处理回调
    auto it = _msgHandlerMap.find(msgid);
    if (it == _msgHandlerMap.end())
    {
        return [=](const TcpConnectionPtr &conn, json &js, Timestamp time)
        {
            LOG_ERROR << "msgid: " << msgid << "can't find handler!";
        };
    }
    else
        return _msgHandlerMap[msgid];
}

// 消息发送封装
void ChatService::sendMessage(const TcpConnectionPtr &conn, const json &js)
{
    string msg = js.dump();
    uint32_t msgLen = msg.size();

    uint32_t netLen = htonl(msgLen);
    string sendBuf(reinterpret_cast<char *>(&netLen), sizeof(netLen));
    sendBuf += msg;

    conn->send(sendBuf);
}

// 处理登录业务
void ChatService::login(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    // LOG_INFO << "do login service";
    int id = js["id"];
    string pwd = js["password"];

    User user = _userModel.query(id);

    if (user.getId() == id && user.getPwd() == pwd)
    {
        if (user.getState() == "online") // 用户已经登录，不允许重复登录
        {
            json response;
            response["msgid"] = LOGIN_MSG_ACK;
            response["errno"] = 2;
            response["message"] = "该账号已经登录，请重新输入新账号";
            sendMessage(conn, response);
        }
        else // 登录成功
        {
            // 记录在线用户消息连接
            {
                lock_guard<mutex> lock(_connMutex);
                _userConnMap.insert({id, conn});
                _connUserMap.insert({conn, id});
            }

            _redis.subscribe(id);
            // 数据库更改状态
            user.setState("online");
            _userModel.updateState(user);

            json response;
            response["msgid"] = LOGIN_MSG_ACK;
            response["errno"] = 0;
            response["name"] = user.getName();

            // 查询用户好友信息
            vector<User> friendVec = _friendModel.query(id);
            if (!friendVec.empty())
            {
                for (auto &friendI : friendVec)
                {
                    response["friends"].push_back({{"id", friendI.getId()},
                                                   {"name", friendI.getName()},
                                                   {"state", friendI.getState()}});
                }
            }

            // 查询用户的群组信息
            vector<Group> groupVec = _groupModel.queryGroups(id);
            if (!groupVec.empty())
            {
                // 预分配数组大小（性能优化）
                json groupsArray = json::array();
                groupsArray.get_ref<json::array_t &>().reserve(groupVec.size());

                for (auto &group : groupVec)
                {
                    // 构建群组JSON对象
                    json groupJson;
                    groupJson["id"] = group.getId();
                    groupJson["name"] = group.getName();
                    groupJson["groupdesc"] = group.getDesc();

                    // 构建用户数组
                    auto &users = group.getUsers();
                    json usersArray = json::array();
                    usersArray.get_ref<json::array_t &>().reserve(users.size());

                    for (auto &user : users)
                    {
                        json userJson;
                        userJson["id"] = user.getId();
                        userJson["name"] = user.getName();
                        userJson["state"] = user.getState();
                        userJson["role"] = user.getRole();
                        usersArray.push_back(std::move(userJson));
                    }

                    groupJson["users"] = std::move(usersArray);
                    groupsArray.push_back(std::move(groupJson));
                }

                response["groups"] = std::move(groupsArray);
            }

            // 查询是否有离线消息

            // vector<string> vec = _offlineMsgModel.query(id);
            // if (!vec.empty())
            // {
            //     response["offlinemsg"] = vec;
            //     _offlineMsgModel.remove(id);
            // }
            // sendMessage(conn, response);

            // 优化：快速响应登录成功的消息，并减少大量消息对客户端解析能力造成的压力
            sendMessage(conn, response);

            vector<string> offLMsgVec = _offlineMsgModel.query(id);
            const size_t MSG_BATCH_SIZE = 10;
            for (int i = 0; i < offLMsgVec.size(); i += MSG_BATCH_SIZE)
            {
                int end = min(i + MSG_BATCH_SIZE, offLMsgVec.size());
                vector<string> msgBatchVec(offLMsgVec.begin() + i, offLMsgVec.begin() + end);

                json batchMsg;
                batchMsg["msgid"] = OFFLINE_MSG_BATCH;
                batchMsg["messages"] = msgBatchVec;
                sendMessage(conn, batchMsg);
            }
            _offlineMsgModel.remove(id);
        }
    }
    else if (user.getId() == id) // 密码错误
    {
        json response;
        response["msgid"] = LOGIN_MSG_ACK;
        response["errno"] = 1;
        response["message"] = "用户id或密码错误";
        sendMessage(conn, response);
    }
    else // 用户不存在
    {

        json response;
        response["msgid"] = LOGIN_MSG_ACK;
        response["errno"] = 3;
        response["message"] = "该用户不存在";
        sendMessage(conn, response);
    }
}

// 处理注册业务
void ChatService::reg(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    // LOG_INFO<<"do reg service";
    string name = js["name"];
    string pwd = js["password"];

    User user;
    user.setName(name);
    user.setPwd(pwd);

    bool state = _userModel.insert(user);
    if (state)
    {
        // 注册成功
        json response;
        response["msgid"] = REG_MSG_ACK;
        response["errno"] = 0;
        response["id"] = user.getId();
        sendMessage(conn, response);
    }
    else
    {
        // 注册失败
        json response;
        response["msgid"] = REG_MSG_ACK;
        response["errno"] = 1;
        sendMessage(conn, response);
    }
}

// 一对一聊天业务
void ChatService::oneChat(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int toid = js["to"].get<int>();
    bool toOnline = false;
    TcpConnectionPtr toConn;
    {
        lock_guard<mutex> lock(_connMutex);
        auto it = _userConnMap.find(toid);
        if (it != _userConnMap.end())
        {
            toOnline = true;
            toConn = it->second;
        }
    }

    // 优化：如果用户恰好下线，放锁里也无法保证消息发出，因为用户quit不需要等服务器删掉conn来确认，所以直接放锁外
    // 查询toid是否在线
    User user = _userModel.query(toid);
    if (!toOnline && user.getState() == "online")
    {
        _redis.publish(toid, js.dump());
    }
    else if (toOnline)
    {
        sendMessage(toConn, js);
    }
    else
    {
        // 用户不在线
        _offlineMsgModel.insert(toid, js.dump());
    }

    // int toid = js["to"].get<int>();
    // {
    //     lock_guard<mutex> lock(_connMutex);
    //     auto it = _userConnMap.find(toid);
    //     if (it != _userConnMap.end())
    //     {
    //         // toid在线，转发消息
    //         return;
    //     }
    // }
    // // toid不在线，存储离线消息
}

// 添加好友业务
void ChatService::addFriend(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    int friendid = js["friendid"].get<int>();

    _friendModel.insert(userid, friendid);

    json response;
    response["msgid"] = ADD_FRIEND_MSG_ACK;
    response["friendid"] = friendid;
    sendMessage(conn, response);
}

// 创建群组业务
void ChatService::createGroup(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    string name = js["groupname"];
    string desc = js["groupdesc"];

    Group group(-1, name, desc);
    if (_groupModel.createGroup(group))
    {
        _groupModel.addGroup(userid, group.getId(), "creator");

        json response;
        response["msgid"] = CREATE_GTOUP_MSG_ACK;
        response["groupid"] = group.getId();
        sendMessage(conn, response);
    }
}

// 加入群组业务
void ChatService::addGroup(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    int groupid = js["groupid"].get<int>();
    json response;
    if (_groupModel.addGroup(userid, groupid, "normal"))
    {
        response["msgid"] = ADD_GROUP_MSG_ACK;
        response["errno"] = 0;
        response["groupid"] = groupid;
    }
    else
    {
        response["msgid"] = ADD_GROUP_MSG_ACK;
        response["errno"] = 1;
    }
    sendMessage(conn, response);
}

// 群组聊天业务
void ChatService::groupChat(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    int groupid = js["groupid"].get<int>();
    vector<int> useridVec = _groupModel.queryGroupUsers(groupid);

    vector<TcpConnectionPtr> localOnlineConnsVec;
    vector<int> notOnThisServerUsersVec;
    {
        lock_guard<mutex> lock(_connMutex);
        for (int id : useridVec)
        {
            if (id == userid)
                continue;
            auto it = _userConnMap.find(id);
            if (it != _userConnMap.end())
            {
                localOnlineConnsVec.push_back(it->second);
            }
            else
            {
                notOnThisServerUsersVec.push_back(id);
            }
        }
    }

    for (auto &conn : localOnlineConnsVec)
    {
        sendMessage(conn, js);
    }
    for (int id : notOnThisServerUsersVec)
    {
        User user = _userModel.query(id);
        if (user.getState() == "online")
        {
            _redis.publish(id, js.dump());
        }
        else
        {
            _offlineMsgModel.insert(id, js.dump());
        }
    }
}

// 处理注销业务
void ChatService::logout(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    {
        lock_guard<mutex> lock(_connMutex);
        auto it = _connUserMap.find(conn);
        if (it != _connUserMap.end())
        {
            _connUserMap.erase(it);
            _userConnMap.erase(userid);
        }
    }

    _redis.unsubscribe(userid);

    User user(userid);
    user.setState("offline");
    _userModel.updateState(user);
}

// 处理客户端异常退出
void ChatService::clientCloseException(const TcpConnectionPtr &conn)
{
    int id = -1;
    {
        lock_guard<mutex> lock(_connMutex);
        // 使用反向映射，提升在线用户数量较多时的查找效率
        auto it = _connUserMap.find(conn);
        if (it != _connUserMap.end())
        {
            id = it->second;
            _connUserMap.erase(it);
            _userConnMap.erase(id);
        }
    }

    // 更新用户状态信息
    if (id != -1)
    {
        _redis.unsubscribe(id);

        User user(id);
        user.setState("offline");
        _userModel.updateState(user);
    }
}

// 服务器Ctrl + C退出业务重置方法
void ChatService::reset()
{
    // 把Online状态的用户设置为offline
    _userModel.resetState();
}

// 处理redis订阅消息
void ChatService::handleRedisSubscribeMessage(int channel, string message)
{
    json js = json::parse(message);
    bool toOnline = false;
    TcpConnectionPtr toConn;
    {
        lock_guard<mutex> lock(_connMutex);
        auto it = _userConnMap.find(channel);
        if (it != _userConnMap.end())
        {
            toOnline = true;
            toConn = it->second;
        }
    }

    if (toOnline)
    {
        sendMessage(toConn, js);
    }
    else
    {
        // 用户不在线，存储离线消息
        _offlineMsgModel.insert(channel, message);
    }
}