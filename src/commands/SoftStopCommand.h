#pragma once


#include "commands/Command.h"
#include "threads/ServerThread.h"

class SoftStopCommand : public Command
{
public:
    SoftStopCommand(ServerThread &st, std::shared_ptr<BlockingQueue> q);
    void execute() override;

private:
    ServerThread &m_st;
    std::shared_ptr<BlockingQueue> m_q;
};