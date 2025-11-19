#ifndef REDIS_H
#define REDIS_H

#include <hiredis/hiredis.h>
#include <functional>
#include <thread>
using namespace std;

class Redis
{
public:
    Redis();
    ~Redis();

    // 连接redis服务器
    bool connect();
    // 向redis指定的channel发布消息
    bool publish(int channel, string message);
    // 向redis指定的channel订阅消息
    bool subscribe(int channel);
    // 取消订阅
    bool unsubscribe(int channel);
    // 接收订阅的消息
    void observer_channel_message();
    // 设置上报消息的回调函数
    void init_notify_handler(function<void(int, string)> fn);

private:
    // hiredis同步上下文对象，负责publish消息
    redisContext *_publish_context;
    // hiredis同步上下文对象，负责subscribe消息
    redisContext *_subscribe_context;
    // 上报消息的回调函数
    function<void(int, string)> _notify_message_handler;
};

#endif