#include "HardStopCommand.h"

HardStopCommand::HardStopCommand (ServerThread &st) : m_st(st) {}


void HardStopCommand::execute()
{
    m_st.Stop();
}