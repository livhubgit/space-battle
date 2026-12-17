
#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <chrono>
#include <future>
#include <memory>

#include "commands/Command.h"
#include "commands/HardStopCommand.h"
#include "commands/SoftStopCommand.h"
#include "commands/StartCommand.h"
#include "threads/BlockingQueue.h"
#include "threads/ServerThread.h"

using namespace std::chrono_literals;

namespace
{
    class CommandMock : public Command
    {
    public:
        MOCK_METHOD(void, execute, (), (override));
    };
}

// Написать тест, который проверяет, что после команды старт поток запущен - 1балл и
// 4 балла - если используются условные события синхронизации.
TEST(ServerThreadTest, StartCommandStartsThread)
{
    std::promise<void> started; // сигнал 1: поток запустился
    std::future<void> startedFuture = started.get_future();

    auto queue = std::make_shared<BlockingQueue>();
    auto st = std::make_shared<ServerThread>(queue);

    st->SetBefore([&started]
                  { started.set_value(); });

    StartCommand(*st).execute();

    ASSERT_EQ(startedFuture.wait_for(2s), std::future_status::ready)
        << "поток не запустился";

    // Останавливаем поток, чтобы тест мог закончиться.
    queue->push(std::make_shared<HardStopCommand>(*st));
    st->Join();
}

// Написать тест, который проверяет, что после команды hard stop, поток завершается - 1 балл
TEST(ServerThreadTest, HardStopCommandStopsThread)
{
    std::promise<void> finished;
    std::future<void> finishedFuture = finished.get_future();

    auto queue = std::make_shared<BlockingQueue>();
    auto st = std::make_shared<ServerThread>(queue);

    st->SetAfter([&finished]
                 { finished.set_value(); }); //закрываем "трубу"

    auto cmd1 = std::make_shared<CommandMock>();
    auto cmd3 = std::make_shared<CommandMock>();

    EXPECT_CALL(*cmd1, execute()).Times(1); // должна выполниться
    EXPECT_CALL(*cmd3, execute()).Times(0); // не должна выполниться никогда

    queue->push(cmd1);
    queue->push(std::make_shared<HardStopCommand>(*st));
    queue->push(cmd3);

    StartCommand(*st).execute();

    ASSERT_EQ(finishedFuture.wait_for(2s), std::future_status::ready)   
        << "поток не завершился после hard stop";

    st->Join();
}


//Написать тест, который проверяет, что после команды soft stop, поток завершается только после того, как все задачи закончились - 2 балла
TEST(ServerThreadTest, SoftStopCommandExecuteAllQueueCommandsThenStopsThread)
{
    std::promise<void> finished;
    std::future<void> finishedFuture = finished.get_future();

    auto queue = std::make_shared<BlockingQueue>();
    auto st = std::make_shared<ServerThread>(queue);

    st->SetAfter([&finished]
                 { finished.set_value(); }); //закрываем "трубу"

    auto cmd1 = std::make_shared<CommandMock>();
    auto cmd3 = std::make_shared<CommandMock>();
    auto cmd4 = std::make_shared<CommandMock>();

    EXPECT_CALL(*cmd1, execute()).Times(1); // должна выполниться
    EXPECT_CALL(*cmd3, execute()).Times(1); // тоже должна
    EXPECT_CALL(*cmd4, execute()).Times(1); // тоже должна

    queue->push(cmd1);
    queue->push(std::make_shared<SoftStopCommand>(*st, queue));
    queue->push(cmd3);
    queue->push(cmd4);

    StartCommand(*st).execute();

    ASSERT_EQ(finishedFuture.wait_for(2s), std::future_status::ready)   
        << "поток не завершился после hard stop";

    st->Join();

    EXPECT_TRUE(queue->empty());
}