#ifndef PUBLIC_H
#define PIBLIC_H

/*
server和client的公共文件
*/
enum EnMsgType
{
    LOGIN_MSG = 1,    // 登录消息
    REG_MSG = 2,      // 注册消息
    LOGINOUT_MSG = 8, // 注销消息

    ONE_CHAT_MSG = 3,     // 一对一聊天消息
    ADD_FRIEND_MSG = 4,   // 添加好友消息
    CREATE_GTOUP_MSG = 5, // 创建群组
    ADD_GROUP_MSG = 6,    // 加入群组
    GROUP_CHAT_MSG = 7,   // 群聊天消息

    LOGIN_MSG_ACK = 101, // 登录响应消息
    REG_MSG_ACK = 102,   // 注册响应消息

    OFFLINE_MSG_BATCH = 103,    // 离线消息组（vec）
    ADD_FRIEND_MSG_ACK = 104,   // 添加好友响应消息
    CREATE_GTOUP_MSG_ACK = 105, // 创建群组响应消息
    ADD_GROUP_MSG_ACK = 106,    // 加入群组响应消息
    GROUP_CHAT_MSG_ACK = 107,   // 群聊天响应消息

};

#endif