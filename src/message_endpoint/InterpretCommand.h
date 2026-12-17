#pragma once

#include <functional>

#include "commands/Command.h"
#include "message_endpoint/IncomingMessage.h"

// Команда "разобрать приказ из сообщения".
// Её создаёт endpoint и кладёт в очередь игры, а выполняет поток игры.
// Задача: по сообщению создать настоящую команду (например, "Движение")
// и передать её дальше.
//
// Куда именно "дальше" (обычная очередь, приоритетная, другая) команда не знает:
// это задаёт тот, кто её создал, через функцию enqueue. Поэтому при смене
// очереди код InterpretCommand менять не нужно.
class InterpretCommand : public Command
{
public:
    using Enqueue = std::function<void(CommandPtr)>;

    InterpretCommand(IncomingMessage msg, Enqueue enqueue);
    void execute() override;

private:
    IncomingMessage m_msg;
    Enqueue m_enqueue;
};
