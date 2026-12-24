// The C++ examples' shared start: starts the runtime, opens a client on a state folder, logs in and waits until the
// client is in a star.
#ifndef EXAMPLES_LOGIN_HPP
#define EXAMPLES_LOGIN_HPP

#include <hslabs/hslabs.hpp>

#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

// Returns the client once it is in a star, or null after saying why.
inline std::unique_ptr<hslabs::Client> ExampleLogIn(const std::string &library, const std::string &state) {
    hslabs::Client::Start(library);
    std::unique_ptr<hslabs::Client> client = hslabs::Client::Open(state);
    hslabs::Outcome connecting = client->Connect();
    if (!connecting) {
        std::cerr << "not connecting: " << connecting.Reason << "\n";
        return nullptr;
    }
    // The login and the first star go on in the steps: one a frame, about two minutes at most.
    for (int frame = 0; frame < 120 * 60; frame++) {
        client->Step();
        hslabs::Connection state = client->State();
        if (state.Lost) {
            std::cerr << "connection lost: " << state.LostText << "\n";
            return nullptr;
        }
        if (state.LoggedIn && state.Star != 0 && !state.InTransition) return client;
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
    }
    std::cerr << "no star after two minutes\n";
    return nullptr;
}

#endif
