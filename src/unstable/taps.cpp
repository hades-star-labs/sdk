#include <hslabs/unstable/taps.hpp>

#include <hslabs/unstable/client/messages.hpp>
#include <hslabs/unstable/crypto.hpp>

#include <mutex>
#include <set>
#include <utility>

namespace hslabs::unstable::taps {

namespace {

std::mutex lock;
std::function<void(const Message &)> current;

void Pass(bool fromServer, const std::vector<uint8_t> &plain, int wireBytes) {
    std::function<void(const Message &)> listener;
    {
        std::lock_guard guard(lock);
        listener = current;
    }
    if (!listener) return;
    Message message;
    message.FromServer = fromServer;
    message.Type = messages::TypeOf(plain);
    message.WireBytes = wireBytes;
    message.Withheld = Withheld(message.Type);
    if (!message.Withheld) message.Plain = plain;
    listener(message);
}

}  // namespace

bool Withheld(int type) {
    using namespace messages;
    static const std::set<int> types{
        RequestNewAccount.Type(),      RequestLogin.Type(),
        TryLoginWithSocialInfo.Type(), LoginResult.Type(),
        RequestConnection.Type(),      RequestConnectionResponse.Type(),
        RequestNewLinkCode.Type(),     NotifyClientOfLinkCode.Type(),
        LinkToDeviceWithCode.Type(),   LinkToDeviceWithCodeNoExistingAccount.Type(),
        FoundOtherBoundAccount.Type(),
    };
    return types.count(type) > 0;
}

std::function<void(const Message &)> OnMessage(std::function<void(const Message &)> listener) {
    std::lock_guard guard(lock);
    static bool passing = false;
    std::function<void(const Message &)> previous = std::exchange(current, std::move(listener));
    if (current && !passing) {
        passing = true;
        // AES-CBC with PKCS#7 padding adds 1 to 16 bytes, up to the next whole block.
        crypto::OnSent(
            [](const std::vector<uint8_t> &plain) { Pass(false, plain, (int)(plain.size() / 16 + 1) * 16); });
        crypto::OnReceived([](const std::vector<uint8_t> &plain, int wireBytes) { Pass(true, plain, wireBytes); });
    }
    return previous;
}

}  // namespace hslabs::unstable::taps
