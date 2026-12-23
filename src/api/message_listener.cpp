// The stable message listener: the unstable taps, with each message's class named.
#include <hslabs/hslabs.hpp>
#include <hslabs/unstable/client/messages.hpp>
#include <hslabs/unstable/taps.hpp>

#include <memory>
#include <utility>

namespace hslabs {

void SetMessageListener(std::function<void(const ConnectionMessage &)> listener) {
    namespace taps = unstable::taps;
    if (!listener) {
        taps::OnMessage(nullptr);
        return;
    }
    auto held = std::make_shared<std::function<void(const ConnectionMessage &)>>(std::move(listener));
    taps::OnMessage([held](const taps::Message &message) {
        ConnectionMessage given;
        given.FromServer = message.FromServer;
        given.Type = message.Type;
        given.Name = unstable::messages::NameOf(message.Type);
        given.Bytes = message.Plain;
        given.WireBytes = message.WireBytes;
        given.Withheld = message.Withheld;
        (*held)(given);
    });
}

}  // namespace hslabs
