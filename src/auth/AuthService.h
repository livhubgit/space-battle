#pragma once

#include <optional>
#include <set>
#include <string>

#include "auth/BattleStore.h"
#include "auth/JwtService.h"

enum class GameTokenStatus
{
    Ok,
    BattleNotFound, // такого боя нет
    NotParticipant  // пользователя нет в списке участников
};

struct GameTokenResult
{
    GameTokenStatus status;
    std::string token; // заполнен только при Ok
};

// Демо пользователи
static const std::map<std::string, std::string> users = {
    {"alice", "alice123"},
    {"bob", "bob123"},
    {"carol", "carol123"}};

// Логика сервиса авторизации. Про HTTP ничего не знает, поэтому тестируется без сети.
class AuthService
{
public:
    AuthService(const JwtService &jwt, BattleStore &battles);

    // Проверяет логин и пароль, возвращает пользовательский токен
    std::optional<std::string> Login(const std::string &user, const std::string &password) const;

    // Кто предъявил пользовательский токен
    std::optional<std::string> Authenticate(const std::string &userToken) const;

    // сохраняет бой в BattleStore
    std::string CreateBattle(const std::string &organizer, const std::set<std::string> &participants);

    // user должен быть уже аутентифицирован
    // сначала проверяет, что бой есть, затем что пользователь участник, и только потом выдаёт токен
    GameTokenResult IssueGameToken(const std::string &user, const std::string &battleId) const;

private:
    const JwtService &m_jwt;
    BattleStore &m_battles;
};
