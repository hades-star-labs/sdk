// Views: read-only snapshots of what the client knows of a star, for a program to decide what to do. Each is plain
// data, copied out of the game's objects on the client's thread, holding nothing of the game's: it stays valid after
// the star ticks on, and says what it was at its tick (`Subtick`). Reading sends nothing and changes nothing.
//
// What a player may do now is the game's own answer, as the actions get it: a module's readiness is the check its
// button makes (actions::CheckModule), a ship's route includes the orders in flight as the move helper predicts it.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace hslabs::views {

/// A position in the star, in the game's units.
struct Point {
    int X = 0;  ///< across
    int Y = 0;  ///< up
};

/// The game's star types (LogicSolarSystem.GetStarType).
enum class StarType { Other = -1, Yellow = 0, Red = 1, White = 2, Blue = 3, Corporation = 4 };

/// A shipment or artifact, as the trade dialog and the artifact dialog list it.
struct ShipmentView {
    int Id = 0;                        ///< its shipment id (ShipmentUid)
    int Destination = 0;               ///< the object it is bound for; -1 for none, as an artifact's
    int Reward = 0;                    ///< the credits it pays on delivery
    int Slots = 0;                     ///< the hold it takes (GetSlotsUsed)
    bool Relic = false;                ///< a relic
    std::optional<int> ArtifactLevel;  ///< an artifact's level, from 0; none for a plain shipment or a relic
    int64_t PickupRestrictedTo = 0;    ///< the player only who may pick it up, or 0 for anyone
    int ResourceType = 0;              ///< what its reward is paid in (ShipmentResourceType), 0 for credits
    bool PaidCrystal = false;          ///< a shipment paid in crystals (IsPaidCrystalShipment)
    bool EverBoosted = false;          ///< an artifact boost was ever applied to it (HasEverBeenAppliedArtifactBoost)
    /// For an artifact: the module slot type it researches into (LogicModuleData.ModuleSlotType), by value and name;
    /// -1 and empty for none.
    int ArtifactSlotType = -1;
    std::string ArtifactSlotTypeName;  ///< the slot type by the game's name
    int ArtifactCreditReward = 0;      ///< for an artifact: the credits its research pays (CreditResearchReward)
    int ArtifactResearchSeconds = 0;   ///< for an artifact: the time its research takes (TimeToResearchInSec)
    int ArtifactYield = 0;             ///< for an artifact: its yield bonus (ArtifactYieldBonus)
    bool QuantumArtifact = false;      ///< for an artifact: a quantum one (it has QuantumData)
    bool QuantumBoosted = false;       ///< a quantum boost was ever applied to it (HasEverBeenQuantumBoosted)
    int QuantumCredits = 0;            ///< the Quantum Credits it pays (QuantumCreditReward)
    int64_t Origin = 0;                ///< the player it came from (ShipmentOriginPlayerId), or 0
};

/// A player as a star names them (LogicPlayerInfo).
struct PlayerInfoView {
    int64_t Id = 0;        ///< PlayerID
    std::string Name;      ///< PlayerName
    int RedStarLevel = 0;  ///< 1 + their highest Red Star as the star knows it (RSLevel); 0 when it does not
};

/// A line of a chat page (LogicStreamEntry): a player's chat line, or a notice the page shows among them, such as a
/// shared star view or a corporation member joining.
struct ChatLineView {
    int64_t Id = 0;                        ///< ID, the server's
    std::string Type;                      ///< EntryType by the game's name, such as "ChatLine" or "AllianceJoin"
    std::optional<PlayerInfoView> Sender;  ///< sender, when the entry has one
    int64_t SentMilliseconds = 0;          ///< dateSent, as Unix milliseconds
    std::string Text;                      ///< entryLine
    int Channel = 0;                       ///< Channel
    int IntParam = -1;                     ///< IntParam: what a notice is about, by its type
    int64_t LongParam = -1;                ///< LongParam: a shared view's star, for one
    std::string StringParam;               ///< StringParam
};

/// An artifact in a building's storage, at its position there.
struct StoredArtifactView {
    int Position = 0;       ///< its place in the storage's list
    ShipmentView Artifact;  ///< the artifact
    bool Locked = false;    ///< locked against pickup (DisablePickup)
};

/// A module fitted to a ship.
struct ModuleView {
    std::string Type;       ///< the module's data name, such as "Miner"
    int Slot = 0;           ///< its place among the ship's module slots
    int Level = 0;          ///< from 0 (ZeroBasedUpgradeLevel)
    int CooldownTicks = 0;  ///< ActivateCooldownTimer
    int ActiveTicks = 0;    ///< ActiveEffectTimer
    /// For the viewing player's own ships: the module's button now, before a target is picked.
    bool Ready = false;
    std::string NotReady;                   ///< why not, in the game's words when it has them
    std::optional<std::string> NotReadyId;  ///< the game's text id for why not (TID_...), when it gives one
    /// A Mining slot's module that speeds mining (ModuleSlotType Mining, HasMiningSpeedModifier), such as Mining Boost.
    bool SpeedsMining = false;
    /// For the viewing player's own ships: the player has unlocked the module (the tech manager's
    /// GetModuleBaseUnlockLevel is 0 or more).
    bool Unlocked = false;
    /// It launches a Shipment Drone: its data gives the drone a delivery bonus (DroneDeliveryBonus).
    bool LaunchesDrone = false;
    /// Its button asks for a target first, an object picked on the map (LogicModule.NeedsTarget).
    bool NeedsTarget = false;
};

/// A point of a ship's route.
struct WaypointView {
    int ObjectId = -1;  ///< the object it ends at, or -1 for a point in space
    Point Position;     ///< where it is
};

/// A warp lane hub's lane (LogicWarpLaneComponent).
struct WarpLaneView {
    int LinkedTo = -1;             ///< the hub it is linked to, or -1 (m_linkedObjectId)
    int LastLinkedTo = -1;         ///< the hub it was last linked to, or -1 (m_lastLinkedObjectId)
    int ActivationTicksLeft = -1;  ///< while its link is active, the ticks it stays so; negative once it has lapsed
                                   ///< or before it was ever active (m_activationTicksRemaining)
    int ActivationSeconds = 0;     ///< how long a link stays active (LogicGlobals.WarpLaneActivationTimeHrs)
};

/// A building's construction or upgrade under way.
struct ConstructionView {
    int SecondsLeft = 0;   ///< GetRemainingConstructionOrUpgradeTimeInSeconds
    int SecondsInAll = 0;  ///< the time the work takes in all
};

/// A building's sector scanner (LogicSectorScannerComponent).
struct ScannerView {
    std::optional<std::pair<int, int>> Target;  ///< while it scans: the sector it reveals (q, r)
    int TicksLeft = -1;                         ///< while it scans: the ticks until the sector is revealed; else -1
    int SecondsLeft = -1;                       ///< the same in whole seconds
    int ScanSeconds = 0;                        ///< the time a scan takes at the building's level (SectorUnlockTime)
};

/// A Cerberus base: its hull and shield now, and the player it can be hurt by.
struct CerberusBaseView {
    int HP = 0;                                  ///< m_hp
    int Shield = 0;                              ///< m_shield
    std::optional<PlayerInfoView> VulnerableTo;  ///< VulnerableToPlayer, when it is set against one
};

/// A building's artifact transfer (LogicArtifactTransferComponent), as a Quantum Star's gates have.
struct TransferView {
    int HydrogenDeposit = 0;  ///< HydrogenDeposit
    bool Auto = false;        ///< AutoTransferEnabled
};

/// A moon and its orbit round its planet (LogicOrbitComponent): its angle, in whole degrees, moves 359 a period, and
/// it sits at the centre plus the radius at that angle, anticlockwise.
struct MoonView {
    int Size = 0;           ///< get_MoonSize
    int Planet = -1;        ///< the planet it orbits (m_orbitingPlanetId)
    Point Center;           ///< the orbit's centre
    int Radius = 0;         ///< the orbit's radius
    int Angle = 0;          ///< its angle now
    int PeriodSeconds = 0;  ///< the time a turn takes
};

/// A slot of a research station (LogicResearchComponent.ResearchItem), in the station's order.
struct ResearchSlotView {
    int Slot = 0;                          ///< its place, as the research actions take it
    std::optional<ShipmentView> Artifact;  ///< the artifact in it, when one is
    int TicksLeft = 0;                     ///< the ticks its research takes still
    bool UnderResearch = false;            ///< being researched now
    bool ReadyToCollect = false;           ///< finished, waiting to be collected
};

/// A module of a saved design.
struct DesignModuleView {
    int Slot = 0;         ///< the ship's slot it goes in
    std::string Type;     ///< the module's data name
    int QuantumType = 0;  ///< the game's quantum type of the module (LogicShipDesign.ModulesQuantumTypes)
};

/// One of the player's saved designs (LogicShipDesign), as the replace loadout list offers it.
struct DesignView {
    int Index = 0;                          ///< its place in the player's design library, as refits take it
    std::string Name;                       ///< the name the player gave it, as saved
    std::string ShipType;                   ///< the ship's data name it is for, such as "Miner"
    std::vector<DesignModuleView> Modules;  ///< its modules, in the design's order
};

/// What a revealed sector is: its row of the game's sector table (LogicYellowStarSectorData).
struct SectorDataView {
    int Index = 0;                         ///< its row (LogicSector.SectorDataIndex)
    std::string Name;                      ///< the row's name, such as "SL4_1"
    std::vector<std::string> PlanetTypes;  ///< the planets it holds, by data name, such as "gas_lv2"
    int Bases = 0;                         ///< the Cerberus bases it holds (NumBases)
    bool BlueStarAnomaly = false;          ///< it holds the Blue Star anomaly
};

/// A sector of the star's hex grid, by the game's axial coordinates.
struct SectorView {
    int Q = 0;                           ///< its column (LogicSector.q)
    int R = 0;                           ///< its row (LogicSector.r)
    Point Center;                        ///< its middle
    bool Explored = false;               ///< the player has revealed it (IsVisibleByPlayer)
    bool Cerberus = false;               ///< Cerberus holds it (HasCerberus)
    int ScannedBy = -1;                  ///< the player's scanner revealing it now, or -1
    int ScanSecondsLeft = 0;             ///< when one is: the seconds until it is revealed
    std::optional<SectorDataView> Data;  ///< once revealed: what it is
    std::vector<int> PlanetsAndMoons;    ///< the ids of its planets and moons, in the game's order
    std::vector<int> AsteroidFields;     ///< the ids of its asteroid fields, in the game's order
    std::vector<int> Buildings;          ///< the ids of its buildings, in the game's order
    /// Hidden from the player but next to one of their idle scanners, which could reveal it (CanBeUnlocked).
    bool Scannable = false;
    /// The ticks until an asteroid field next grows back in it (m_ticksRemainingForNextAsteroidSpawn).
    int NextFieldTicks = 0;
};

/// What a Miner is doing (its LogicMiningComponent).
struct MinerView {
    bool Mining = false;                              ///< mining a field now
    std::optional<std::pair<int, int>> MiningSector;  ///< the sector it mines in, when mining
    int TargetField = -1;                             ///< the asteroid field it last made for, or -1
    int HydrogenFP3 = 0;                              ///< hydrogen aboard, in thousandths
    int CapacityFP3 = 0;                              ///< its hold, in thousandths
    std::vector<std::pair<int, int>> Program;         ///< the sectors of its program, in order
    int ProgramLength = 0;                            ///< how many sectors a program of it takes
    /// Docked after unloading, waiting for the server's word on the hydrogen storage before it takes up its program
    /// again (m_waitingForHydrogenStatus).
    bool WaitingForStorage = false;
};

/// A ship's Shipment Drone module (the first of its modules that launches one) and the drone it would launch.
struct DroneBayView {
    int Slot = 0;  ///< the module's slot, as ActivateModuleOn takes it
    /// The hold of the drone it launches in this star: the spawned ship's job capacity at the module's level (the
    /// last level's past the table); 0 when it spawns no ship here (GetSpawnedShip).
    int Hold = 0;
    /// A launch's hydrogen, whole (LogicCommandActivateModule.GetActivationFuelCost).
    int LaunchHydrogen = 0;
    /// For the viewing player's own ships: the bonus the drone adds to each shipment it delivers, in percent, as the
    /// launch sets it: the module's DroneDeliveryBonus at its level, the Shipment Computer's
    /// WaypointShipmentRewardBonus and the drone's Trade Burst's TradeBurstShipmentBonus at the player's levels of them
    /// (GetShipmentDronePairModuleLevels); none when the player lacks either.
    std::optional<int> PayoutPercent;
};

/// A ship of the star.
struct ShipView {
    int Id = 0;          ///< its object id in the star, as the actions take it
    int64_t Owner = 0;   ///< the player it belongs to
    std::string Type;    ///< its data name, such as "Transport"
    int Level = 0;       ///< ShipUpgradeLevel
    bool Drone = false;  ///< a drone rather than a ship of the player's fleet
    /// For White Stars only (IsWSOnlyShip), or docked at the White Star Scanner for the corporation's search.
    bool WhiteStarOnly = false;
    Point Position;                   ///< where it is now
    int HP = 0;                       ///< its hull now
    int MaxHP = 0;                    ///< its hull when whole
    int DockedAt = -1;                ///< the object it is docked at, or -1
    bool Travelling = false;          ///< on its way along its route
    bool PreparingToDepart = false;   ///< waiting to depart (a Red Star's depart later, or loading)
    std::vector<WaypointView> Route;  ///< with the orders in flight, as the move helper predicts it
    std::vector<ShipmentView> Cargo;  ///< m_lstCarriedJobs
    std::vector<ModuleView> Modules;  ///< its modules, by slot
    std::optional<MinerView> Miner;   ///< for a Miner: what it is doing
    int HoldUsed = 0;                 ///< the shipment slots its cargo takes (GetTradeJobCapacity)
    int HoldSize = 0;                 ///< the shipment slots it has
    /// For a Shipment Drone: the hydrogen it carries (m_hydroOnBoard) and the seconds it has left.
    std::optional<std::pair<int, int>> ShipmentDrone;
    /// For the viewing player's own ships: the player's saved designs it wears, module for module
    /// (LogicShipDesign.MatchesShip), as design indexes.
    std::vector<int> Wears;
    /// The type of each of its module slots, empty ones included, in slot order (LogicModuleSlot.SlotType: the
    /// ModuleSlotType, as ModuleView.Slot counts the slots).
    std::vector<int> SlotTypes;
    /// A saved design can be put on it here now, as the ship screen offers its replace loadout button
    /// (LogicCommandReplaceShipModulesFromDesign.IsValidCommandForShip): refits allowed, a Yellow Star, its owner's
    /// ship, no jump pending, not a corporation flagship.
    bool Refittable = false;
    /// The hydrogen it uses per 5000 of distance, in thousandths, as a move is costed
    /// (LogicSetStaticObjectWaypointCommand.GetFuelUsePer5000Distance); 0 for a ship that is not a capital ship.
    int HydrogenPer5000 = 0;
    /// The hydrogen discount its Rush module gives a move in a Yellow Star, in percent, at the module's level
    /// (RushYSHydroDc); 0 with no Rush.
    int RushDiscount = 0;
    /// For a ship with a Shipment Drone module: the module and the drone it launches.
    std::optional<DroneBayView> DroneBay;
    /// For a Shipment Drone: where it was launched from (GetDockedRootPosition).
    std::optional<Point> DroneRoot;
};

/// The timer that makes an object's shipments (LogicShipmentGenerationComponent).
struct ShipmentTimerView {
    int TicksToNext = 0;      ///< the ticks until it next fires (m_ticksForNextShipment)
    int PeriodSeconds = 0;    ///< the time between firings at the object's level (GetShipmentGenerationPeriod)
    bool Generating = false;  ///< it makes shipments now: on, and no artifact here (CanGenerateShipmentsNow)
};

/// A leg between two objects as the game's client flies it: through the warp lanes its search (WarpLanePathfinding)
/// takes, else straight, a straight leg crossing a sector no one has explored being no leg the client sends.
struct LegView {
    std::vector<int> Hubs;           ///< the hubs flown through, in order; empty for a straight leg
    int64_t Distance = 0;            ///< the distance flown: through the hubs, their linked jumps free, or straight
    int Straight = 0;                ///< the straight distance between the docks (LogicVector2.distance)
    bool CrossesUnexplored = false;  ///< the straight line crosses a sector no one has explored
};

/// A planet, moon, station, building or other object of the star that is not a ship.
struct ObjectView {
    int Id = 0;                                              ///< its object id in the star, as the actions take it
    int64_t Owner = 0;                                       ///< the player it belongs to, or 0
    std::string Class;                                       ///< the game's class, such as "LogicPlanet"
    std::optional<std::string> Type;                         ///< its data name, when it has one
    Point Position;                                          ///< where it is
    std::vector<ShipmentView> Shipments;                     ///< offered there (m_lstTradeJobs)
    std::optional<std::vector<StoredArtifactView>> Storage;  ///< for a building that stores artifacts
    bool UnderConstruction = false;                          ///< a building being built or upgraded
    std::optional<WarpLaneView> Lane;                        ///< for a warp lane hub: its lane
    std::optional<std::vector<ResearchSlotView>> Research;   ///< for a research station: its slots
    std::optional<std::pair<int, int>> Sector;               ///< the sector it is in (q, r): the grid's cell nearest
    std::optional<int> Level;                                ///< a planet's or building's upgrade level, from 0
    std::optional<ConstructionView> Construction;            ///< a building's work under way
    std::optional<ScannerView> Scanner;                      ///< for a building that scans sectors
    std::optional<MoonView> Moon;                            ///< for a moon: its size and orbit
    std::optional<int> HydrogenLeft;  ///< for an asteroid field: the whole hydrogen left in it for the viewing player
    /// For an asteroid field: the hydrogen left in it for the viewing player, in thousandths
    /// (HydroQuantityRemainingFP3ForPlayer).
    std::optional<int> HydrogenLeftFP3;
    bool MakesShipments = false;  ///< it makes shipments (m_jobRefreshEnabled)
    int MaxShipments = 0;         ///< the most shipments it offers at once
    bool HoldsShipments = false;  ///< ships can leave shipments here (SupportsShipments)
    /// For one that holds shipments: the shipment slots free, overload allowed
    /// (LogicUnloadJobFromFleetCommand.GetFreeOutpostCapacity).
    int FreeRoom = 0;
    Point Dock;                                      ///< where a ship docks at it (GetDockPosition)
    std::optional<ShipmentTimerView> ShipmentTimer;  ///< for one that makes shipments: its timer
    /// It could make shipments now (CanGenerateShipmentsNow and CanGenerateShipmentsBecauseOfArtifacts).
    bool CanMakeShipmentsNow = false;
    int StorageMax = 0;                    ///< for a building that stores artifacts: the most it holds
    std::optional<TransferView> Transfer;  ///< for a building that transfers artifacts
    /// For a planet that boosts artifacts (LogicArtifact2xBoostComponent, the Quantum Star's Ice Planet): the most it
    /// boosts and how many it has.
    std::optional<std::pair<int, int>> ArtifactBoost;
    std::optional<CerberusBaseView> CerberusBase;  ///< for a Cerberus base
    bool Upgrading = false;  ///< a planet being colonised or upgraded (m_ticksLeftToColonizeOrUpgrade)
};

/// A gate of a Quantum Star (LogicQuantumStarIncomingGate), a corporation member's way in.
struct QuantumGateView {
    int Object = 0;                        ///< the gate's object (GateObjectID)
    std::optional<PlayerInfoView> Member;  ///< the member it is for; none for a free slot
    bool Boosts = false;                   ///< quantum boosts are on during a flare-up
};

/// A Quantum Star's own data (LogicQuantumStarInstanceData).
struct QuantumStarView {
    int Level = 0;                       ///< StarLevel
    int64_t Alliance = 0;                ///< the corporation it is (AllianceID)
    int TicksToReveal = 0;               ///< TicksRemainingUntilDarkNebulaAreaIsRevealed
    int TicksToConceal = 0;              ///< TicksRemainingUntilDarkNebulaAreaIsConcealed
    int DaysPerReveal = 0;               ///< NumDaysPerReveal
    int HoursRushed = 0;                 ///< NumHoursAlreadyRushed
    int Supernova = 0;                   ///< SupernovaTimestamp
    int64_t LastTotalHydrogen = 0;       ///< LastFlareupTotalHydro
    int64_t LastCollectedHydrogen = 0;   ///< LastFlareupCollectedHydro
    int ShipmentMultiplierFP = 0;        ///< ShipmentValueMultiplierFP
    int ShipmentsCollected = 0;          ///< ShipmentsCollectedOnLastFlareup
    int BasesDestroyed = 0;              ///< CerberusBasesDestroyedCounter
    bool ShowIcePlanet = false;          ///< ShowIcePlanetOnNextFlareup
    std::vector<QuantumGateView> Gates;  ///< m_lstGates
};

/// An entry of a star's log (LogicStarSystemLogEntry).
struct LogEntryView {
    std::string Type;                       ///< the entry's type, by the game's name (LogEntryType)
    int Time = 0;                           ///< Timestamp
    std::optional<PlayerInfoView> Player;   ///< PlayerInfo, when set
    int64_t PlayerId = 0;                   ///< the older player id field, for an entry with no PlayerInfo
    std::optional<PlayerInfoView> Player2;  ///< PlayerInfo2, when set
    int Object = 0;                         ///< ObjectID
    int Data = 0;                           ///< DataIdx
    Point Position;                         ///< Position
    int Channel = 0;                        ///< ChannelIdx
};

/// The Blue Star anomaly of a Yellow Star.
struct AnomalyView {
    int Id = 0;                                 ///< its object id
    Point Position;                             ///< where it is
    std::optional<std::pair<int, int>> Sector;  ///< the sector it is in (q, r): the grid's cell nearest
};

/// A star as the client knows it at one tick.
struct StarView {
    int64_t Id = 0;                   ///< the star's id
    StarType Type = StarType::Other;  ///< its kind
    int64_t Owner = 0;                ///< the player who owns it, or 0
    int Subtick = 0;                  ///< the star's clock when read (m_currentSubtick)
    std::vector<ShipView> Ships;      ///< its ships, every player's
    std::vector<ObjectView> Objects;  ///< everything else in it
    std::vector<SectorView> Sectors;  ///< its hex grid's sectors, as the player knows them
    /// The star's generation counter (m_planetGenerationSeed): a scan reveals its sector from the value it has when
    /// the scan ends, and the star's events move it on.
    int Counter = 0;
    std::optional<AnomalyView> Anomaly;      ///< the Blue Star anomaly, when the star has one
    std::vector<int64_t> PlayersWithAccess;  ///< the players who may enter it, in the game's order
    std::vector<PlayerInfoView> Players;     ///< the players in it now (m_lstAllPlayersInThisSystem)
    std::optional<QuantumStarView> Quantum;  ///< for a Quantum Star: its own data
    std::vector<LogEntryView> Log;           ///< the star's log (SystemLog), oldest first
    /// The level of the owner's Red Star scanner, from 1; 0 without one.
    int RedStarScannerLevel = 0;
    /// The star's own name, as the HUD's star panel shows it (its LogicStar's m_customName); empty when it has none.
    std::string Name;
};

/// The player logged in.
struct PlayerView {
    int64_t Id = 0;             ///< the player's id, as owners give it
    int64_t HomeStar = 0;       ///< the player's own star, where the game starts them
    int Credits = 0;            ///< credits now
    int HydrogenFP3 = 0;        ///< hydrogen now, in thousandths
    std::string Name;           ///< the name the player goes by
    int Level = 0;              ///< the player's level, from 0 (the HUD shows one more)
    int XP = 0;                 ///< experience now
    int LevelXP = 0;            ///< the experience the level starts at
    int NextLevelXP = 0;        ///< the experience the next level starts at
    int CreditCap = 0;          ///< the credits storage holds
    int Hydrogen = 0;           ///< whole hydrogen now, as the HUD shows it
    int HydrogenCap = 0;        ///< the whole hydrogen storage holds
    int CreditsPerHour = 0;     ///< the hourly credit income, the corporation's bonus included
    int HydrogenPerHour = 0;    ///< the hourly hydrogen income, the corporation's bonus included
    int NextIncomeSeconds = 0;  ///< the seconds to the next hourly payment
    int Crystals = 0;           ///< crystals now
    int Ships = 0;              ///< the fleet slots in use
    int ShipSlots = 0;          ///< the fleet slots the player has
    int64_t Corporation = 0;    ///< the player's corporation (AllianceId); 0 for none
};

/// A row of the Yellow Star sector table (LogicYellowStarSectorData): what a scan can reveal. A scan reveals a fixed
/// row (Weight of 100 or more) first, in table order, else one of the unused rows at the lowest MinScannerLevel with
/// any unused, the star's random counter choosing.
struct YellowStarSectorRowView {
    int Index = 0;                         ///< its row of the table
    std::string Name;                      ///< such as "SL4_1"
    int Weight = 0;                        ///< Weight
    int MinScannerLevel = 0;               ///< MinScannerLevel
    bool BlueStarAnomaly = false;          ///< it holds the Blue Star anomaly (BSAnomaly)
    std::vector<std::string> PlanetTypes;  ///< the planets it holds, by planet type
    int Moons = 0;                         ///< its moons in all (NumMoons, summed)
    int AsteroidsMax = 0;                  ///< AsteroidsMax
    int HydrogenPerDay = 0;                ///< HydrogenPerDay
    int Bases = 0;                         ///< its Cerberus bases (NumBases)
    std::optional<std::string> BaseModel;  ///< its bases' model (BaseType's Model)
};

/// A planet type (LogicPlanetData).
struct PlanetTypeView {
    std::string Name;                 ///< such as "gas_lv2"
    int ColonizeCost = 0;             ///< ColonizeCost
    std::vector<std::string> Models;  ///< AppearanceModels
    /// The credit storage a planet of the type gives at each upgrade level, from 0 (GetBCStorageForPlanet).
    std::vector<int> CreditStorage;
};

/// A building type (LogicSpaceBuildingData), by level from 0.
struct BuildingTypeView {
    std::string Name;                ///< such as "Scanner"
    int Levels = 0;                  ///< NumLevels
    bool SeparatePerLevel = false;   ///< each one built is a level higher (SeparateBuildingPerLevel)
    std::vector<int> Costs;          ///< m_costs
    std::vector<int> BuildSeconds;   ///< m_ConstructionTimeSeconds
    std::vector<int> RedStarLevels;  ///< the Red Star level each needs (RSLevelReq)
    std::vector<int> ScanCosts;      ///< for a scanner: what a scan costs (SectorUnlockCost)
    std::vector<int> ScanSeconds;    ///< for a scanner: the time a scan takes (SectorUnlockTime)
};

/// A level of planet upgrade, as LogicGlobals gives it.
struct PlanetUpgradeView {
    int Cost = 0;          ///< GetCostForPlanetUpgrade
    int Seconds = 0;       ///< GetPlanetUpgradeTime
    int RedStarLevel = 0;  ///< the Red Star level it needs, 0 for none (GetRsLevelRequiredForPlanetUpgrade)
};

/// The game's tables a plan reads: the Yellow Star sectors, planet types, building types and planet upgrades.
struct TablesView {
    std::vector<YellowStarSectorRowView> YellowStarSectors;  ///< in table order
    std::vector<PlanetTypeView> PlanetTypes;                 ///< in table order
    std::vector<BuildingTypeView> BuildingTypes;             ///< in table order
    std::vector<PlanetUpgradeView> PlanetUpgrades;           ///< by level, from 0
    std::string RedStarScanner;                              ///< the Red Star scanner's building type
    int HydrogenUnit = 0;  ///< a unit of hydrogen in the game's fixed point (LogicEconomyManager.FuelFPUnit)
};

/// A row of an object's info screen, as the client's info dialog lists it (each object's FillInfoItems): the game's
/// text ids for its label, the hint its info button gives and the unit its value is wrapped in, and its value now and
/// at the next level, for the upgrade screen to show the change.
struct InfoRowView {
    /// How its value shows: a number, seconds as a time, a number as a percentage, or seconds to a reward as a time
    /// and, once due, as available now (TID_INFO_REWARD_AVAILABLE_NOW).
    enum class Kind { Count, Seconds, Percent, Countdown };
    /// The resource icon a row shows beside its value (the item's resourceIconIndex).
    enum Icon { None = -1, Credits = 0, Hydrogen = 1 };
    std::string Label;            ///< its label's text id
    std::string Description;      ///< the text id of its hint; empty for none
    std::string Unit;             ///< the text id its value is wrapped in, such as TID_INFO_VALUE_PER_DAY; empty for none
    Kind Value = Kind::Count;     ///< how its value shows
    int64_t Now = 0;              ///< its value now
    std::optional<int64_t> Next;  ///< its value at the next level, for a row the upgrade screen shows the change of
    int Of = 0;                   ///< the most a level row's value goes to ("3 / 12"); 0 for none
    int Resource = None;          ///< the icon beside its value
    bool Boosted = false;         ///< raised by a starter pack's shipment boost, as the row's pack icon shows
    bool UpgradeOnly = false;     ///< shown on the upgrade screen only, for what comes at the next level alone
};

/// What buying a building of a type costs in a star now, as the game's buy command works it out.
struct BuildingQuoteView {
    int Similar = 0;  ///< the player's buildings of the type in the star (GetNumSimilarBuildingsInSolarSystem)
    int Cost = 0;     ///< GetBuildingCost
    int Seconds = 0;  ///< GetBuildingConstructionTime
};

}  // namespace hslabs::views
