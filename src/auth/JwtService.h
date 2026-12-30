#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "auth/TokenVerifier.h"

// Выдаёт и проверяет JWT (алгоритм HS256: подпись и проверка одним общим секретом).
// Токенов два вида, они различаются полем aud ("для кого токен"):
//   пользовательский - "я такой-то", предъявляется сервису авторизации;
//   игровой          - "мне можно в игру N", предъявляется игровому серверу.
class JwtService : public ITokenVerifier
{
public:
    static constexpr std::chrono::seconds DefaultTtl{3600}; // срок жизни: 1 час

    // Бросает std::invalid_argument, если секрет пустой
    explicit JwtService(std::string secret);

    //делает токен для входа и подписывает его секретом.
    std::string IssueUserToken(const std::string &user,
                               std::chrono::seconds ttl = DefaultTtl) const;
    //делает то же, но с другим aud и полем game_id
    std::string IssueGameToken(const std::string &user, const std::string &gameId,
                               std::chrono::seconds ttl = DefaultTtl) const;

    // Имя пользователя из пользовательского токена или пусто, если токен плохой
    std::optional<std::string> VerifyUserToken(const std::string &token) const;

    // Проверка игрового токена (её использует игровой сервер)
    bool Verify(const std::string &token, const std::string &gameId) const override;

private:
    std::string m_secret;
};
