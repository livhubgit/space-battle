#include "message_endpoint/IncomingMessage.h"

namespace
{
    // Есть ли в объекте поле key, и это непустая строка?
    bool HasString(const nlohmann::json &j, const char *key)
    {
        return j.contains(key) && j.at(key).is_string() &&
               !j.at(key).get<std::string>().empty();
    }
}

std::optional<IncomingMessage> ParseMessage(const std::string &text)
{
    // Третий параметр false: при ошибке не бросать исключение,
    // а вернуть специальное значение "discarded".
    nlohmann::json j = nlohmann::json::parse(text, nullptr, false);
    if (j.is_discarded() || !j.is_object())
        return std::nullopt;

    if (!HasString(j, "game_id") ||
        !HasString(j, "object_id") ||
        !HasString(j, "operation_id"))
        return std::nullopt;

    IncomingMessage msg;
    msg.gameId = j.at("game_id").get<std::string>();
    msg.objectId = j.at("object_id").get<std::string>();
    msg.operationId = j.at("operation_id").get<std::string>();

    // token необязателен для разбора: пустой или не строка отсеет проверка в Endpoint
    if (HasString(j, "token"))
    msg.token = j.at("token").get<std::string>();

    // args необязательны; если есть, должны быть объектом
    if (j.contains("args"))
    {
        if (!j.at("args").is_object())
            return std::nullopt;
        msg.args = j.at("args");
    }
    else
    {
        msg.args = nlohmann::json::object();
    }

    return msg;
}