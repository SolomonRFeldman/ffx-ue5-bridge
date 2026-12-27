#include "Channels/FFXChannelLog.h"

const FFFXLogFile& FFXChannelLog::Get()
{
    static const FFFXLogFile Log(TEXT("Channels.log"));
    return Log;
}
