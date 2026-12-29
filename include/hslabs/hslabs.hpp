// The SDK's C++ API: the game's client, its actions and its views, by the ids the game gives ships and objects. The C
// API (hslabs.h) is a thin layer over it, and says the same in C.
//
// Everything is called on the client's thread: the one that called Client::Start. A program steps the client about
// every frame (Client::Step) and acts between steps, as the game's UI handles its input between frames. Each action
// and view works on the star the client is in now, for the player logged in.
//
// Actions are the game's buttons. With `send` false an action makes the game's own checks and sends nothing; with true
// it also sends the order through the client's own checks, as the UI does. Nothing an action sends is anything the
// game's UI would not send.
#pragma once

#include <hslabs/common/account.hpp>
#include <hslabs/rebuilt_star.hpp>
#include <hslabs/views.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <utility>

namespace hslabs {

/// What became of an action or a call to the client.
enum class Result {
    Planned = 0,   ///< an action: the game's checks take it; nothing sent (send false)
    Ok = 0,        ///< a call that sends nothing: done
    Sent = 1,      ///< sent to the server; on a forecast, scheduled into its copy
    Refused = 2,   ///< the game would not send it: the outcome's reason says why
    NotSent = 3,   ///< the game's checks took it, then the client did not send it
    NotFound = 4,  ///< no such ship or object in the star the client is in
    NoStar = 5,    ///< the client is in no star, or not logged in
    Failed = 6     ///< an error inside the library: the outcome's reason says what
};

/// An action's result, what it costs and, when refused, why.
struct Outcome {
    Result Status = Result::Failed;       ///< what became of it
    int HydrogenFP3 = 0;                  ///< what it costs, in thousandths of hydrogen; a refusal too, once priced
    int Ships = 0;                        ///< a jump: how many ships jump
    bool VisitsTarget = false;            ///< a jump with follow: the program then visits the star jumped to
    int64_t TargetStar = 0;               ///< a jump: the star it jumps to
    int Credits = 0;                      ///< what it costs in credits; a refusal too, once priced
    int Crystals = 0;                     ///< what it costs in crystals; a refusal too, once priced
    int Seconds = 0;                      ///< a scan, or a planet or building upgrade: how long it takes
    int Scanner = 0;                      ///< a scan: the scanner's object id
    int Shipments = 0;                    ///< a trade dialog order: the shipments it loads or unloads
    std::string Reason;                   ///< why it was refused or failed, in the game's words when it has them
    std::optional<std::string> ReasonId;  ///< the game's text id for the refusal (TID_...), when it gives one
    /// A planned or sent order: its command, as SendGate's Message::Command names it (such as "UpgradeBuilding").
    std::string Command;

    /// Planned or sent.
    explicit operator bool() const { return Status == Result::Planned || Status == Result::Sent; }
};

/// How the trade dialog sorts the shipments offered (Load All and Load Similar follow its order).
/// The form of a module to install: plain, or its dark or light quantum form (the add-module item's buttons).
enum class ModuleForm { Plain = 0, Dark = 1, Light = 2 };

/// A diplomacy permission of your star: other players picking up artifacts in it, or dropping them off.
enum class ArtifactPermission { PickUp = 0, DropOff = 1 };

/// The chat window's pages: the star system the client is in, and the player's corporation.
enum class ChatPage { StarSystem = 0, Corporation = 1 };

enum class ShipmentSort { DistanceAscending = 0, DistanceDescending = 1, RewardAscending = 2, RewardDescending = 3 };

/// The client's connection, as Client::State reads it.
struct Connection {
    bool Connected = false;        ///< Connect was called and the client has not left
    bool LoggedIn = false;         ///< the server took the login
    int StarsLoaded = 0;           ///< how many stars' data the client has taken
    bool InTransition = false;     ///< on its way to another star
    int64_t Star = 0;              ///< the star the client is in, or 0
    int64_t QuantumStar = 0;       ///< the corporation's Quantum Star, once the server has said, or 0
    bool Lost = false;             ///< the server ended the connection or it failed: close the client
    int LostReason = 0;            ///< the game's code for why
    bool LostFinal = false;        ///< connecting again would not help, or would take the account from whoever plays it
    bool Maintenance = false;      ///< the server is in maintenance
    bool ReloadRequested = false;  ///< the server sent new data tables: close the client and open it again
    std::string LostText;          ///< the reason in words
    bool StatusReceived = false;   ///< the server has sent the corporation's star status (AskForStarStatus asks)
    std::vector<int64_t> WhiteStars;  ///< the White Stars the corporation is in, as the last status gave them
    bool VisitRefused = false;        ///< the server would not open the star last visited (SolarSystemFailedToLoad)
};

/// What became of a ship in a fight, as RecordFights follows it.
enum class FightEventKind {
    Kill,    ///< a Cerberus ship destroyed, credited to the player the game gives the kill's influence
    Loss,    ///< a player's Transport, Miner or Battleship destroyed
    Jump,    ///< a player's Transport, Miner or Battleship new in the star
    Refresh  ///< one destroyed and back (Refresh Ship)
};

/// One event of a fight.
struct FightEvent {
    FightEventKind Kind = FightEventKind::Kill;  ///< what happened
    std::string Ship;                            ///< its data name, such as "Battleship"
    int Level = 0;                               ///< its level
    int64_t Owner = 0;                           ///< its player; 0 for a Cerberus ship
    int64_t By = 0;  ///< a kill: the player credited; a loss: the player who last damaged it; else 0
    int Cost = -1;   ///< a jump or refresh: the hydrogen it cost, at the player's own highest Red Star level; -1
                     ///< while that level is unknown (AskForMembers gives the corporation's), and for the rest
};

/// What one player dealt, took and gathered while RecordFights was on.
struct FightTally {
    int64_t Player = 0;             ///< the player
    int64_t ToCerberus = 0;         ///< hit points dealt to Cerberus ships
    int64_t ToBases = 0;            ///< hit points dealt to Cerberus bases
    int64_t Received = 0;           ///< hit points the player's ships took from Cerberus
    int64_t HydrogenMined = 0;      ///< hydrogen the player's Miners took from fields
    int64_t HydrogenUploaded = 0;   ///< hydrogen a Hydrogen Upload module gave the player
    int64_t HydrogenDelivered = 0;  ///< hydrogen a Miner delivered at the player's planet
};

/// A message the client is about to send, as the send gate sees it.
struct OutgoingMessage {
    int Type = 0;         ///< its type (LogicMessage's ushort), such as the one that carries an order
    std::string Name;     ///< its class, such as "LogicMessageAddCommand"
    std::string Command;  ///< for an order, its type, such as "SetStaticObjectWaypoint"; empty for other messages
    int Target = -1;      ///< for an order, the object the game names for it, such as a moved ship's fleet; -1 when it
                          ///< names none (Depart Now) and for other messages
};

/// Sets the send gate, for every client in the process: each message goes out only when `gate` returns true, after the
/// client's own checks. A program uses it to narrow what may be sent, never to widen it, as nothing reaches the server
/// but what the client itself sends. `gate` runs on the connection's thread and must not block; a message is refused
/// when it throws. An empty gate lets everything through again.
void SetSendGate(std::function<bool(const OutgoingMessage &)> gate);

/// A message the client sent or received, as the message listener gives it.
struct ConnectionMessage {
    bool FromServer = false;  ///< received; false for sent
    int Type = 0;             ///< its type (LogicMessage's ushort)
    std::string Name;         ///< its class, such as "LogicMessageSolarSystemData"; "unknown" for a type the game
                              ///< does not make
    /// Its type then its body, as the client encrypts or decrypts it; empty when withheld. The body is in the game
    /// build's own format, which this API does not keep stable.
    std::vector<uint8_t> Bytes;
    int WireBytes = 0;      ///< its size encrypted
    bool Withheld = false;  ///< a message that carries a login (the login, the handshake, a new account, a device
                            ///< link), whose bytes are not given
};

/// Sets the message listener, for every client in the process, called on the connection's threads with each message
/// sent and received, a sent one only once the send gate let it through: for a program that records its sessions. The
/// listener must not block for long; an empty one stops the calls. It is the unstable tier's message listener
/// (hslabs::unstable::taps::OnMessage): setting either replaces the other.
void SetMessageListener(std::function<void(const ConnectionMessage &)> listener);

/// What speeding up that many seconds costs in crystals, as the speed-up buttons price it
/// (LogicGlobals.GetNumPremiumCurrencyForTime), read from the game's tables, which stay loaded in the process once a
/// client has loaded them: for a program that prices between logins. None before any client has loaded them.
std::optional<int> CrystalsForSeconds(int seconds);

struct SimAccess;

/// The game's client: a connection and its login. One at a time, made by Open and left when destroyed.
class Client {
public:
    /// Loads the game's Android library (the user's own copy), makes its name index from it (under a second), and
    /// starts the game's runtime on the calling thread, which is the client's thread from then on, for the process's
    /// life. Once per process, before anything else. Throws std::runtime_error with why when it cannot. Optional:
    /// without it, Open, LinkDevice and CreateAccount start the runtime from the game folder the environment's
    /// HSLABS_GAME names, its libHs.App.Android.so, on the calling thread.
    static void Start(const std::string &library);

    /// Opens a client on a state folder: its data tables in `<state>/csv` and its account in `<state>/login.info`
    /// (written by LinkDevice or CreateAccount), or the login the environment gives in its place: HSLABS_ACCOUNT, or
    /// the file HSLABS_ACCOUNT_FILE names (such as a Docker secret), holding `<account id>:<password>`.
    /// `reportAndroid`: the client tells the server it runs on Android, as the game's Android build does; otherwise as
    /// the game's standalone build. Throws std::runtime_error when the runtime has not started and cannot start from
    /// HSLABS_GAME, a client is open already, or the client cannot be made.
    static std::unique_ptr<Client> Open(const std::string &state, bool reportAndroid = false);

    /// Links an account from the Link Device code the game shows on it, writing `<state>/login.info`: a spare account
    /// of the library's own, made on the first link and kept in `<state>/spare`, takes the code. Blocks until linked,
    /// refused or stopped; `stop`, when set, is asked now and then on a thread of the library's own, and stops it by
    /// returning true. Not while a client is open. Throws std::runtime_error with why when it does not link.
    static void LinkDevice(const std::string &state, const std::string &code, std::function<bool()> stop = {});

    /// Makes a new account, as the game starts a new game, and writes its login to `<state>/login.info`. The server
    /// makes a new player, named from the game's list of default names. Refuses when `<state>/login.info` holds an
    /// account already. Blocks until made, failed or stopped; `stop` as for LinkDevice. Not while a client is open.
    /// Throws std::runtime_error with why when it makes none.
    static void CreateAccount(const std::string &state, std::function<bool()> stop = {});

    /// Signs in to the account bound to a Steam account, as the game's Steam build logs in, and writes its login to
    /// `<state>/login.info`. `ticket` is a login ticket Steam gave Hades Star for that account
    /// (ISteamUser::GetAuthSessionTicket, as the game asks for one: up to 1024 bytes), taken while it is still valid.
    /// Never makes an account. Refuses when `<state>/login.info` holds an account already. Blocks until signed in,
    /// failed or stopped; `stop` as for LinkDevice. Not while a client is open. Throws std::runtime_error with why when
    /// it does not sign in; keep the ticket out of logs.
    static void SignInWithSteamTicket(const std::string &state, const std::vector<uint8_t> &ticket,
                                      std::function<bool()> stop = {});

    /// The account in `<state>/login.info`, for a program to be given it in HSLABS_ACCOUNT or HSLABS_ACCOUNT_FILE in
    /// place of the folder: account::Format writes it as `<account id>:<password>`. Offline: it reads the folder only.
    /// Keep the login out of logs. Not while a client is open. Throws std::runtime_error when the folder holds no
    /// account the client can read.
    static account::Login ExportAccount(const std::string &state);

    /// The client's startup encryption is the AES key and IV every connection uses until the server's session key. The
    /// library never gives them out; these two calls check for them instead, to keep them out of what is published.
    /// Both start the runtime from HSLABS_GAME as Open does, and throw std::runtime_error when they cannot.
    ///
    /// Its fingerprint: the first 12 hex digits of SHA-256 over the key then the IV, to tell builds' keys apart.
    static std::string StartupKeyFingerprint();
    /// Whether `data` holds the startup key or IV: raw, in hex (either case) or in base64.
    static bool HoldsStartupKey(const void *data, size_t size);

    /// Leaves, when connected, and hands the game's front end back as it was before Open.
    ~Client();
    Client(const Client &) = delete;
    Client &operator=(const Client &) = delete;

    /// @name The connection
    ///@{
    /// Whether the state folder holds an account the client can log in with.
    bool HasAccount() const;
    /// Connects and logs in as the game's standalone build does. The login goes on in Step; State says how it went.
    /// Sent once connecting; NotFound when the folder holds no account; Refused when connected already.
    Outcome Connect();
    /// One frame of the game's front end (ClientApplication.Update): at most one message from the server handled, the
    /// star ticked up to the server's latest checkpoint, the checksum the server asks for sent, then the outcomes of
    /// the orders sent noted.
    void Step();
    /// The connection's state now.
    Connection State() const;
    /// Visits a star, as the game's star map does: the client leaves the star it is in and opens that one, and the
    /// server may refuse.
    Outcome VisitStar(int64_t star, bool send);
    /// Gives up a visit under way, as the game does when a star does not open (ModeManager.CancelTransition): the
    /// client stays in the star it is in. Sends nothing. Refused when no visit is under way.
    Outcome StopVisit();
    /// Asks the server for the corporation's star status (LogicMessageAskForWhiteStarStatus, as the game's White Star
    /// screen does): the Quantum Star's id and the White Stars it is in, which State then gives.
    Outcome AskForStarStatus(bool send);
    /// Asks the server for the orders the corporation holds for later ticks of one of its White Stars
    /// (LogicMessageFutureCommandsForAllianceRequest, as the game's time machine does); HeldOrders then gives them.
    Outcome AskForHeldOrders(int64_t star, bool send);
    /// Asks the server for a corporation's member list (LogicMessageAskForAllianceInfo, as the corporation screen
    /// does); MemberLevels then gives each member's Red Star level.
    Outcome AskForMembers(int64_t corporation, bool send);
    /// Follows the fights in the stars the client ticks while on, as the game's own code destroys, builds and damages
    /// ships: the events TakeFightEvents gives and the tallies TakeFightTallies gives. Ships in the star when it
    /// starts, or after the server replaced the star, are taken as present. Sends nothing.
    void RecordFights(bool on);
    /// The fight's events in the client's star since the last call: a step of the tracker, made about every quarter
    /// second, on the program's thread. Empty while RecordFights is off.
    std::vector<FightEvent> TakeFightEvents();
    /// Each player's tally since the last call, then zeroed (but for a part of a unit of hydrogen mined).
    std::vector<FightTally> TakeFightTallies();
    /// The ships that left the client's star since the last call while RecordFights was on, in the order they left.
    std::vector<ShipDeparture> TakeDepartures();
    /// Records a replay of the client's star while on, sampled at each of its ticks as the game's own code ticks it,
    /// and started again whenever the client's star changes; frames older than keepSeconds are dropped as ReadReplay
    /// reads it (0 keeps them all). Sends nothing.
    void RecordReplay(bool on, double keepSeconds = 0);
    /// The replay recorded so far; none while RecordReplay is off or before the client's star has ticked.
    std::optional<hslabs::Replay> ReadReplay();
    /// A replay of one frame: the client's star as it is now (a forecast's copy on a forecast), with the player's own
    /// names, as the recorder samples a star; its clock is 0. None when the client is in no star. Sends nothing.
    std::optional<hslabs::Replay> ReadReplayNow() const;
    /// Records each fast-forward the client makes of its player's own star on arriving while on, as the game's own
    /// code works out the time nobody was logged in (LogicSolarSystem.FastForwardSystem); TakeFastForward gives each.
    void RecordFastForwards(bool on);
    /// The first fast-forward recorded and not yet taken; none when there is none.
    std::optional<FastForward> TakeFastForward();
    /// Each ship of the client's star as a rebuild follows it (RebuiltStar::Ships): its hull, last damager, a jump
    /// under way, destroyed, a drone's lifetime; by object id. Empty in no star.
    std::vector<RebuiltStar::Ship> ReadShipStates() const;
    /// A player's corporation as the client's star knows it (LogicPlayerInfo.AllianceID), 0 for none; nothing for a
    /// player the star does not list, or no star.
    std::optional<int64_t> PlayerCorporation(int64_t player) const;
    /// The held orders the last answer gave, by tick then in the answer's order, and how many answers have come.
    std::vector<HeldOrder> HeldOrders(int *answers = nullptr) const;
    /// Each corporation member's Red Star level (1 plus their highest Red Star) the answers to AskForMembers have
    /// given, by player id, for the process; and how many answers have come.
    std::map<int64_t, int> MemberLevels(int *answers = nullptr) const;
    ///@}

    /// @name Actions: the game's buttons, on the star the client is in
    ///@{
    /// Moves the player's ship to an object, as tapping the ship and then the object does. `departLater`: a Red
    /// Star's "depart later" answer, for a Miner at work or a loading transport.
    Outcome MoveShip(int ship, int destination, bool departLater, bool send);
    /// Removes the last waypoint of the ship's route (the HUD's clear waypoint).
    Outcome RemoveLastWaypoint(int ship, bool send);
    /// Departs at once, a ship waiting to depart.
    Outcome DepartNow(int ship, bool send);
    /// Cancels the departure of a ship waiting to depart, and its route.
    Outcome CancelDeparture(int ship, bool send);
    /// Activates the module in `slot` of the ship at `target` (an object's or ship's id), or at none (negative).
    Outcome ActivateModule(int ship, int slot, int target, bool send);
    /// Links the weapon in the slot of the player's ship (a Chain Ray) to the weapon of another ship, as pressing the
    /// module's button and picking the ship does. Refused as the game refuses the target: an enemy, out of range,
    /// with no weapon that links, supporting another, or linked by as many as it takes; and when linked already.
    Outcome LinkWeapon(int ship, int slot, int target, bool send);
    /// Unlinks the weapon in the slot of the player's ship from the ship it is linked to, as pressing its button
    /// while it is linked does.
    Outcome UnlinkWeapon(int ship, int slot, bool send);
    /// Jumps the ship through the gate it is docked at. `follow`: the player goes with it; `all`: every one of the
    /// player's ships docked at the gate jumps.
    Outcome Jump(int ship, bool follow, bool all, bool send);
    /// Loads a shipment offered where the transport is docked, by its shipment id.
    Outcome LoadShipment(int transport, int shipment, bool send);
    /// Unloads a shipment the transport carries, by its shipment id.
    Outcome UnloadShipment(int transport, int shipment, bool send);
    /// Load All: every shipment offered, in the trade dialog's order for `sort`, until the next does not fit.
    Outcome LoadAllShipments(int transport, ShipmentSort sort, bool send);
    /// Load Similar: the shipments offered bound where shipments aboard are bound, in the dialog's order, until the
    /// next does not fit.
    Outcome LoadSimilarShipments(int transport, ShipmentSort sort, bool send);
    /// Unload All: the shipments aboard, in the dialog's order, as many as the object docked at has room for.
    Outcome UnloadAllShipments(int transport, bool send);
    /// Loads an artifact (its shipment id) stored at a Quantum Star gate or an Artifact Storage Station onto a
    /// transport docked there: `transport`'s id, or negative for the first the dialog offers.
    Outcome LoadArtifact(int storage, int artifact, int transport, bool send);
    /// Unloads an artifact (its shipment id) a transport carries into the storage it is docked at; `transport` as for
    /// LoadArtifact.
    Outcome UnloadArtifact(int storage, int artifact, int transport, bool send);
    /// Deposits hydrogen at the player's own station for Quantum Transfer, the amount the dialog offers.
    Outcome DepositTransferHydrogen(int station, bool send);
    /// Turns Quantum Transfer on or off at the player's own station.
    Outcome SetQuantumTransfer(int station, bool enabled, bool send);
    /// Scans the sector at the game's hex coordinates (`q`, `r`) with the scanner the game finds for it, as the
    /// sector's own button does. Refused when no idle scanner of the player's is beside it, or the credits are short.
    Outcome ScanSector(int q, int r, bool send);
    /// Scans the sector with the player's scanner (its object id), as the scanner's explore button does. Refused when
    /// the scanner is busy, the sector explored, or the scanner not the one the game would reveal it with.
    Outcome ScanSectorWith(int scanner, int q, int r, bool send);
    /// Finishes at once, for crystals, the scan the player's scanner is making. Refused when the crystals are short.
    Outcome FinishScanNow(int scanner, bool send);
    /// Collects what the player's research station has finished: every item when `slot` is -1, as "claim all" does,
    /// or the item in `slot`, as its "view results" does. Refused when nothing there is ready.
    Outcome ClaimResearch(int station, int slot, bool send);
    /// Programs the player's Miner: the sectors (q, r) in the order it clears them, exactly as many as it can be given,
    /// each explored, none twice, not the star's own and not one with Cerberus, as the program screen takes them.
    Outcome SetMinerProgram(int miner, const std::vector<std::pair<int, int>> &sectors, bool send);
    /// Links the player's warp lane hub to another of the player's hubs, as the hub's link button does; the outcome
    /// gives the hydrogen it costs. Refused as the game refuses, and when the hydrogen is short; a refusal by the
    /// star's check of the link (with the game's text id) or for want of hydrogen (with none) still gives the cost.
    Outcome LinkWarpLanes(int hub, int other, bool send);
    /// The player's saved designs the replace loadout list offers for the ship: their indexes in the player's design
    /// library.
    std::vector<int> DesignsForShip(int ship);
    /// Refits the player's ship from one of the designs DesignsForShip gives, as picking it in the replace loadout
    /// list does. Refused where the game offers no refit, and by the game's checks.
    Outcome RefitFromDesign(int ship, int design, bool send);
    /// Unlinks the player's warp lane hub from the hub it is linked to, as the hub's unlink button does. Refused as the
    /// game refuses: a hub not linked, or a lane not yet active.
    Outcome UnlinkWarpLane(int hub, bool send);
    /// Relinks every warp lane of the star's that is unlinked, as the star dialog's relink button does; the outcome
    /// gives the hydrogen it costs. Refused when there is none to relink, and when the hydrogen is short.
    Outcome RelinkAllWarpLanes(bool send);
    /// Upgrades the player's building a level, as its upgrade button does; the outcome gives the credits it costs.
    /// Refused by the game's checks, and when the credits are short.
    Outcome UpgradeBuilding(int building, bool send);
    /// Buys a building of the data type (such as "ShortRangeScanner") at a place in the star, in the game's units, as
    /// the build list and picking the place do; a building bought in pairs (a warp lane hub) takes its second place
    /// too. The outcome gives the credits it costs. Refused as the build list and the placement refuse.
    Outcome BuyBuilding(const std::string &type, views::Point at, std::optional<views::Point> second, bool send);
    /// Finishes the construction or upgrade of the player's building at once, as its speed up button does; the outcome
    /// gives the crystals it costs. Refused when nothing is being built there and when the crystals are short.
    Outcome FinishConstructionNow(int building, bool send);
    /// Cancels the construction of the player's building, as its cancel button does; the game refunds part of its cost.
    Outcome CancelConstruction(int building, bool send);
    /// Moves the player's building to a place in the star, in the game's units, as its move button and the place
    /// tapped do; the outcome gives the hydrogen it costs. Refused as the button and the placement refuse, and when
    /// the hydrogen is short.
    Outcome MoveBuilding(int building, views::Point to, bool send);
    /// Colonises a planet in the player's own Yellow Star, as its colonise button does; the outcome gives the credits
    /// it costs. Refused by the game's checks (a ship of the player's must be docked at it) and when the credits are
    /// short.
    Outcome ColonizePlanet(int planet, bool send);
    /// Upgrades the player's planet a level, as its upgrade button does; the outcome gives the credits it costs.
    /// Refused by the game's checks (the Red Star scanner's level among them) and when the credits are short.
    Outcome UpgradePlanet(int planet, bool send);
    /// Finishes the colonising or upgrade of the player's planet at once, as its finish now button does; the outcome
    /// gives the crystals it costs. Refused when nothing is under way and when the crystals are short.
    Outcome FinishPlanetUpgradeNow(int planet, bool send);
    /// Renames the player's ship, as its info dialog's rename does. Refused for a drone or the corporation's flagship,
    /// a ship below the level that may be renamed, its own name, and a name the game does not take (3 to 16
    /// characters).
    Outcome RenameShip(int ship, const std::string &name, bool send);
    /// Renames the player's planet or building, as its info dialog's rename does. Refused for one the game does not
    /// let be renamed, the name it shows already, and a name the game does not take (3 to 16 characters).
    Outcome RenameObject(int object, const std::string &name, bool send);
    /// Disbands the player's ship, as its info dialog's abandon button does: the ship is gone. Refused where the
    /// button is missing (the flagship, a ship about to jump or only for the White Star, a Blue Star).
    Outcome DisbandShip(int ship, bool send);
    /// Switches the auto-activation of the module in a slot of the player's ship on or off, as the ship's info
    /// dialog's checkbox does; the dialog offers it for Stealth and Vengeance. Refused for another module and when it
    /// is already as asked.
    Outcome SetModuleAutoActivate(int ship, int slot, bool on, bool send);
    /// Installs a module of the data type (such as "Stealth") in a slot of the player's ship, at the level the player
    /// has it, plain or in its dark or light quantum form, as the ship upgrade dialog's add-module list does; an empty
    /// type takes the slot's module out (not a weapon). Refused as the list refuses: a drone, the flagship or a ship
    /// about to jump; a type of another slot kind, not unlocked or on the ship at that level; a quantum form not
    /// researched; and the game's check (the player's own star, the ship not moving).
    Outcome InstallModule(int ship, int slot, const std::string &type, ModuleForm form, bool send);
    /// Swaps the modules of two slots of the player's ship, as dragging one slot onto the other in the ship upgrade
    /// dialog does. Refused for slots of different kinds, both empty, or the same slot.
    Outcome SwapModules(int ship, int slot, int other, bool send);
    /// Builds a ship of the data type (such as "Transport") at the player's shipyard, at the level researched, for
    /// credits, as the build list's item does; with a design (an index into the player's saved designs, -1 for none)
    /// it comes fitted to it. Refused without a shipyard of the player's in the star, for a type the list does not
    /// show or a design not for the type, by the game's check, and when credits are short (the UI offers to buy them).
    Outcome BuildShip(const std::string &type, int design, bool send);
    /// Gives a planet of the player's another look (an index into its type's looks), as the customise screen's apply
    /// button does, for the crystals the game asks (none for a look unlocked). Refused for the look it has or one out
    /// of range, by the game's check (the player's own Yellow Star), and when crystals are short.
    Outcome CustomizePlanet(int planet, int appearance, bool send);
    /// Gives the player's star another look (an index into the Yellow Star's looks), as the customise screen's apply
    /// button does; its own look again is free and puts it back from a Platinum look. Platinum looks are a
    /// subscription's, not orders, and are refused.
    Outcome CustomizeStar(int appearance, bool send);
    /// Rushes the Quantum Star's dark reveal by 1, 8 or 24 hours, as its status page's rush buttons do, for crystals.
    /// Refused outside the player's corporation's Quantum Star, in a flare-up, for hours the star cannot be rushed by,
    /// without a gate of the player's there, and when crystals are short.
    Outcome RushQuantumStarReveal(int hours, bool send);
    /// Refreshes a ship of the player's docked at their gate in the Quantum Star in a flare-up (its hull and the
    /// modules used there), as its radial button does, for the hydrogen a jump there costs. Refused where the button
    /// is missing, with nothing to refresh, or away from the gate.
    Outcome RefreshQuantumStarShip(int ship, bool send);
    /// Teleports the shipments in the sector (q, r) with the player's Shipment Relay, as its activate button, the
    /// sector picked and the relay dialog do, at a bonus level from 0 to the relay's own (-1: the relay's own), for
    /// the hydrogen the game asks per shipment. Refused without a relay, for a sector still teleporting or with no
    /// shipments, a level the dialog does not offer, by the game's check, and when hydrogen is short.
    Outcome ActivateShipmentRelay(int q, int r, int level, bool send);
    /// Starts the player's Star Harvester, as its button does; free. Refused without a harvester, while it is built or
    /// cools down, and by the game's check (it runs already, no Short Range Scanner to collect with).
    Outcome ActivateStarHarvester(bool send);
    /// Sends the rocket fired by the player's ship `ship` on to the object `to`, as the rocket's add-waypoint button
    /// and the place picked do; free. Only a Delta Rocket takes a waypoint, once. Refused with no such rocket in
    /// flight, and by the game's check (a place the rocket may not go).
    Outcome SetProjectileWaypoint(int ship, int to, bool send);
    /// Switches a diplomacy permission of the player's star, as a switch in the diplomacy panel of `contact` (a
    /// player's id the player has relations with) does; free. Refused with no relations, a switch already as asked,
    /// and by the game's check.
    Outcome SetArtifactPermission(int64_t contact, ArtifactPermission permission, bool allow, bool send);
    /// Sends a chat line to a page, as the chat window's send button does (ChatContainer.OnSendButtonClicked): to the
    /// star system the client is in, or to the corporation. The line is trimmed as the window trims it. Refused for an
    /// empty line, one of Globals.MaxChatLineLength or more, a star whose chat the window keeps closed to the player (a
    /// Yellow Star neither theirs nor a friend's, a Blue Star, a White Star of other corporations, a star whose own rule
    /// refuses), and with no corporation for the corporation page. Free.
    Outcome SendChat(ChatPage page, const std::string &text, bool send);
    /// Whether the game takes a place for a new building of the data type (such as "WarpLaneHub"), as the placement
    /// checks each place tapped: Ok when it does, Refused with the game's reason when not. Only the place, apart from
    /// the build list's limits that BuyBuilding also checks. Sends nothing.
    Outcome CheckBuildingPlace(const std::string &type, views::Point at) const;
    /// Repairs the player's ship at once, as its repair now button does; the outcome gives the crystals it costs.
    /// Refused by the game's checks (it must be docked where it heals, and hurt) and when the crystals are short.
    Outcome RepairShipNow(int ship, bool send);
    /// Finishes the research in a slot of the player's research station at once, as the item's rush button does; the
    /// outcome gives the crystals it costs.
    Outcome FinishResearchNow(int station, int slot, bool send);
    /// Finishes every research at the player's station at once and collects it all, as the dialog's finish all button
    /// does; the outcome gives the crystals it costs.
    Outcome FinishAllResearchNow(int station, bool send);
    /// Salvages the artifact in a slot of the player's research station for credits instead of researching it, as the
    /// item's salvage button does.
    Outcome SalvageResearch(int station, int slot, bool send);
    /// Salvages for credits every artifact aboard the ships docked at the player's research station, as the dialog's
    /// salvage all button does.
    Outcome SalvageShipArtifacts(int station, bool send);
    /// Swaps two items of the player's research queue, by slot, as dragging one onto the other in the research dialog
    /// does.
    Outcome SwapResearch(int station, int a, int b, bool send);
    /// What a jump to the corporation's Quantum Star costs the ship, in whole hydrogen, for a player of the given Red
    /// Star level (1 + their highest Red Star), as the game reckons it; -1 for no such ship.
    int QuantumStarJumpCost(int ship, int redStarLevel);
    /// Swaps the places of two artifacts (their shipment ids) stored in the storage the player manages, as dragging
    /// one onto the other does.
    Outcome SwapStoredArtifacts(int storage, int artifact, int other, bool send);
    /// Locks an artifact (its shipment id) stored in the storage the player manages against pickup, or allows pickup
    /// again.
    Outcome LockStoredArtifact(int storage, int artifact, bool locked, bool send);
    ///@}

    /// @name Views
    ///@{
    /// The star the client is in, as it knows it now; none when it is in no star. Throws std::runtime_error on an
    /// error inside the library.
    std::optional<views::StarView> ReadStar() const;
    /// The player logged in; none when the client is in no star. Throws as ReadStar does.
    std::optional<views::PlayerView> ReadPlayer() const;
    /// The star's generation counter now, read alone: what a scan reveals its sector from, as StarView::Counter
    /// gives it. Cheaper than ReadStar for a loop that follows each roll, such as a forecast's step. None when the
    /// client is in no star. Throws as ReadStar does.
    std::optional<int> Counter() const;
    /// The warp lane hubs a move of the ship to an object would fly through, in order, as the client's own lane
    /// search (WarpLanePathfinding) gives them to the move MoveShip makes: empty for a straight flight, none when the
    /// game has no move there or the client is in no star. Throws as ReadStar does.
    std::optional<std::vector<int>> MovePath(int ship, int destination) const;
    /// The leg from one object's dock to another's as the game's client flies it: through the warp lanes its search
    /// takes, the jumps between linked hubs free, else straight. None for no such object or when the client is in no
    /// star. Throws as ReadStar does.
    std::optional<views::LegView> Leg(int from, int to) const;
    /// The sector at a point as the star's hex grid places it (LogicHexGridMap.GetSectorAtPosition), as its (q, r);
    /// none outside the grid or when the client is in no star. Throws as ReadStar does.
    std::optional<std::pair<int, int>> SectorAt(views::Point position) const;
    /// The sectors a Shipment Drone launched in a sector can reach: the sector itself and each the game's lane search
    /// finds accessible from it (FindAllAccessibleSectorsFrom) by a direct warp lane path (FindDirectWarpLanePath)
    /// that Cerberus does not hold, in the search's order. None for no such sector or when the client is in no star.
    /// Throws as ReadStar does.
    std::optional<std::vector<std::pair<int, int>>> DroneSectors(int q, int r) const;
    /// The shipment slots a ship would have in one of the player's saved designs, as the design's hold is counted:
    /// the ship's job capacity at its level and each module's ExtraTradeSlots at the player's unlock level of it.
    /// None for no such ship or design or when the client is in no star. Throws as ReadStar does.
    std::optional<int> DesignHold(int ship, int design) const;
    /// The data tables' checksum the client sends the server when it connects (CsvHashes.OverallMD5), as 32 lowercase
    /// hexadecimal digits: it names the set of tables the client runs. Empty for a client that holds no tables, such
    /// as a forecast. Throws when the game's code fails.
    std::string TablesChecksum() const;
    /// What speeding up that many seconds costs in crystals, as the speed-up buttons price it
    /// (LogicGlobals.GetNumPremiumCurrencyForTime). Throws as ReadStar does.
    int CrystalsForSeconds(int seconds) const;
    /// The player's saved designs, as the replace loadout list offers them, in the library's order; none when the
    /// client is in no star. Throws as ReadStar does.
    std::optional<std::vector<views::DesignView>> ReadDesigns() const;
    /// The game's tables a plan reads: the Yellow Star sectors a scan can reveal, planet types, building types and
    /// planet upgrades. They need no star; throws as ReadStar does.
    views::TablesView ReadTables() const;
    /// The rows of an object's info screen, as the client's info dialog lists them for the player (each object's
    /// FillInfoItems): so far a planet's and a building's; empty for an object whose rows the view does not give yet. None for no such
    /// object or when the client is in no star. Throws as ReadStar does.
    std::optional<std::vector<views::InfoRowView>> ReadInfo(int object) const;
    /// What buying a building of `type` (a building type's name, such as "Scanner") costs in the client's star now;
    /// none when the client is in no star or there is no such type. Throws as ReadStar does.
    std::optional<views::BuildingQuoteView> QuoteBuilding(const std::string &type) const;
    /// A chat page's lines, oldest first, as the chat window keeps them from what the server sends (at most
    /// Globals.MaxChatMessages): the star system page's for the star the client is in, else none. Needs no step.
    std::vector<views::ChatLineView> ReadChat(ChatPage page) const;
    ///@}

    /// @name Replaying a recording
    ///@{
    /// A message a recording kept (its bytes, as the message listener gave them) handed to the client as its
    /// connection hands what it receives: a recorded login and star data put a client that never connected in that
    /// star, to read, act on as a plan and forecast from. Only before Connect; a client that replayed a message stays
    /// offline, and Connect refuses it. Ok; NotFound for bytes that are no message of the game's; Refused for a client
    /// that connected or a forecast.
    Outcome Replay(const std::vector<uint8_t> &bytes);
    ///@}

    /// The library's own state for this client.
    struct Impl;

private:
    explicit Client(std::unique_ptr<Impl> impl);
    friend struct Impl;
    friend struct SimAccess;  // hslabs/sim.hpp's forecasts
    std::unique_ptr<Impl> impl_;
};

}  // namespace hslabs
