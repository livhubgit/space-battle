#pragma once

#include <thread>
#include <atomic>
#include <functional>
#include <memory>
#include "commands/Command.h"
#include "BlockingQueue.h"

class ServerThread
{
public:
    ~ServerThread();
    ServerThread(const ServerThread &) = delete;            // копирование запрещено
    ServerThread &operator=(const ServerThread &) = delete; // присваивание тоже
    explicit ServerThread(std::shared_ptr<BlockingQueue> queue);
    void Join();
    void Start();
    void Stop();
    void ChangeBehaviour(std::function<void()> newBeh);
    std::function<void()> GetBehaviour();
    void SetBefore(std::function<void()> f) { m_before = std::move(f); }
    void SetAfter(std::function<void()> f) { m_after = std::move(f); }

private:
    std::shared_ptr<BlockingQueue> m_q;
    std::atomic<bool> m_stop{false};
    std::function<void()> m_behaviour;
    std::function<void()> m_before, m_after;
    std::thread m_t;
};