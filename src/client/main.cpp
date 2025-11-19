#include "json.hpp"
#include <iostream>
#include <thread>
#include <string>
#include <vector>
#include <chrono>
#include <ctime>
#include <limits>
#include <iomanip>

#include <unistd.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "group.hpp"
#include "user.hpp"
#include "public.hpp"

using namespace std;
using json = nlohmann::json;

// 记录当前系统登录的用户信息
User g_User;
// 记录当前登录用户的好友列表信息
vector<User> g_friendVec;
// 记录当前登录用户的群组列表信息
vector<Group> g_groupVec;

// 显示当前登录成功用户的基本信息
void showUserData();
// 接收线程
void readTaskHandler(int clientfd);
// 获取系统时间
string getSysTime();
// 主聊天页面程序
void mainMenu(int clientid);
// 接收的消息拆包
json recvMsg(int clientfd);
// 控制主菜单循环
bool isRunning = false;

// main线程用作发送线程，子线程用作接收线程
int main(int argc, char **argv)
{
    if (argc < 3)
    {
        cerr << "command invalid! example: ./ChatClient 127.0.0.1 8000" << endl;
        exit(-1);
    }

    // 解析通过命令行参数传递的ip和port
    char *ip = argv[1];
    uint16_t port = atoi(argv[2]);

    // 创建客户端socket
    int clientfd = socket(AF_INET, SOCK_STREAM, 0);
    if (clientfd == -1)
    {
        cerr << "create socket error!" << endl;
        exit(-1);
    }

    // 填写client需要连接的服务器信息
    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(port);
    serverAddr.sin_addr.s_addr = inet_addr(ip);

    // 连接服务器
    if (connect(clientfd, (sockaddr *)&serverAddr, sizeof(serverAddr)) == -1)
    {
        cerr << "connect error!" << endl;
        exit(-1);
    }
    for (;;)
    {
        // 显示主菜单选项
        cout << "请输入 登录账号：1  注册账号：2  退出：0" << endl;
        cout << "请选择：";
        int choice;
        cin >> choice;
        cin.get();

        switch (choice)
        {
        case 1: // 登录业务
        {
            int id = -1;
            char pwd[50] = {0};
            // 验证 id 为整型输入，若不是则提示并重新输入
            while (true)
            {
                cout << "请输入用户id：";
                if (cin >> id)
                {
                    cin.get();
                    break;
                }
                else
                {
                    cout << "id类型错误，请重新输入" << endl;
                    cin.clear();
                    cin.ignore(numeric_limits<streamsize>::max(), '\n');
                }
            }
            cout << "请输入用户密码：";
            cin.getline(pwd, 50);

            json js;
            js["msgid"] = LOGIN_MSG;
            js["id"] = id;
            js["password"] = pwd;
            string request = js.dump();

            int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
            if (len == -1)
            {
                cerr << "登录消息发送失败：" << request << endl;
                break;
            }

            json responsejs = recvMsg(clientfd);
            if (responsejs["_error"].get<bool>())
            {
                break;
            }
            if (responsejs["errno"].get<int>() != 0)
            {
                string message = responsejs["message"].get<string>();
                cerr << message << endl;
                break;
            }
            // 登录成功
            g_User.setId(id);
            g_User.setName(responsejs["name"].get<string>());

            if (responsejs.contains("friends"))
            {
                for (auto &friendJson : responsejs["friends"])
                {
                    User friendUser;
                    friendUser.setId(friendJson["id"].get<int>());
                    friendUser.setName(friendJson["name"].get<string>());
                    friendUser.setState(friendJson["state"].get<string>());
                    g_friendVec.push_back(friendUser);
                }
            }
            if (responsejs.contains("groups"))
            {
                for (auto &groupJson : responsejs["groups"])
                {
                    Group group;
                    group.setId(groupJson["id"].get<int>());
                    group.setName(groupJson["name"].get<string>());
                    group.setDesc(groupJson["groupdesc"].get<string>());

                    // 解析群组成员
                    if (groupJson.contains("users"))
                    {
                        vector<GroupUser> groupUsers;
                        for (auto &userJson : groupJson["users"])
                        {
                            GroupUser groupUser;
                            groupUser.setId(userJson["id"].get<int>());
                            groupUser.setName(userJson["name"].get<string>());
                            groupUser.setState(userJson["state"].get<string>());
                            groupUser.setRole(userJson["role"].get<string>());
                            groupUsers.push_back(groupUser);
                        }
                        group.getUsers() = groupUsers;
                    }

                    g_groupVec.push_back(group);
                }
            }

            // 显示登录用户基本信息
            showUserData();

            // 登陆成功，启动接收线程
            isRunning = true;
            static int readthreadnum = 0;
            if (readthreadnum == 0)
            {
                thread readTask(readTaskHandler, clientfd);
                readTask.detach();
                readthreadnum++;
            }

            // 进入聊天主菜单界面
            mainMenu(clientfd);
            g_User = User();
            g_friendVec.clear();
            g_groupVec.clear();
        }
        break;
        case 2: // 注册业务
        {
            char name[50] = {0};
            char pwd[50] = {0};
            cout << "用户名：";
            cin.getline(name, 50);
            cout << "密码：";
            cin.getline(pwd, 50);

            json js;
            js["msgid"] = REG_MSG;
            js["name"] = name;
            js["password"] = pwd;
            string request = js.dump();

            int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
            if (len == -1)
            {
                cerr << "注册消息发送失败：" << request << endl;
                break;
            }

            json responsejs = recvMsg(clientfd);
            if (responsejs["_error"].get<bool>())
            {
                break;
            }
            if (responsejs["errno"].get<int>() != 0)
            {
                cerr << name << " 该用户名已存在，注册失败" << endl;
            }
            else
            {
                cout << name << " 注册成功，用户id是：" << responsejs["id"]
                     << "，请不要忘记它。" << endl;
            }
        }
        break;
        case 0: // 退出业务
        {
            cout << "欢迎下次使用" << endl;
            close(clientfd);
            exit(0);
        }
        break;
        default:
            cerr << "输入选项有误，请重新输入" << endl;
            break;
        }
    }
    return 0;
}

// 获取系统时间
string getSysTime()
{
    auto now = chrono::system_clock::now();
    time_t t = chrono::system_clock::to_time_t(now);

    // 使用线程安全的localtime_r
    struct tm tm;
    localtime_r(&t, &tm);

    char buffer[64];
    strftime(buffer, sizeof(buffer), "%a %b %d %H:%M:%S %Y", &tm);
    return string(buffer);
}

// 接收消息拆包辅助函数
json recvMsg(int clientfd)
{
    uint32_t netLen = 0;
    int len = recv(clientfd, &netLen, sizeof(netLen), MSG_WAITALL);
    if (len <= 0)
    {
        cerr << "服务器关闭连接或接收出错" << endl;
        close(clientfd);

        json errorJson;
        errorJson["_error"] = true;

        return errorJson;
    }

    uint32_t msgLen = ntohl(netLen); // 转换回主机字节序
    string buffer(msgLen, '\0');

    len = recv(clientfd, buffer.data(), msgLen, MSG_WAITALL);
    if (len <= 0 || len != static_cast<int>(msgLen))
    {
        cerr << "读取消息内容失败" << endl;
        close(clientfd);

        json errorJson;
        errorJson["_error"] = true;

        return errorJson;
    }

    json js = json::parse(buffer);
    js["_error"] = false;

    return js;
}

// 接收线程
void readTaskHandler(int clientfd)
{
    while (true)
    {
        json js = recvMsg(clientfd);

        int msgid = js["msgid"].get<int>();
        switch (msgid)
        {
        case ONE_CHAT_MSG:
        {
            string timeMessage = js["time"].get<string>();
            string nameMessage = js["name"].get<string>();
            string contentMessage = js["message"].get<string>();
            cout << timeMessage << " " << nameMessage << "：" << contentMessage << endl;
        }
        break;
        case OFFLINE_MSG_BATCH:
        {
            vector<string> msgVec = js["messages"];
            for (auto &msgStr : msgVec)
            {
                json msgJson = json::parse(msgStr);
                int offlineMessageid = msgJson["msgid"].get<int>();
                if (offlineMessageid == ONE_CHAT_MSG)
                {
                    string timeMessage = msgJson["time"].get<string>();
                    string nameMessage = msgJson["name"].get<string>();
                    string contentMessage = msgJson["message"].get<string>();
                    cout << timeMessage << " " << nameMessage << "：" << contentMessage << endl;
                }
                else if (offlineMessageid == GROUP_CHAT_MSG)
                {
                    int groupId = msgJson["groupid"].get<int>();
                    string timeMessage = msgJson["time"].get<string>();
                    string nameMessage = msgJson["name"].get<string>();
                    string contentMessage = msgJson["message"].get<string>();
                    cout << "群消息[" << groupId << "]：" << timeMessage << " " << nameMessage << "：" << contentMessage << endl;
                }
            }
        }
        break;
        case ADD_FRIEND_MSG_ACK:
        {
            int friendid = js["friendid"].get<int>();
            cout << "添加好友成功，好友ID：" << friendid << endl;
        }
        break;
        case CREATE_GTOUP_MSG_ACK:
        {
            int groupid = js["groupid"].get<int>();
            cout << "创建群组成功，群号：" << groupid << endl;
        }
        break;
        case ADD_GROUP_MSG_ACK:
        {
            if (js["errno"].get<int>() == 0)
            {
                int groupid = js["groupid"].get<int>();
                cout << "加入群组成功，群号：" << groupid << endl;
            }
            else
            {
                cout << "加入群组失败，群号不存在或已加入该群" << endl;
            }
        }
        break;
        case GROUP_CHAT_MSG:
        {
            int groupId = js["groupid"].get<int>();
            string timeMessage = js["time"].get<string>();
            string nameMessage = js["name"].get<string>();
            string contentMessage = js["message"].get<string>();
            cout << "群消息[" << groupId << "]：" << timeMessage << " " << nameMessage << "：" << contentMessage << endl;
        }
        break;
        default:
            cout << "收到未知类型消息，msgid=" << msgid << endl;
            break;
        }
    }
}

// "help" 命令处理器
void help(int clientfd = 0, string str = "");
// "chat" 命令处理器
void chat(int clientfd, string str = "");
// "addfriend" 命令处理器
void addfriend(int clientfd, string str = "");
// "creategroup" 命令处理器
void creategroup(int clientfd, string str = "");
// "addgroup" 命令处理器
void addgroup(int clientfd, string str = "");
// "groupchat" 命令处理器
void groupchat(int clientfd, string str = "");
// "logout" 命令处理器
void logout(int clientfd, string str = "");

// 系统支持的客户端命令列表
unordered_map<string, string> commandMap{
    {"help", "显示命令列表    格式：help"},
    {"chat", "一对一聊天模式  格式：chat:friendid:message"},
    {"addfriend", "添加好友        格式：addfriend:friendid"},
    {"creategroup", "创建群组        格式：creategroup:groupname:groupdesc"},
    {"addgroup", "加入群组        格式：addgroup:groupid"},
    {"groupchat", "群聊天          格式：groupchat:groupid:message"},
    {"logout", "退出            格式：logout"}};

// 注册系统支持的客户端命令处理
unordered_map<string, function<void(int clientfd, string str)>> commandHandlerMap = {
    {"help", help},
    {"chat", chat},
    {"addfriend", addfriend},
    {"creategroup", creategroup},
    {"addgroup", addgroup},
    {"groupchat", groupchat},
    {"logout", logout}};

// 主页面程序
void mainMenu(int clientid)
{
    help();

    char buffer[1024] = {0};
    while (isRunning)
    {
        cin.getline(buffer, 1024);
        string commandbuf(buffer);
        string command; // 存储命令
        int pos = commandbuf.find(":");
        if (pos == -1)
        {
            command = commandbuf;
        }
        else
        {
            command = commandbuf.substr(0, pos);
        }
        auto it = commandHandlerMap.find(command);
        if (it == commandHandlerMap.end())
        {
            cerr << "命令格式错误，请重新输入" << endl;
            continue;
        }
        it->second(clientid, commandbuf.substr(pos + 1, commandbuf.size() - pos - 1));
    }
}

// "help" 命令处理器
void help(int clientfd, string str)
{
    cout << "命令列表：" << endl;
    // 计算最长命令名长度，便于对齐输出
    size_t maxCmdLen = 0;
    for (const auto &p : commandMap)
    {
        if (p.first.size() > maxCmdLen)
            maxCmdLen = p.first.size();
    }

    // 输出时使用宽度对齐，便于阅读
    for (const auto &p : commandMap)
    {
        cout << left << setw(static_cast<int>(maxCmdLen) + 2) << p.first << " : " << p.second << endl;
    }
    cout << endl;
}

// "addfriend" 命令处理器
void addfriend(int clientfd, string str)
{
    int friendid = atoi(str.c_str());

    json js;
    js["msgid"] = ADD_FRIEND_MSG;
    js["id"] = g_User.getId();
    js["friendid"] = friendid;
    string request = js.dump();

    int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
    if (len == -1)
    {
        cerr << "发送添加好友消息失败！" << endl;
    }
}

// "chat" 命令处理器
void chat(int clientfd, string str)
{
    int pos = str.find(":");
    if (pos == -1)
    {
        cerr << "聊天命令格式错误！正确格式：chat:friendid:message" << endl;
        return;
    }
    int friendid = atoi(str.substr(0, pos).c_str());
    string message = str.substr(pos + 1, str.size() - pos - 1);

    // 获取系统时间
    string time = getSysTime();

    json js;
    js["msgid"] = ONE_CHAT_MSG;
    js["id"] = g_User.getId();
    js["name"] = g_User.getName();
    js["to"] = friendid;
    js["time"] = time;
    js["message"] = message;
    string request = js.dump();

    int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
    if (len == -1)
    {
        cerr << "发送聊天消息失败！" << endl;
    }
}

// "creategroup" 命令处理器
void creategroup(int clientfd, string str)
{
    int idx = str.find(":");
    if (idx == -1)
    {
        cerr << "命令格式错误！正确格式：creategroup:groupname:groupdesc" << endl;
        return;
    }
    string name = str.substr(0, idx);
    string desc = str.substr(idx + 1, str.size() - idx - 1);

    json js;
    js["msgid"] = CREATE_GTOUP_MSG;
    js["id"] = g_User.getId();
    js["groupname"] = name;
    js["groupdesc"] = desc;

    string request = js.dump();
    int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
    if (len == -1)
    {
        cerr << "发送创建群组请求失败！" << endl;
    }
}

// "addgroup" 命令处理器
void addgroup(int clientfd, string str)
{
    int groupid = atoi(str.c_str());

    json js;
    js["msgid"] = ADD_GROUP_MSG;
    js["id"] = g_User.getId();
    js["groupid"] = groupid;

    string request = js.dump();
    int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
    if (len == -1)
    {
        cerr << "发送加入群组请求失败！" << endl;
    }
}

// "groupchat" 命令处理器
void groupchat(int clientfd, string str)
{
    int pos = str.find(":");
    if (pos == -1)
    {
        cerr << "群聊命令格式错误！正确格式：groupchat:groupid:message" << endl;
        return;
    }
    int groupid = atoi(str.substr(0, pos).c_str());
    string message = str.substr(pos + 1, str.size() - pos - 1);

    // 获取系统时间
    string time = getSysTime();

    json js;
    js["msgid"] = GROUP_CHAT_MSG;
    js["id"] = g_User.getId();
    js["name"] = g_User.getName();
    js["groupid"] = groupid;
    js["time"] = time;
    js["message"] = message;
    string request = js.dump();

    int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
    if (len == -1)
    {
        cerr << "发送群聊消息失败！" << endl;
    }
}

// "logout" 命令处理器
void logout(int clientfd, string str)
{
    int friendid = atoi(str.c_str());

    json js;
    js["msgid"] = LOGINOUT_MSG;
    js["id"] = g_User.getId();
    string request = js.dump();

    int len = send(clientfd, request.c_str(), strlen(request.c_str()) + 1, 0);
    if (len == -1)
    {
        cerr << "发送登出消息失败！" << endl;
    }
    else
    {
        isRunning = false;
    }
}

// 显示当前登录成功用户的基本信息
void showUserData()
{
    cout << "****************************************" << endl;
    cout << "* 欢迎使用聊天系统" << endl;
    cout << "* 您的ID为：" << g_User.getId() << endl;
    cout << "* 您的昵称为：" << g_User.getName() << endl;
    cout << "* 您的好友列表：" << endl;
    if (!g_friendVec.empty())
    {
        for (auto &friendUser : g_friendVec)
        {
            cout << "*     好友ID：" << friendUser.getId() << "  好友昵称：" << friendUser.getName()
                 << "  状态：" << (friendUser.getState() == "online" ? "在线" : "离线") << endl;
        }
    }
    else
    {
        cout << "*   您尚未添加好友" << endl;
    }
    cout << "* 您的群组列表：" << endl;
    if (!g_groupVec.empty())
    {
        for (auto &group : g_groupVec)
        {
            cout << "*     群组ID：" << group.getId() << "  群组名称：" << group.getName()
                 << "  群组描述：" << group.getDesc() << endl;
            for (auto &groupUser : group.getUsers())
            {
                cout << "*         群成员ID：" << groupUser.getId() << "  群成员昵称：" << groupUser.getName()
                     << "  群成员状态：" << (groupUser.getState() == "online" ? "在线" : "离线")
                     << "  群成员角色：" << (groupUser.getRole() == "creator" ? "管理员" : "群成员") << endl;
            }
        }
    }
    else
    {
        cout << "*   您尚未加入群组" << endl;
    }
    cout << "****************************************" << endl;
}