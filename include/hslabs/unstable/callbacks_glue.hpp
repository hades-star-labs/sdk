// How the game reaches Callbacks (callbacks.hpp): an object of a class of this library's own deriving from
// Logic.LogicCallbacks, in LogicCallbacks.Instance, and one deriving from client_lib.ClientLog.ClientLogProvider, in
// ClientLog.m_provider, made through the layer's NewDerived (callbacks_aot.cpp). It passes the game's calls to the
// functions here, which hand them to the active Callbacks (callbacks.cpp).
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>

#include <functional>

namespace hslabs::unstable::callbacks_glue {

// Made once, by the build's own code.
game::Object *NewGameCallbacks();
game::Object *NewConsoleLog();

// The game's calls, as LogicCallbacks declares them (the parameters the client has no use for left out).
void OnServerConnectionLost(int reason);
void ReloadGame();
void OnPlayerLoggedIn();
void OnSolarSystemDataReceived(game::Object *system);
void OnWhiteStarSearchStatusRetrieved(game::Object *message);
void HandleFutureCommandsList(game::Object *message);
void SaveCSVFile(game::String *fileName, game::String *data);
void OnSimpleInfoReceived(int type, bool error, game::String *tid);
void OnCommandFailed(game::String *tid);
void OnShipJumpFailed(int failCode);
void DebugLogMessage(game::String *message);
void DebugError(game::String *message);
// ClientLogProvider.log.
void ClientLog(game::String *message);

// The send gate: hooks the one method every outgoing message passes through in this build, which then sends a message
// only when `gate` says yes (a program's own rules for what may go out). The first call hooks; a later one replaces
// the gate.
void GateSending(std::function<bool(game::Object *message)> gate);

// ClientApplication.ConnectToGameServer's two delegates, made by the build's own code: a System.Action calling
// SocialLoginFailed and a System.Action`1<System.Int32> calling Connected, both of program.cpp.
struct ConnectionDelegates {
    game::Object *socialLoginFailed;
    game::Object *connected;
};
ConnectionDelegates NewConnectionDelegates();
void SocialLoginFailed();
void Connected(int serverIndex);

}  // namespace hslabs::unstable::callbacks_glue
