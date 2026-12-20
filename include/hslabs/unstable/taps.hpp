// The message taps: every message's plain bytes, sent and received, as the client encrypts and decrypts them, for a
// program that records a session. The bytes are the game build's own format, so they are in the unstable tier.
//
// Nothing that carries a login reaches the taps: the login, the handshake, a new account and the device link messages
// (Withheld) come with their type and size and no bytes.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <cstdint>
#include <functional>
#include <vector>

namespace hslabs::unstable::taps {

/// One message, as the taps give it.
struct Message {
    bool FromServer = false;     ///< received; false for sent
    int Type = 0;                ///< its type (LogicMessage's ushort)
    std::vector<uint8_t> Plain;  ///< its type then its body, as encrypted or decrypted; empty when withheld
    int WireBytes = 0;           ///< its size encrypted
    bool Withheld = false;       ///< a message that carries a login, whose bytes are not given
};

/// Sets the taps' listener, called on the connection's threads for each message, sent ones only once the send gate let
/// them through; an empty one stops the calls. The listener it replaces is returned, for a program to put back.
std::function<void(const Message &)> OnMessage(std::function<void(const Message &)> listener);

/// Whether a message of this type carries a login, and so is withheld.
bool Withheld(int type);

}  // namespace hslabs::unstable::taps
