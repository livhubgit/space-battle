#include "message_endpoint/Endpoint.h"

#include <memory>

#include "message_endpoint/IncomingMessage.h"
#include "message_endpoint/InterpretCommand.h"

Endpoint::Endpoint(GameRegistry &games) : m_games(games) {}

HandleResult Endpoint::handle(const std::string &payload)
{
    // 1. Разобрать сообщение
    auto msg = ParseMessage(payload);
    if (!msg)
        return HandleResult::BadMessage;

    // 2. Найти игру, которой адресовано сообщение
    auto queue = m_games.Find(msg->gameId);
    if (!queue)
        return HandleResult::UnknownGame;

    // 3. Создать InterpretCommand и положить в очередь этой игры.
    //    Команде отдаём только функцию "поставить в очередь игры", а не саму очередь.
    //    Очередь в функции держим через weak_ptr: иначе получился бы круг
    //    "очередь -> команда -> очередь", и память не освобождалась бы.
    std::weak_ptr<BlockingQueue> weakQueue = queue;
    auto enqueue = [weakQueue](CommandPtr cmd)
    {
        if (auto q = weakQueue.lock())
            q->push(std::move(cmd));
    };

    queue->push(std::make_shared<InterpretCommand>(*msg, enqueue));
    return HandleResult::Accepted;

}