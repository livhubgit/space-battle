#pragma once

#include <string>

// Интерфейс проверки токена. Endpoint знает только его и ничего не знает про JWT.
class ITokenVerifier
{
public:
    virtual ~ITokenVerifier() = default;

    // true, если токен настоящий, не просрочен и выдан именно для игры gameId
    virtual bool Verify(const std::string &token, const std::string &gameId) const = 0;
};
