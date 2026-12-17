#include "StartCommand.h"

StartCommand::StartCommand (ServerThread &st) : m_st(st) {}


void StartCommand::execute()
{
    m_st.Start();
}