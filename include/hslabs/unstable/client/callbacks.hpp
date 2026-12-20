// The callbacks Logic and client_lib make into the game's front end, for a client with no screen. It keeps what a
// program acts on, does what the game's own front end (UnityCallbacks) does that the client library needs, and leaves
// the rest to LogicCallbacks' empty defaults.
//
// Callbacks holds the state and the handling; the game reaches it through hooks on the game's methods that make the
// calls (callbacks_glue.hpp), set up by Use. Most calls come on the thread running
// ClientApplication.Update; the end of a connection can also come from the connection thread.
#pragma once

#include <hslabs/unstable/tier.hpp>

#include <hslabs/unstable/game.hpp>
#include <hslabs/unstable/client/held_orders.hpp>

#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace hslabs::unstable {

/// The game's front-end callbacks for a client with no screen, and what they said (see the file's opening comment).
class Callbacks {
public:
    /// Callbacks that keep the data tables the server sends in the folder `tables`.
    explicit Callbacks(std::string tables) : tables_(std::move(tables)) {}
    /// The game's calls to the client's LogicCallbacks then reach no object until another Use.
    ~Callbacks();
    Callbacks(const Callbacks &) = delete;
    Callbacks &operator=(const Callbacks &) = delete;

    /// Makes the game's LogicCallbacks.Instance call this object, and the client library's log go to the program's.
    void Use();
    /// The Callbacks the game's calls reach now, or null.
    static Callbacks *InUse();

    /// The first reason given for losing the connection: a login result code (LogicMessageLoginResult), 100 plus a
    /// LogicMessageDisconnectForReason reason, or a negative network failure.
    std::optional<int> LostReason() const;
    /// The server sent new data tables: the client is to be made again.
    bool ReloadRequested() const;
    /// The server took the login.
    bool LoggedIn() const;
    /// How many stars' data the client has taken.
    int StarsLoaded() const;
    /// The corporation's Quantum Star, once the server has said, or 0.
    int64_t QuantumStarId() const;
    /// The White Stars the corporation is in now (MatchedStarIds), as the last status gave them.
    std::vector<int64_t> WhiteStarIds() const;
    /// The server has sent the corporation's White Star status.
    bool StatusReceived() const;
    /// The corporation's orders held for later ticks in its White Star, as the last answer gave them, and how many
    /// answers have come.
    std::vector<held_orders::HeldOrder> HeldOrders() const;
    /// How many answers about held orders have come.
    int HeldAnswers() const;
    /// The server would not open the star asked for (SolarSystemFailedToLoad).
    bool VisitRefused() const;
    /// Sets or clears VisitRefused, as before asking for a star.
    void SetVisitRefused(bool refused);
    /// Why linking a device was refused, as the server's info type gave it.
    std::optional<std::string> LinkRefusal() const;
    /// Forgets everything said, for a new connection.
    void Reset();

    /// @name What the game calls, each named for the LogicCallbacks method it stands for
    ///@{
    void OnServerConnectionLost(int reason);                       ///< the connection ended, for `reason`
    void ReloadGame();                                             ///< the server sent new data tables
    void OnPlayerLoggedIn();                                       ///< the login was taken
    void OnSolarSystemDataReceived(game::Object *system);          ///< a star's data arrived
    void OnWhiteStarSearchStatusRetrieved(game::Object *message);  ///< the White Star status arrived
    void HandleFutureCommandsList(game::Object *message);          ///< the held orders arrived
    /// The server sends the tables whose checksums differ from the client's at login, then the client library reloads.
    void SaveCsvFile(const std::string &fileName, const std::string &data);
    /// Parameters are not printed: some info types carry other players' names.
    void OnSimpleInfoReceived(const std::string &type, bool error, const std::string &tid);
    void OnCommandFailed(const std::string &tid);      ///< the client refused an order, with the game's text id
    void OnShipJumpFailed(int failCode);               ///< a jump failed, with the game's code
    void DebugLogMessage(const std::string &message);  ///< the client library's log
    void DebugError(const std::string &message);       ///< the client library's errors
    ///@}

    /// Exception.ToString starts with the type's full name, such as "System.ObjectDisposedException: Cannot access a
    /// disposed object.", which is how the client library's catch blocks pass exceptions to debug_logMessage.
    static bool IsException(const std::string &message);
    /// client_lib's own log (ClientLog), first lines only: some lines end in a stack trace. The line it writes at login
    /// carries the account ID, which is printed without it.
    static void ClientLogLine(const std::string &message);

private:
    mutable std::mutex lock_;
    std::string tables_;
    std::optional<int> lostReason_;
    bool reloadRequested_ = false;
    bool loggedIn_ = false;
    int starsLoaded_ = 0;
    int64_t quantumStarId_ = 0;
    std::vector<int64_t> whiteStarIds_;
    bool statusReceived_ = false;
    bool visitRefused_ = false;
    std::vector<held_orders::HeldOrder> heldOrders_;
    int heldAnswers_ = 0;
    std::optional<std::string> linkRefusal_;
};

/// The corporation's Quantum Star as the last login's status gave it (Callbacks::QuantumStarId), 0 before any or for
/// none: for code that has no Callbacks of its own.
int64_t LastQuantumStarId();

}  // namespace hslabs::unstable
