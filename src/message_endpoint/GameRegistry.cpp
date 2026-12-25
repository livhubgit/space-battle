#include "message_endpoint/GameRegistry.h"

#include <mutex>

void GameRegistry::Add(const std::string &gameId, std::shared_ptr<BlockingQueue> queue)
{
    std::unique_lock<std::shared_mutex> lock(m_mutex); // запись: один поток
    m_games[gameId] = std::move(queue);
}

std::shared_ptr<BlockingQueue> GameRegistry::Find(const std::string &gameId) const
{
    std::shared_lock<std::shared_mutex> lock(m_mutex); // чтение: можно многим сразу
    auto it = m_games.find(gameId);
    if (it == m_games.end())
        return nullptr;
    return it->second;
}