#include "auth/JwtService.h"

#include <stdexcept>

#include <jwt-cpp/jwt.h>

namespace
{
    const char *const Issuer = "space-battle-auth";  // кто выдал (iss)
    const char *const UserAudience = "auth-service"; // для кого (aud)
    const char *const GameAudience = "game-server";

    // Общие поля обоих видов токенов
    auto BaseToken(const std::string &user, const char *audience, std::chrono::seconds ttl)
    {
        const auto now = std::chrono::system_clock::now();
        return jwt::create()
            .set_type("JWT")
            .set_issuer(Issuer)
            .set_audience(audience)
            .set_subject(user)
            .set_issued_at(now)
            .set_expires_at(now + ttl);
    }

    // Разбирает токен и проверяет подпись, iss, aud и срок. При ошибке бросает исключение.
    auto Decode(const std::string &token, const std::string &secret, const char *audience)
    {
        auto decoded = jwt::decode(token);
        jwt::verify()
            .allow_algorithm(jwt::algorithm::hs256{secret}) // другие алгоритмы запрещены
            .with_issuer(Issuer)
            .with_audience(audience)
            .verify(decoded);

        // jwt-cpp проверяет срок, только если поле exp есть. Требуем его явно.
        if (!decoded.has_expires_at())
            throw std::runtime_error("token without exp");
        return decoded;
    }
}

JwtService::JwtService(std::string secret) : m_secret(std::move(secret))
{
    if (m_secret.empty())
        throw std::invalid_argument("JWT secret is empty");
}

std::string JwtService::IssueUserToken(const std::string &user, std::chrono::seconds ttl) const
{
    return BaseToken(user, UserAudience, ttl).sign(jwt::algorithm::hs256{m_secret});
}

std::string JwtService::IssueGameToken(const std::string &user, const std::string &gameId,
                                       std::chrono::seconds ttl) const
{
    return BaseToken(user, GameAudience, ttl)
        .set_payload_claim("game_id", jwt::claim(gameId))
        .sign(jwt::algorithm::hs256{m_secret});
}

std::optional<std::string> JwtService::VerifyUserToken(const std::string &token) const
{
    try
    {
        return Decode(token, m_secret, UserAudience).get_subject();
    }
    catch (const std::exception &) // любая проблема с токеном = отказ
    {
        return std::nullopt;
    }
}

bool JwtService::Verify(const std::string &token, const std::string &gameId) const
{
    try
    {
        auto decoded = Decode(token, m_secret, GameAudience);
        return decoded.get_payload_claim("game_id").as_string() == gameId;
    }
    catch (const std::exception &)
    {
        return false;
    }
}
