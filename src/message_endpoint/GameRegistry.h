#pragma once

#include <memory>
#include <shared_mutex>
#include <string>
#include <unordered_map>

#include "threads/BlockingQueue.h"

// Таблица "id игры -> очередь команд этой игры".
// По ней endpoint узнаёт, куда класть сообщение.
class GameRegistry
{
public:
    // Добавить игру 
    void Add(const std::string &gameId, std::shared_ptr<BlockingQueue> queue);

    // Найти очередь игры. Нет такой игры - вернёт nullptr.
    std::shared_ptr<BlockingQueue> Find(const std::string &gameId) const;

private:
    // shared_mutex: читать (Find) могут много потоков одновременно и не мешать
    // друг другу, а блокировка нужна только на редкое добавление (Add).
    mutable std::shared_mutex m_mutex;
    std::unordered_map<std::string, std::shared_ptr<BlockingQueue>> m_games;
};