#pragma once


#include "commands/Command.h"
#include "threads/ServerThread.h"

class StartCommand : public Command
{
public:
    explicit StartCommand(ServerThread &st);
    void execute() override;

private:
    ServerThread &m_st;
};