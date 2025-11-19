#include "redis.hpp"
#include <iostream>
using namespace std;

Redis::Redis()
{
    _publish_context = nullptr;
    _subscribe_context = nullptr;
}

Redis::~Redis()
{
    if (_publish_context != nullptr)
    {
        redisFree(_publish_context);
    }
    if (_subscribe_context != nullptr)
    {
        redisFree(_subscribe_context);
    }
}

bool Redis::connect()
{
    // 连接负责发布的redis服务器
    _publish_context = redisConnect("127.0.0.1", 6379);
    if (_publish_context == nullptr || _publish_context->err)
    {
        cerr << "connect redis failed!" << endl;
        return false;
    }
    // 连接负责订阅的redis服务器
    _subscribe_context = redisConnect("127.0.0.1", 6379);
    if (_subscribe_context == nullptr || _subscribe_context->err)
    {
        cerr << "connect redis failed!" << endl;
        return false;
    }
    // 在单独的线程中，监听通道上的事件
    thread t([&]()
             { observer_channel_message(); });
    t.detach();

    cout << "connect redis-server success!" << endl;
    return true;
}

bool Redis::publish(int channel, string message)
{
    // 发布消息
    redisReply *reply = (redisReply *)redisCommand(_publish_context, "PUBLISH %d %s", channel, message.c_str());
    auto reply_guard = std::unique_ptr<redisReply, decltype(&freeReplyObject)>(reply, freeReplyObject);
    if (reply == nullptr)
    {
        cerr << "publish command failed!" << endl;
        return false;
    }
    return true;
}

bool Redis::subscribe(int channel)
{
    // 订阅消息
    if (redisAppendCommand(_subscribe_context, "SUBSCRIBE %d", channel) == REDIS_ERR)
    {
        cerr << "subscribe command failed!" << endl;
        return false;
    }
    int done = 0;
    while (!done)
    {
        if (redisBufferWrite(_subscribe_context, &done) == REDIS_ERR)
        {
            cerr << "subscribe command failed!" << endl;
            return false;
        }
    }
    // cout << "test: subscribe command success" << endl;
    return true;
}

bool Redis::unsubscribe(int channel)
{
    // 取消订阅消息
    if (redisAppendCommand(_subscribe_context, "UNSUBSCRIBE %d", channel) == REDIS_ERR)
    {
        cerr << "unsubscribe command failed!" << endl;
        return false;
    }
    int done = 0;
    while (!done)
    {
        if (redisBufferWrite(_subscribe_context, &done) == REDIS_ERR)
        {
            cerr << "unsubscribe command failed!" << endl;
            return false;
        }
    }
    // cout << "test: unsubscribe command success" << endl;
    return true;
}

void Redis::observer_channel_message()
{
    redisReply *reply = nullptr;
    while (redisGetReply(_subscribe_context, (void **)&reply) == REDIS_OK)
    {
        auto reply_guard = std::unique_ptr<redisReply, decltype(&freeReplyObject)>(reply, freeReplyObject);
        if (reply != nullptr && reply->element[2] != nullptr && reply->element[2]->str != nullptr)
        {
            // 上报回调函数，向业务层回报消息内容
            _notify_message_handler(atoi(reply->element[1]->str), reply->element[2]->str);
        }
    }
    cerr << "observer_channel_message quit" << endl;
}

void Redis::init_notify_handler(function<void(int, string)> fn)
{
    _notify_message_handler = fn;
}