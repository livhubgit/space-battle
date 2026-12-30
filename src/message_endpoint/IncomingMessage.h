#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

// Сообщение, которое агент отправляет игровому серверу.
// Формат НЕ зависит от конкретных команд игры:
//   game_id      - в какую игру сообщение (для маршрутизации)
//   object_id    - какому игровому объекту приказ
//   operation_id - какую операцию выполнить (ищется в IoC)
//   args         - параметры операции; что внутри, знает только сама команда
//
// например:
// {"game_id":"1","object_id":"548","operation_id":"Move","args":{"velocity":2}}
struct IncomingMessage
{
    std::string gameId;
    std::string objectId;
    std::string operationId;
    nlohmann::json args;
    std::string token; // игровой JWT; пустой, если поля нет
};

// Разбирает строку JSON в структуру.
// Если сообщение плохое (не JSON, нет полей, не те типы) - возвращает пустой optional.
std::optional<IncomingMessage> ParseMessage(const std::string &text);