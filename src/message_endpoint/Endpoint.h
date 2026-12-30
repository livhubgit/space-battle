#pragma once

#include <string>

#include "message_endpoint/GameRegistry.h"
#include "auth/TokenVerifier.h"

// Что получилось у endpoint с сообщением
enum class HandleResult
{
    Accepted,    // принято и поставлено в очередь игры
    BadMessage,  // сообщение не разобралось
    UnknownGame, // игры с таким id нет
    Unauthorized // нет токена или он не прошёл проверку
};

// Принимает сообщение (строку), ничего не знает про Kafka или HTTP.
// Любой транспорт просто вызывает handle().
class Endpoint
{
public:
    Endpoint(GameRegistry &games, const ITokenVerifier &verifier);

    // Можно вызывать из нескольких потоков одновременно: внутри только чтение
    // реестра и потокобезопасный push в очередь.
    HandleResult handle(const std::string &payload);

private:
    GameRegistry &m_games;
    const ITokenVerifier &m_verifier;
};