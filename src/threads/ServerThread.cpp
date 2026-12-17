
#include <exception>
#include <any>
#include <vector>
#include <iostream>

#include "ServerThread.h"
#include "Ioc/Ioc.h"

ServerThread::~ServerThread()
{
    if (m_t.joinable())
        m_t.join();
}

ServerThread::ServerThread(std::shared_ptr<BlockingQueue> queue) : m_q(std::move(queue))
{
    m_behaviour = [this]()
    {
        CommandPtr cmd = m_q->pop();
        if (!cmd)
            return;
        try
        {
            cmd->execute();
        }
        catch (const std::exception &e)
        {
            std::cerr << "[game thread] " << e.what() << "\n";
            try
            {
                Ioc::Resolve<CommandPtr>("HandleException",
                                         std::vector<std::any>{cmd, e})
                    ->execute();
            }
            catch (...)
            {
                // Обработчик сам упал: игнорируем, поток должен жить дальше
            }
        }
        catch (...)
        {
            // Неизвестное исключение из команды: игнорируем
        }
    };
}

void ServerThread::Join()
{
    if (m_t.joinable())
        m_t.join();       
}  

void ServerThread::Start()
{
    if (m_t.joinable())
        return;
    m_t = std::thread([this]()
                    {
                        if (m_before) m_before();
                        while (!m_stop)
                        {
                            auto behaviour = m_behaviour; // копия: замена m_behaviour не заденет выполняющийся вызов
                            behaviour();
                        }
                        if (m_after) m_after(); 
                    });
}

void ServerThread::Stop()
{
    m_stop = true;
}

void ServerThread::ChangeBehaviour(std::function<void()> newBeh)
{
    m_behaviour = newBeh;
}

std::function<void()> ServerThread::GetBehaviour()
{
    return m_behaviour;
}
