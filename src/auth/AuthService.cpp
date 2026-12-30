#include "auth/AuthService.h"

#include <map>

AuthService::AuthService(const JwtService &jwt, BattleStore &battles)
    : m_jwt(jwt), m_battles(battles) {}

std::optional<std::string> AuthService::Login(const std::string &user,
                                              const std::string &password) const
{
    auto it = users.find(user);
    if (it == users.end() || it->second != password)
        return std::nullopt;
    return m_jwt.IssueUserToken(user);
}

std::optional<std::string> AuthService::Authenticate(const std::string &userToken) const
{
    return m_jwt.VerifyUserToken(userToken);
}

std::string AuthService::CreateBattle(const std::string &organizer,
                                      const std::set<std::string> &participants)
{
    return m_battles.Create(organizer, participants);
}

GameTokenResult AuthService::IssueGameToken(const std::string &user,
                                            const std::string &battleId) const
{
    if (!m_battles.Exists(battleId))
        return {GameTokenStatus::BattleNotFound, ""};
    if (!m_battles.IsParticipant(battleId, user))
        return {GameTokenStatus::NotParticipant, ""};
    return {GameTokenStatus::Ok, m_jwt.IssueGameToken(user, battleId)};
}
