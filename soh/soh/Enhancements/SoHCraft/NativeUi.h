#pragma once
#include <z64.h>

namespace sohcraft {
inline bool NativeTextActive(const MessageContext& message) {
    return message.msgLength != 0 &&
        ((message.msgMode >= MSGMODE_TEXT_START && message.msgMode <= MSGMODE_TEXT_DELAYED_BREAK) ||
         (message.msgMode >= MSGMODE_TEXT_AWAIT_NEXT && message.msgMode <= MSGMODE_TEXT_CLOSING) ||
         message.msgMode == MSGMODE_OCARINA_AWAIT_INPUT || message.msgMode == MSGMODE_PAUSED);
}
inline bool NativeTextAcceptsInput(const MessageContext& message) {
    return message.msgMode == MSGMODE_TEXT_DISPLAYING || message.msgMode == MSGMODE_TEXT_AWAIT_INPUT ||
           message.msgMode == MSGMODE_TEXT_AWAIT_NEXT || message.msgMode == MSGMODE_TEXT_DONE ||
           message.msgMode == MSGMODE_OCARINA_AWAIT_INPUT;
}
inline int NativeUiAxis(bool positive, bool negative) { return 60 * (int(positive) - int(negative)); }
}
