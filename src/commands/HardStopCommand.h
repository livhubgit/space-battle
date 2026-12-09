#pragma once


#include "commands/Command.h"
#include "threads/ServerThread.h"

class HardStopCommand : public Command
{
public:
    explicit HardStopCommand(ServerThread &st);
    void execute() override;

private:
    ServerThread &m_st;
};