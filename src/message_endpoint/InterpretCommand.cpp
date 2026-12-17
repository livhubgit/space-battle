#include "message_endpoint/InterpretCommand.h"

#include <any>
#include <string>
#include <vector>

#include "Ioc/Ioc.h"

InterpretCommand::InterpretCommand(IncomingMessage msg, Enqueue enqueue)
    : m_msg(std::move(msg)), m_enqueue(std::move(enqueue)) {}

void InterpretCommand::execute()
{
    using Args = std::vector<std::any>;

    // находим игровой объект по id из сообщения.
    auto obj = Ioc::Resolve<std::shared_ptr<void>>("GameObject", Args{m_msg.objectId});

    // Находим команду по id операции из сообщения.
    // Префикс "Operations." ставим МЫ: так из сообщения можно вызвать только
    // зарегистрированные операции, а не любой ключ IoC (защита от подмены).
    // Неизвестная операция -> Resolve бросит исключение, его поймает
    // try/catch в ServerThread, и поток продолжит работу.
    auto cmd = Ioc::Resolve<CommandPtr>("Operations." + m_msg.operationId,
                                        Args{obj, m_msg.args});

    // 3. Передаём готовую команду дальше (в очередь игры - решает создатель).
    m_enqueue(cmd);
}