#pragma once
#include <condition_variable>
#include <mutex>
#include <queue>

#include "commands/Command.h"

// Потокобезопасная очередь команд (аналог BlockingCollection из C#)
class BlockingQueue
{
public:
    void push(CommandPtr cmd);  // положить команду
    CommandPtr pop();           // взять команду; если очередь пуста - поток спит
    bool empty() const;         // есть ли ещё команды

private:
    mutable std::mutex m_mutex;
    std::condition_variable m_cv;
    std::queue<CommandPtr> m_queue;
};