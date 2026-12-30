#include "auth/BattleStore.h"

std::string BattleStore::Create(const std::string &organizer,
                                const std::set<std::string> &participants)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const std::string id = std::to_string(++m_lastId);
    m_battles[id] = Battle{organizer, participants};
    return id;
}

bool BattleStore::Exists(const std::string &battleId) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_battles.count(battleId) > 0;
}

bool BattleStore::IsParticipant(const std::string &battleId, const std::string &user) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = m_battles.find(battleId);
    return it != m_battles.end() && it->second.participants.count(user) > 0;
}
