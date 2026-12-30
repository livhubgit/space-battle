#pragma once

#include <map>
#include <mutex>
#include <set>
#include <string>

// Хранилище в памяти: не сами бои, а права доступа к ним (id боя и участники).
// Потокобезопасное: HTTP-сервер обрабатывает запросы в нескольких потоках,
// поэтому доступ защищён мьютексом.
class BattleStore
{
public:
    // Создаёт бой и возвращает его id: "1", "2", "3"...
    std::string Create(const std::string &organizer, const std::set<std::string> &participants);

    //проверяет, есть ли бой.
    bool Exists(const std::string &battleId) const;
    
    //проверяет, есть ли пользователь в списке
    bool IsParticipant(const std::string &battleId, const std::string &user) const;

private:
    struct Battle
    {
        std::string organizer;
        std::set<std::string> participants;
    };

    mutable std::mutex m_mutex; // mutable: чтобы блокировать и в const-методах
    std::map<std::string, Battle> m_battles;
    int m_lastId = 0;
};
