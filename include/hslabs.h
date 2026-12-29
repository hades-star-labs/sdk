/* The C API: the actions and views of the C++ one, for programs in C and for bindings in other languages.
 *
 * Every function is called on the client's thread, in the program's step, as the game's UI handles its input there.
 * Each acts on the star the client is in now and for the player logged in (ClientApplication.CurrentSolarSystem and
 * m_localPlayer), as the UI does.
 *
 * Actions are the game's buttons. With `send` 0 an action makes the game's own checks and sends nothing; with 1 it
 * also sends the order through the client's own checks, as the UI does. Each returns its result and, when `outcome`
 * is not null, fills it in. Nothing an action sends is anything the game's UI would not send.
 *
 * Views are read-only snapshots: plain data copied out at one tick, valid until freed, however the star ticks on.
 *
 * Text is UTF-8, NUL-terminated and cut to its buffer. No C++ exception leaves a function: an error inside the
 * library is HSLABS_FAILED, with its text in the outcome's reason. */
#ifndef HSLABS_H
#define HSLABS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The game's client: a connection and its login, opened with hslabs_open_client. */
typedef struct hslabs_client hslabs_client;

typedef enum hslabs_result {
    HSLABS_PLANNED = 0,   /**< an action: the game's checks take it; nothing sent (send 0) */
    HSLABS_OK = 0,        /**< a view: read */
    HSLABS_SENT = 1,      /**< sent to the server; on a forecast, scheduled into its copy */
    HSLABS_REFUSED = 2,   /**< the game would not send it: the outcome's reason says why */
    HSLABS_NOT_SENT = 3,  /**< the game's checks took it, then the client did not send it */
    HSLABS_NOT_FOUND = 4, /**< no such ship or object in the star the client is in */
    HSLABS_NO_STAR = 5,   /**< the client is in no star, or not logged in */
    HSLABS_FAILED = 6     /* an error inside the library: the outcome's reason says what */
} hslabs_result;

/** What became of an action, or why it failed. */
typedef struct hslabs_outcome {
    hslabs_result result;   /**< the same result the function returns */
    int hydrogen_fp3;       /**< what it costs, in thousandths of hydrogen; a refusal too, once priced */
    int ships;              /**< a jump: how many ships jump */
    int visits_target;      /**< a jump with follow: the game goes on to the star jumped to; the program visits it */
    int64_t target_star;    /**< a jump: the star it jumps to */
    char reason[512];       /**< why it was refused, in the game's words when it has them */
    char reason_id[128];    /**< the game's text id for the refusal (TID_...), or empty */
    int credits;            /**< what it costs in credits; a refusal too, once priced */
    int crystals;           /**< what it costs in crystals; a refusal too, once priced */
    int seconds;            /**< a scan, or a planet or building upgrade: how long it takes */
    int scanner;            /**< a scan: the scanner's object id */
    int shipments;          /**< a trade dialog order: the shipments it loads or unloads */
    char command[64];       /**< a planned or sent order: its command, as the send gate names it, or empty */
} hslabs_outcome;

/** How the trade dialog sorts the shipments offered (Load All and Load Similar follow its order). */
typedef enum hslabs_shipment_sort {
    HSLABS_SORT_DISTANCE_ASCENDING = 0,
    HSLABS_SORT_DISTANCE_DESCENDING = 1,
    HSLABS_SORT_REWARD_ASCENDING = 2,
    HSLABS_SORT_REWARD_DESCENDING = 3
} hslabs_shipment_sort;

/* ---- The client ---- */

/** Loads the game's Android library (the user's own copy), makes its name index from it (under a second), and starts
 * the game's runtime on the calling thread, which is the client's thread from then on, for the process's life. Once
 * per process, before anything else. Returns 0, or -1 with why in `error` (cut to `error_size`). Optional: without it, hslabs_open_client, hslabs_link_device and
 * hslabs_create_account start the runtime from the game folder the environment's HSLABS_GAME names, its
 * libHs.App.Android.so. */
int hslabs_start(const char *library, char *error, int error_size);

/** Opens a client on a state folder: its data tables in `<state>/csv` and its account in `<state>/login.info` (written by
 * hslabs_link_device or hslabs_create_account), or the login the environment gives in its place: HSLABS_ACCOUNT, or the
 * file HSLABS_ACCOUNT_FILE names (such as a Docker secret), holding `<account id>:<password>`. report_android: the client tells the server it runs on Android, as the game's Android build
 * does; otherwise as the game's standalone build. One client at a time. Starts the runtime from HSLABS_GAME when
 * hslabs_start was not called, on the calling thread. *client is null unless the result is HSLABS_OK. */
hslabs_result hslabs_open_client(const char *state, int report_android, hslabs_client **client,
                                 hslabs_outcome *outcome);
/** Leaves, when connected, and frees the client. */
void hslabs_close_client(hslabs_client *client);
/** Whether the client's state folder holds an account it can log in with. */
int hslabs_has_account(hslabs_client *client);

/** Connects and logs in as the game's standalone build does once connected. HSLABS_SENT once connecting: the login
 * goes on in hslabs_step, and hslabs_connection_state says how it went. HSLABS_NOT_FOUND when the folder holds no
 * account, HSLABS_REFUSED when connected already. */
hslabs_result hslabs_connect(hslabs_client *client, hslabs_outcome *outcome);

/** One frame of the game's front end (ClientApplication.Update): at most one message from the server handled, the star
 * ticked up to the server's latest checkpoint, the checksum the server asks for sent, then the outcomes of the orders
 * sent noted. Call it about every frame; the program acts between steps, on the same thread. */
void hslabs_step(hslabs_client *client);

/** The client's connection, as hslabs_connection_state reads it. */
typedef struct hslabs_connection {
    int connected;        /**< hslabs_connect was called and the client has not left */
    int logged_in;        /**< the server took the login */
    int stars_loaded;     /**< how many stars' data the client has taken */
    int in_transition;    /**< on its way to another star */
    int64_t star;         /**< the star the client is in, or 0 */
    int64_t quantum_star; /**< the corporation's Quantum Star, once the server has said, or 0 */
    int lost;             /**< the server ended the connection or it failed: close the client */
    int lost_reason;      /**< the game's code for why */
    int lost_final;       /**< connecting again would not help, or would take the account from whoever plays it */
    int maintenance;      /**< the server is in maintenance */
    int reload_requested; /**< the server sent new data tables: close the client and open it again */
    char lost_text[256];  /**< the reason in words */
    int status_received;  /**< the server has sent the corporation's star status (hslabs_ask_star_status asks) */
    int white_star_count; /**< how many White Stars the corporation is in, as the last status gave them */
    int64_t white_stars[8]; /**< the first of them, up to 8 */
    int visit_refused;    /**< the server would not open the star last visited */
} hslabs_connection;

/** The connection's state now. Returns 0, or -1 for a client whose state the library does not know. */
int hslabs_connection_state(hslabs_client *client, hslabs_connection *connection);

/** Gives up a visit under way, as the game does when a star does not open: the client stays in the star it is in.
 * Sends nothing. HSLABS_SENT; HSLABS_REFUSED when no visit is under way. */
hslabs_result hslabs_stop_visit(hslabs_client *client, hslabs_outcome *outcome);
/** Asks the server for the corporation's star status, as the game's White Star screen does: the Quantum Star's id and
 * the White Stars it is in, which hslabs_connection_state then gives. HSLABS_SENT, or HSLABS_PLANNED without send;
 * HSLABS_REFUSED when the client is not logged in. */
hslabs_result hslabs_ask_star_status(hslabs_client *client, int send, hslabs_outcome *outcome);
/** Asks the server for the orders the corporation holds for later ticks of one of its White Stars, as the game's time
 * machine does; hslabs_read_held_orders then gives them. Results as hslabs_ask_star_status. */
hslabs_result hslabs_ask_held_orders(hslabs_client *client, int64_t star, int send, hslabs_outcome *outcome);
/** Asks the server for a corporation's member list, as the corporation screen does; hslabs_read_member_levels then
 * gives each member's Red Star level. Results as hslabs_ask_star_status. */
hslabs_result hslabs_ask_members(hslabs_client *client, int64_t corporation, int send, hslabs_outcome *outcome);

/** An order a corporation holds for a later tick of its White Star. */
typedef struct hslabs_held_order {
    int subtick;       /**< the tick it runs at */
    int64_t player;    /**< whose it is */
    char command[64];  /**< its type, such as "SetStaticObjectWaypoint" */
    int target;        /**< the object it acts on, such as a moved ship's fleet; -1 for none */
} hslabs_held_order;

/** Reads the held orders the last answer gave, by tick then in the answer's order: at most capacity into orders,
 * *count set to how many there are and *answers to how many answers have come. HSLABS_OK. */
hslabs_result hslabs_read_held_orders(hslabs_client *client, hslabs_held_order *orders, int capacity, int *count,
                                      int *answers);
/** Reads each corporation member's Red Star level (1 plus their highest Red Star) the answers to hslabs_ask_members
 * have given, for the process: at most capacity players and levels, *count set to how many there are and *answers to
 * how many answers have come. HSLABS_OK. */
hslabs_result hslabs_read_member_levels(hslabs_client *client, int64_t *players, int *levels, int capacity, int *count,
                                        int *answers);

/** A star's replay as hslabs_read_replay gives it. */
typedef struct hslabs_replay hslabs_replay;

/** Records a replay of the client's star while on (1) or stops (0), sampled at each of its ticks as the game's own code
 * ticks it and started again whenever the client's star changes; frames older than keep_seconds are dropped as it is
 * read (0 keeps them all). Sends nothing. */
void hslabs_record_replay(hslabs_client *client, int on, double keep_seconds);
/** Reads the replay recorded so far. *replay is null unless the result is HSLABS_OK; HSLABS_NOT_FOUND while recording
 * is off or before the client's star has ticked. */
hslabs_result hslabs_read_replay(hslabs_client *client, hslabs_replay **replay);
/** Reads a replay of one frame: the client's star as it is now (a forecast's copy on a forecast), its clock 0, with no
 * recording needed. HSLABS_OK, or HSLABS_NO_STAR. */
hslabs_result hslabs_read_replay_now(hslabs_client *client, hslabs_replay **replay);
void hslabs_free_replay(hslabs_replay *replay);
/** The star the replay is of, and its clock: the seconds since recording began. */
void hslabs_replay_info(const hslabs_replay *replay, int64_t *star, double *clock);
/** The replay as JSON, in the replay format of the game's C# capture tool; valid until the replay is freed. */
const char *hslabs_replay_json(const hslabs_replay *replay);

/** Follows the fights in the stars the client ticks while on (1) or stops (0): the events and tallies the takes below
 * give. Ships in the star when it starts, or after the server replaced the star, are taken as present. Sends nothing. */
void hslabs_record_fights(hslabs_client *client, int on);

/** What became of a ship in a fight. */
typedef enum hslabs_fight_event_kind {
    HSLABS_FIGHT_KILL = 0,    /**< a Cerberus ship destroyed, credited to the player the game gives the kill's influence */
    HSLABS_FIGHT_LOSS = 1,    /**< a player's Transport, Miner or Battleship destroyed */
    HSLABS_FIGHT_JUMP = 2,    /**< a player's Transport, Miner or Battleship new in the star */
    HSLABS_FIGHT_REFRESH = 3  /**< one destroyed and back (Refresh Ship) */
} hslabs_fight_event_kind;

/** One event of a fight. */
typedef struct hslabs_fight_event {
    int kind;        /**< an hslabs_fight_event_kind */
    char ship[64];   /**< its data name, such as "Battleship" */
    int level;       /**< its level */
    int64_t owner;   /**< its player; 0 for a Cerberus ship */
    int64_t by;      /**< a kill: the player credited; a loss: the player who last damaged it; else 0 */
    int cost;        /**< a jump or refresh: the hydrogen it cost; -1 while the player's Red Star level is unknown */
} hslabs_fight_event;

/** What one player dealt, took and gathered while fights were recorded. */
typedef struct hslabs_fight_tally {
    int64_t player;             /**< the player */
    int64_t to_cerberus;        /**< hit points dealt to Cerberus ships */
    int64_t to_bases;           /**< hit points dealt to Cerberus bases */
    int64_t received;           /**< hit points the player's ships took from Cerberus */
    int64_t hydrogen_mined;     /**< hydrogen the player's Miners took from fields */
    int64_t hydrogen_uploaded;  /**< hydrogen a Hydrogen Upload module gave the player */
    int64_t hydrogen_delivered; /**< hydrogen a Miner delivered at the player's planet */
} hslabs_fight_tally;

/** Steps the fight tracker on the client's star (about every quarter second, between steps) and reads the events since
 * the last step: at most capacity into events, *count set to how many were written; those with no room wait for the
 * next call, before any new ones. HSLABS_OK; HSLABS_FAILED on an error. */
hslabs_result hslabs_take_fight_events(hslabs_client *client, hslabs_fight_event *events, int capacity, int *count);
/** Reads each player's tally since the last call, then zeroed (but for a part of a unit of hydrogen mined): at most
 * capacity, *count set to how many were written; those with no room wait for the next call. HSLABS_OK. */
hslabs_result hslabs_take_fight_tallies(hslabs_client *client, hslabs_fight_tally *tallies, int capacity, int *count);

/** How a ship left a star. */
typedef enum hslabs_departure_kind {
    HSLABS_LEFT_DESTROYED = 0,   /**< destroyed in combat */
    HSLABS_LEFT_EXPIRED = 1,     /**< destroyed otherwise: a drone at the end of its lifetime */
    HSLABS_LEFT_JUMPED_AWAY = 2, /**< jumped to another star */
    HSLABS_LEFT_DISBANDED = 3,   /**< disbanded by its player */
    HSLABS_LEFT_REMOVED = 4      /**< taken away by the star itself */
} hslabs_departure_kind;

/** A ship that left the client's star, as the game told it while it left. */
typedef struct hslabs_departure {
    int ship;             /**< its object id */
    int64_t owner;        /**< its player; 0 for Cerberus */
    char type[64];        /**< its data name, such as "Battleship" */
    int level;            /**< ShipUpgradeLevel, from 0 */
    int drone;            /**< 1 for a drone */
    int64_t last_damager; /**< the player the game credits; 0 for none */
    int how;              /**< an hslabs_departure_kind */
} hslabs_departure;

/** Reads the ships that left the client's star since the last call while fights were recorded, in the order they left:
 * at most capacity, *count set to how many were written; those with no room wait for the next call. HSLABS_OK. */
hslabs_result hslabs_take_departures(hslabs_client *client, hslabs_departure *departures, int capacity, int *count);
/** Reads a player's corporation as the client's star knows it, 0 for none. HSLABS_OK; HSLABS_NOT_FOUND for a player
 * the star does not list; HSLABS_NO_STAR. */
hslabs_result hslabs_read_player_corporation(hslabs_client *client, int64_t player, int64_t *corporation);

/** Visits a star, as the game's star map does (ModeManager.visitSystem): the client leaves the star it is in and opens
 * that one, and the server may refuse. */
hslabs_result hslabs_visit_star(hslabs_client *client, int64_t star, int send, hslabs_outcome *outcome);

/** Links an account from the Link Device code the game shows on it, writing `<state>/login.info`: a spare account of the
 * library's own, made on the first link and kept in `<state>/spare`, takes the code. Blocks until linked, refused or
 * stopped; `stop`, when not null, is asked now and then, on a thread of the library's own, with `context`, and stops it
 * by returning non-zero. Not while a client is open. Returns 0 once linked, or non-zero with why in `error`. */
int hslabs_link_device(const char *state, const char *code, int (*stop)(void *context), void *context, char *error,
                       int error_size);

/** Makes a new account, as the game starts a new game, and writes its login to `<state>/login.info`. The server makes a
 * new player, named from the game's list of default names. Refuses when `<state>/login.info` holds an account already.
 * Blocks until made, failed or stopped; `stop` as for hslabs_link_device. Not while a client is open. Returns 0 once
 * made, or non-zero with why in `error`. */
int hslabs_create_account(const char *state, int (*stop)(void *context), void *context, char *error, int error_size);

/** Signs in to the account bound to a Steam account, as the game's Steam build logs in, and writes its login to
 * `<state>/login.info`. `ticket` (`ticket_size` bytes, 1 to 1024) is a login ticket Steam gave Hades Star for that
 * account (ISteamUser::GetAuthSessionTicket, as the game asks for one), taken while it is still valid. Never makes an
 * account. Refuses when `<state>/login.info` holds an account already. Blocks until signed in, failed or stopped;
 * `stop` as for hslabs_link_device. Not while a client is open. Returns 0 once signed in, or non-zero with why in
 * `error`. Keep the ticket out of logs. */
int hslabs_sign_in_with_steam_ticket(const char *state, const void *ticket, size_t ticket_size,
                                     int (*stop)(void *context), void *context, char *error, int error_size);

/** Writes the account in `<state>/login.info` into `login` as `<account id>:<password>`, for a program to be given it in
 * HSLABS_ACCOUNT or HSLABS_ACCOUNT_FILE in place of the folder. Offline: it reads the folder only. Keep the login out of
 * logs. Not while a client is open. `login_size` must hold it whole (64 is enough); a login is never cut. Returns 0, or
 * -1 with why in `error`. */
int hslabs_export_account(const char *state, char *login, int login_size, char *error, int error_size);

/** The client's startup encryption is the AES key and IV every connection uses until the server's session key. The
 * library never gives them out; these two calls check for them instead, to keep them out of what is published. Both
 * start the runtime from HSLABS_GAME as hslabs_open_client does.
 *
 * Writes its fingerprint into `out` (13 bytes): the first 12 hex digits of SHA-256 over the key then the IV, to tell
 * builds' keys apart. Returns 0, or -1 with why in `error`. */
int hslabs_startup_key_fingerprint(char *out, int out_size, char *error, int error_size);
/** Whether `data` holds the startup key or IV: raw, in hex (either case) or in base64. Returns 1 when it does, 0 when
 * not, or -1 with why in `error`. */
int hslabs_holds_startup_key(const void *data, size_t size, char *error, int error_size);

/** Sends the library's log to `sink` in place of standard output: each line (UTF-8, its time in UTC first), whether it
 * came from the game's client library, and `context`. Lines come on whichever thread logged them, so `sink` must not
 * block. A null `sink` sends them to standard output again. */
void hslabs_set_log(void (*sink)(const char *line, int from_client, void *context), void *context);

/** A message the client is about to send, as the send gate sees it. Its strings last only for the call. */
typedef struct hslabs_message {
    int type;            /**< its type (LogicMessage's ushort) */
    const char *name;    /**< its class, such as "LogicMessageAddCommand" */
    const char *command; /**< for an order, its type, such as "SetStaticObjectWaypoint"; "" for other messages */
    int target;          /**< for an order, the object the game names for it, such as a moved ship's fleet; -1 when it
                            names none (Depart Now) and for other messages */
} hslabs_message;

/** Sets the send gate, for every client in the process: each message goes out only when `gate` returns nonzero, after
 * the client's own checks. It narrows what may be sent, never widens it. `gate` runs on the connection's thread and
 * must not block. A null `gate` lets everything through again. */
void hslabs_set_send_gate(int (*gate)(const hslabs_message *message, void *context), void *context);

/** A message the client sent or received, as the message listener gives it. Its bytes and name last only for the call. */
typedef struct hslabs_connection_message {
    int from_server;      /**< received; 0 for sent */
    int type;             /**< its type (LogicMessage's ushort) */
    const char *name;     /**< its class, such as "LogicMessageSolarSystemData"; "unknown" for a type the game does not
                             make */
    const uint8_t *bytes; /**< its type then its body, as the client encrypts or decrypts it; the body is in the game
                             build's own format, which this API does not keep stable */
    int size;             /**< the bytes' length; 0 when withheld */
    int wire_bytes;       /**< its size encrypted */
    int withheld;         /**< a message that carries a login, whose bytes are not given */
} hslabs_connection_message;

/** Sets the message listener, for every client in the process, called on the connection's threads with each message
 * sent and received, a sent one only once the send gate let it through: for a program that records its sessions.
 * `listener` must not block for long. A null `listener` stops the calls. */
void hslabs_set_message_listener(void (*listener)(const hslabs_connection_message *message, void *context),
                                 void *context);

/* ---- Actions ---- */

/** Moves a ship to an object of the star; depart_later: in a Red Star, the "depart later" answer. */
hslabs_result hslabs_move_ship(hslabs_client *client, int ship, int destination, int depart_later, int send,
                               hslabs_outcome *outcome);
/** The ship's route buttons: remove the last waypoint, depart now, cancel the departure. */
hslabs_result hslabs_remove_last_waypoint(hslabs_client *client, int ship, int send, hslabs_outcome *outcome);
hslabs_result hslabs_depart_now(hslabs_client *client, int ship, int send, hslabs_outcome *outcome);
hslabs_result hslabs_cancel_departure(hslabs_client *client, int ship, int send, hslabs_outcome *outcome);

/** Activates the module in the ship's slot; target: the object or ship picked, or -1 for a module that takes none. */
hslabs_result hslabs_activate_module(hslabs_client *client, int ship, int slot, int target, int send,
                                     hslabs_outcome *outcome);

/** Jumps the ship through the gate it is docked at; follow and all: the jump dialog's toggles. */
hslabs_result hslabs_jump(hslabs_client *client, int ship, int follow, int all, int send, hslabs_outcome *outcome);

/** A Yellow Star's sectors, by the game's hex coordinates (q, r): scanned with the scanner the game finds beside the
 * sector, as its own button does, or with a given scanner, as the scanner's explore button does; and a scan finished at
 * once for crystals. The outcome gives the credits, seconds or crystals and the scanner. */
hslabs_result hslabs_scan_sector(hslabs_client *client, int q, int r, int send, hslabs_outcome *outcome);
hslabs_result hslabs_scan_sector_with(hslabs_client *client, int scanner, int q, int r, int send,
                                      hslabs_outcome *outcome);
hslabs_result hslabs_finish_scan_now(hslabs_client *client, int scanner, int send, hslabs_outcome *outcome);

/** Collects what the player's research station has finished: every item when `slot` is -1 ("claim all"), or the item
 * in `slot` ("view results"). */
hslabs_result hslabs_claim_research(hslabs_client *client, int station, int slot, int send, hslabs_outcome *outcome);

/** Programs the player's Miner: `sectors` holds `count` sectors as q, r pairs (2 * count ints), in the order it clears
 * them; exactly as many as the Miner can be given, each explored, none twice, not the star's own, none with Cerberus. */
hslabs_result hslabs_set_miner_program(hslabs_client *client, int miner, const int *sectors, int count, int send,
                                       hslabs_outcome *outcome);

/** Links the player's warp lane hub to another of the player's hubs; the outcome gives the hydrogen it costs. */
hslabs_result hslabs_link_warp_lanes(hslabs_client *client, int hub, int other, int send, hslabs_outcome *outcome);

/** The player's saved designs the replace loadout list offers for the ship, as indexes in the player's design library:
 * up to `capacity` of them written to `designs`. Returns how many there are, or -1 with no client. */
int hslabs_designs_for_ship(hslabs_client *client, int ship, int *designs, int capacity);

/** Refits the player's ship from one of the designs hslabs_designs_for_ship gives. */
hslabs_result hslabs_refit_from_design(hslabs_client *client, int ship, int design, int send, hslabs_outcome *outcome);

/** Links the weapon in `slot` of the player's ship (a Chain Ray) to the weapon of the ship `target`. */
hslabs_result hslabs_link_weapon(hslabs_client *client, int ship, int slot, int target, int send, hslabs_outcome *outcome);

/** Unlinks the weapon in `slot` of the player's ship from the ship it is linked to. */
hslabs_result hslabs_unlink_weapon(hslabs_client *client, int ship, int slot, int send, hslabs_outcome *outcome);

/** Buys a building of the data type `type` (such as "ShortRangeScanner") at (x, y), in the game's units; one bought in
 * pairs (a warp lane hub) also at (second_x, second_y) when `pair` is set. The outcome gives the credits it costs. */
hslabs_result hslabs_buy_building(hslabs_client *client, const char *type, int x, int y, int pair, int second_x,
                                  int second_y, int send, hslabs_outcome *outcome);

/** Moves the player's building to (x, y), in the game's units, as its move button and the place tapped do. The outcome
 * gives the hydrogen it costs. */
hslabs_result hslabs_move_building(hslabs_client *client, int building, int x, int y, int send, hslabs_outcome *outcome);

/** Colonises a planet in the player's own Yellow Star, as its colonise button does. The outcome gives the credits it
 * costs. */
hslabs_result hslabs_colonize_planet(hslabs_client *client, int planet, int send, hslabs_outcome *outcome);

/** Upgrades the player's planet a level, as its upgrade button does. The outcome gives the credits it costs. */
hslabs_result hslabs_upgrade_planet(hslabs_client *client, int planet, int send, hslabs_outcome *outcome);

/** Finishes the colonising or upgrade of the player's planet at once, as its finish now button does. The outcome
 * gives the crystals it costs. */
hslabs_result hslabs_finish_planet_upgrade_now(hslabs_client *client, int planet, int send, hslabs_outcome *outcome);

/** Renames the player's ship, as its info dialog's rename does. */
hslabs_result hslabs_rename_ship(hslabs_client *client, int ship, const char *name, int send, hslabs_outcome *outcome);

/** Renames the player's planet or building, as its info dialog's rename does. */
hslabs_result hslabs_rename_object(hslabs_client *client, int object, const char *name, int send,
                                  hslabs_outcome *outcome);

/** Disbands the player's ship, as its info dialog's abandon button does: the ship is gone. */
hslabs_result hslabs_disband_ship(hslabs_client *client, int ship, int send, hslabs_outcome *outcome);

/** Switches the auto-activation of the module in `slot` of the player's ship on (`on` set) or off, as the ship's info
 * dialog's checkbox does, for Stealth and Vengeance. */
hslabs_result hslabs_set_module_auto_activate(hslabs_client *client, int ship, int slot, int on, int send,
                                              hslabs_outcome *outcome);

/** The form of a module to install: plain, or its dark or light quantum form. */
typedef enum hslabs_module_form {
    HSLABS_MODULE_PLAIN = 0,
    HSLABS_MODULE_DARK = 1,
    HSLABS_MODULE_LIGHT = 2,
} hslabs_module_form;

/** Installs a module of the data type `type` (such as "Stealth") in `slot` of the player's ship, at the level the player
 * has it, in the form asked, as the ship upgrade dialog's add-module list does; an empty `type` takes the slot's module
 * out (not a weapon). */
hslabs_result hslabs_install_module(hslabs_client *client, int ship, int slot, const char *type, hslabs_module_form form,
                                    int send, hslabs_outcome *outcome);

/** Swaps the modules of `slot` and `other` of the player's ship, as dragging one slot onto the other does. */
hslabs_result hslabs_swap_modules(hslabs_client *client, int ship, int slot, int other, int send,
                                  hslabs_outcome *outcome);

/** Builds a ship of the data type `type` (such as "Transport") at the player's shipyard, for credits, as the build
 * list's item does; `design` is an index into the player's saved designs to build it fitted to, or -1 for none. */
hslabs_result hslabs_build_ship(hslabs_client *client, const char *type, int design, int send, hslabs_outcome *outcome);

/** Gives a planet of the player's the look `appearance` (an index into its type's looks), as the customise screen's
 * apply button does, for the crystals the game asks (none for a look unlocked). */
hslabs_result hslabs_customize_planet(hslabs_client *client, int planet, int appearance, int send,
                                      hslabs_outcome *outcome);

/** Gives the player's star the look `appearance` (an index into the Yellow Star's looks), as the customise screen's
 * apply button does; its own look again is free. */
hslabs_result hslabs_customize_star(hslabs_client *client, int appearance, int send, hslabs_outcome *outcome);

/** Rushes the Quantum Star's dark reveal by `hours` (1, 8 or 24), as its status page's rush buttons do, for crystals. */
hslabs_result hslabs_rush_quantum_star_reveal(hslabs_client *client, int hours, int send, hslabs_outcome *outcome);

/** Refreshes a ship of the player's docked at their gate in the Quantum Star in a flare-up, as its radial button does,
 * for the hydrogen a jump there costs. */
hslabs_result hslabs_refresh_quantum_star_ship(hslabs_client *client, int ship, int send, hslabs_outcome *outcome);

/** Teleports the shipments in the sector (q, r) with the player's Shipment Relay, as its activate button and the relay
 * dialog do, at the bonus level `level` (0 to the relay's own; -1 for the relay's own), for hydrogen. */
hslabs_result hslabs_activate_shipment_relay(hslabs_client *client, int q, int r, int level, int send,
                                             hslabs_outcome *outcome);

/** Starts the player's Star Harvester, as its button does; free. */
hslabs_result hslabs_activate_star_harvester(hslabs_client *client, int send, hslabs_outcome *outcome);

/** Sends the rocket fired by the player's ship `ship` on to the object `to`, as the rocket's add-waypoint button and the
 * place picked do; free. Only a Delta Rocket takes a waypoint, once. */
hslabs_result hslabs_set_projectile_waypoint(hslabs_client *client, int ship, int to, int send, hslabs_outcome *outcome);

/** A diplomacy permission of your star: other players picking up artifacts in it, or dropping them off. */
typedef enum hslabs_artifact_permission {
    HSLABS_PERMISSION_PICK_UP = 0,
    HSLABS_PERMISSION_DROP_OFF = 1,
} hslabs_artifact_permission;

/** Switches a diplomacy permission of the player's star to `allow` (0 or 1), as a switch in the diplomacy panel of
 * `contact`, a player's id the player has relations with, does; free. */
hslabs_result hslabs_set_artifact_permission(hslabs_client *client, int64_t contact, hslabs_artifact_permission permission,
                                             int allow, int send, hslabs_outcome *outcome);

/** Whether the game takes (x, y) as the place of a new building of the data type `type`, as the placement checks each
 * place tapped: HSLABS_OK when it does, HSLABS_REFUSED with the game's reason when not. Only the place, apart from the
 * build list's limits that hslabs_buy_building also checks. Sends nothing; works on a forecast. */
hslabs_result hslabs_check_building_place(hslabs_client *client, const char *type, int x, int y,
                                          hslabs_outcome *outcome);

/** Unlinks the player's warp lane hub from the hub it is linked to. */
hslabs_result hslabs_unlink_warp_lane(hslabs_client *client, int hub, int send, hslabs_outcome *outcome);

/** Relinks every unlinked warp lane of the star's. The outcome gives the hydrogen it costs. */
hslabs_result hslabs_relink_all_warp_lanes(hslabs_client *client, int send, hslabs_outcome *outcome);

/** Upgrades the player's building a level. The outcome gives the credits it costs. */
hslabs_result hslabs_upgrade_building(hslabs_client *client, int building, int send, hslabs_outcome *outcome);

/** Finishes the construction or upgrade of the player's building at once. The outcome gives the crystals it costs. */
hslabs_result hslabs_finish_construction_now(hslabs_client *client, int building, int send, hslabs_outcome *outcome);

/** Cancels the construction of the player's building; the game refunds part of its cost. */
hslabs_result hslabs_cancel_construction(hslabs_client *client, int building, int send, hslabs_outcome *outcome);

/** Repairs the player's ship at once. The outcome gives the crystals it costs. */
hslabs_result hslabs_repair_ship_now(hslabs_client *client, int ship, int send, hslabs_outcome *outcome);

/** Finishes the research in `slot` at once. The outcome gives the crystals it costs. */
hslabs_result hslabs_finish_research_now(hslabs_client *client, int station, int slot, int send, hslabs_outcome *outcome);

/** Finishes every research at once and collects it all. The outcome gives the crystals it costs. */
hslabs_result hslabs_finish_all_research_now(hslabs_client *client, int station, int send, hslabs_outcome *outcome);

/** Salvages the artifact in `slot` for credits instead of researching it. */
hslabs_result hslabs_salvage_research(hslabs_client *client, int station, int slot, int send, hslabs_outcome *outcome);

/** Salvages for credits every artifact aboard the ships docked at the research station. */
hslabs_result hslabs_salvage_ship_artifacts(hslabs_client *client, int station, int send, hslabs_outcome *outcome);

/** Swaps the research items in slots `a` and `b`. */
hslabs_result hslabs_swap_research(hslabs_client *client, int station, int a, int b, int send, hslabs_outcome *outcome);

/** The trade dialog of a transport docked at a planet, moon or station. */
hslabs_result hslabs_load_shipment(hslabs_client *client, int transport, int shipment, int send,
                                   hslabs_outcome *outcome);
hslabs_result hslabs_unload_shipment(hslabs_client *client, int transport, int shipment, int send,
                                     hslabs_outcome *outcome);
hslabs_result hslabs_load_all_shipments(hslabs_client *client, int transport, hslabs_shipment_sort sort, int send,
                                        hslabs_outcome *outcome);
hslabs_result hslabs_load_similar_shipments(hslabs_client *client, int transport, hslabs_shipment_sort sort, int send,
                                            hslabs_outcome *outcome);
hslabs_result hslabs_unload_all_shipments(hslabs_client *client, int transport, int send, hslabs_outcome *outcome);

/** The artifact dialog of a Quantum Star gate or an Artifact Storage Station; transport: the docked transport picked
 * at a station, or -1 for the first (the only one a gate's dialog uses). */
hslabs_result hslabs_load_artifact(hslabs_client *client, int storage, int artifact, int transport, int send,
                                   hslabs_outcome *outcome);
hslabs_result hslabs_unload_artifact(hslabs_client *client, int storage, int artifact, int transport, int send,
                                     hslabs_outcome *outcome);
hslabs_result hslabs_deposit_transfer_hydrogen(hslabs_client *client, int station, int send, hslabs_outcome *outcome);
hslabs_result hslabs_set_quantum_transfer(hslabs_client *client, int station, int enabled, int send,
                                          hslabs_outcome *outcome);
hslabs_result hslabs_swap_stored_artifacts(hslabs_client *client, int storage, int artifact, int other, int send,
                                           hslabs_outcome *outcome);
hslabs_result hslabs_lock_stored_artifact(hslabs_client *client, int storage, int artifact, int locked, int send,
                                          hslabs_outcome *outcome);

/* ---- Views ---- */

typedef struct hslabs_star_view hslabs_star_view;

/** A star, as hslabs_star_info reads it from a view. */
typedef struct hslabs_star {
    int64_t id;         /**< the star's id, as hslabs_visit_star takes it */
    int type; /**< -1 other, 0 Yellow, 1 Red, 2 White, 3 Blue, 4 corporation (Quantum) */
    int64_t owner;      /**< the player who owns it, or 0 */
    int subtick; /**< the star's clock when read */
    int ship_count;     /**< ships in the view: hslabs_star_ship takes 0 to ship_count - 1 */
    int object_count;   /**< objects other than ships: hslabs_star_object takes 0 to object_count - 1 */
    int sector_count;   /**< the hex grid's sectors: hslabs_star_sector takes 0 to sector_count - 1 */
    int counter;        /**< the star's generation counter: a scan reveals its sector from the value it has when the
                             scan ends */
    int has_anomaly;    /**< the star has a Blue Star anomaly: anomaly_id and its position */
    int anomaly_id;     /**< when it has: the anomaly's object id */
    int anomaly_x;      /**< when it has: the anomaly's position */
    int anomaly_y;      /**< when it has: the anomaly's position */
    int anomaly_in_sector;  /**< when it has: anomaly_q and anomaly_r name the sector it is in */
    int anomaly_q;          /**< the sector the anomaly is in */
    int anomaly_r;          /**< the sector the anomaly is in */
    int access_count;       /**< the players who may enter it: hslabs_star_player_with_access */
    int player_count;       /**< the players in it now: hslabs_star_player */
    int log_count;          /**< the star's log, oldest first: hslabs_star_log_entry */
    int quantum;            /**< a Quantum Star: the quantum_ fields and its gates */
    int quantum_level; /**< the Quantum Star's level */
    int64_t quantum_alliance;          /**< the corporation it is */
    int quantum_ticks_to_reveal; /**< the ticks until its dark nebula is revealed */
    int quantum_ticks_to_conceal; /**< the ticks until its dark nebula is hidden again */
    int quantum_days_per_reveal; /**< the days between reveals */
    int quantum_hours_rushed; /**< the hours already rushed */
    int quantum_supernova; /**< when its supernova comes, as the game times it */
    int64_t quantum_last_total_hydrogen;     /**< the last flare-up's hydrogen */
    int64_t quantum_last_collected_hydrogen; /**< and what of it was collected */
    int quantum_shipment_multiplier_fp; /**< the shipments' value multiplier, in thousandths */
    int quantum_shipments_collected;         /**< on the last flare-up */
    int quantum_bases_destroyed; /**< the Cerberus bases destroyed */
    int quantum_show_ice_planet;             /**< on the next flare-up */
    int gate_count;                          /**< its gates: hslabs_star_quantum_gate */
    int red_star_scanner_level;              /**< the owner's Red Star scanner's level, from 1; 0 without one */
    char name[64];                           /**< the star's own name, as the HUD shows it; empty when it has none */
} hslabs_star;

/** A sector of the star's hex grid, by the game's axial coordinates. */
typedef struct hslabs_sector {
    int q;                  /**< its column */
    int r;                  /**< its row */
    int x;                  /**< its middle, in the game's units */
    int y;                  /**< its middle, in the game's units */
    int explored;           /**< the player has revealed it */
    int cerberus;           /**< Cerberus holds it */
    int scanned_by;         /**< the player's scanner revealing it now, or -1 */
    int scan_seconds_left;  /**< when one is: the seconds until it is revealed */
    int has_data;           /**< revealed: the data_ fields say what it is */
    int data_index;         /**< its row of the game's sector table */
    char data_name[64];     /**< the row's name, such as "SL4_1" */
    int planet_type_count;  /**< the planets the row holds: hslabs_star_sector_planet_type */
    int bases;              /**< the Cerberus bases the row holds */
    int blue_star_anomaly;  /**< the row holds the Blue Star anomaly */
    int body_count;         /**< its planets and moons: hslabs_star_sector_body */
    int field_count;        /**< its asteroid fields: hslabs_star_sector_field */
    int building_count;     /**< its buildings: hslabs_star_sector_building */
    int scannable;          /**< hidden, but next to one of the player's idle scanners, which could reveal it */
    int next_field_ticks;   /**< the ticks until an asteroid field next grows back in it */
} hslabs_sector;

/** What a Miner is doing. */
typedef struct hslabs_miner {
    int mining;          /**< mining a field now */
    int mining_q;        /**< with has_mining_sector: the sector it mines in */
    int mining_r;        /**< with has_mining_sector: the sector it mines in */
    int target_field;    /**< the asteroid field it last made for, or -1 */
    int hydrogen_fp3;    /**< hydrogen aboard, in thousandths */
    int capacity_fp3;    /**< its hold, in thousandths */
    int program_count;   /**< the sectors of its program: hslabs_star_ship_program */
    int program_length;  /**< how many sectors a program of it takes */
    int waiting_for_storage; /**< docked after unloading, waiting for the server's word on the hydrogen storage */
    int has_mining_sector;   /**< mining, and the game names the sector it mines in (mining_q, mining_r) */
} hslabs_miner;

/** A ship of the star. */
typedef struct hslabs_ship {
    int id;                  /**< its object id in the star, as the actions take it */
    int64_t owner;           /**< the player it belongs to */
    char type[64];           /**< its data name, such as "Transport" */
    int level;               /**< its upgrade level (ShipUpgradeLevel) */
    int drone;               /**< a drone rather than a ship of the player's fleet */
    int x;                   /**< its position in the star, in the game's units */
    int y;                   /**< its position in the star, in the game's units */
    int hp;                  /**< its hull now */
    int max_hp;              /**< its hull when whole */
    int docked_at;           /**< the object it is docked at, or -1 for none */
    int travelling;          /**< on its way along its route */
    int preparing_to_depart; /**< waiting to depart (a Red Star's depart later, or loading) */
    int waypoint_count;      /**< its route, with the orders in flight: hslabs_star_ship_waypoint */
    int cargo_count;         /**< shipments and artifacts it carries: hslabs_star_ship_cargo */
    int module_count;        /**< its modules: hslabs_star_ship_module */
    int miner;               /**< a Miner: hslabs_star_ship_miner reads what it is doing */
    int wears_count;         /**< the player's own ships: the saved designs it wears, hslabs_star_ship_wears */
    int hold_used;           /**< the shipment slots its cargo takes */
    int hold_size;           /**< the shipment slots it has */
    int shipment_drone;      /**< a Shipment Drone: drone_hydrogen and drone_seconds_left */
    int drone_hydrogen;      /**< the hydrogen it carries */
    int drone_seconds_left;  /**< the seconds it has left */
    int white_star_only;     /**< for White Stars only, or docked at the White Star Scanner */
    int refittable;          /**< a saved design can be put on it here now, as the ship screen offers its refit */
    int hydrogen_per_5000;   /**< the hydrogen it uses per 5000 of distance, in thousandths; 0 for no capital ship */
    int rush_discount;       /**< the hydrogen discount of its Rush module in a Yellow Star, in percent; 0 with none */
    int has_drone_bay;       /**< it has a Shipment Drone module: the drone_bay_ fields */
    int drone_bay_slot;      /**< the module's slot, as hslabs_activate_module takes it */
    int drone_bay_hold;      /**< the hold of the drone it launches in this star */
    int drone_bay_launch_hydrogen; /**< a launch's hydrogen, whole */
    int has_drone_payout;    /**< the player's own ship with both pair modules: drone_payout_percent */
    int drone_payout_percent; /**< the bonus the drone adds to each shipment it delivers, in percent */
    int has_drone_root;      /**< a Shipment Drone: drone_root_x and drone_root_y */
    int drone_root_x;        /**< where it was launched from */
    int drone_root_y;        /**< see drone_root_x */
    int slot_count;          /**< its module slots, empty ones included: hslabs_star_ship_slot */
} hslabs_ship;

/** A point of a ship's route. */
typedef struct hslabs_waypoint {
    int object; /**< the object it ends at, or -1 for a point in space */
    int x;      /**< where, in the game's units */
    int y;      /**< where, in the game's units */
} hslabs_waypoint;

/** A module fitted to a ship. */
typedef struct hslabs_module {
    char type[64];          /**< its data name, such as "Miner" */
    int slot;               /**< its slot on the ship, as hslabs_activate_module takes it */
    int level;              /**< from 0 */
    int cooldown_ticks;     /**< ticks until it can be activated again (ActivateCooldownTimer) */
    int active_ticks;       /**< ticks its effect lasts still (ActiveEffectTimer) */
    int ready;              /**< the player's own ships: its button can be pressed now */
    char not_ready[512];    /**< why not, in the game's words when it has them */
    char not_ready_id[128]; /**< the game's text id for why not (TID_...), or empty */
    int speeds_mining;      /**< a Mining slot's module that speeds mining, such as Mining Boost */
    int unlocked;           /**< the player's own ships: the player has unlocked the module */
    int launches_drone;     /**< it launches a Shipment Drone */
    int needs_target;       /**< its button asks for a target first, an object picked on the map */
} hslabs_module;

/** A shipment or artifact, as the trade dialog and the artifact dialog list it. */
typedef struct hslabs_shipment {
    int id;          /**< its shipment id, as the shipment and artifact actions take it */
    int destination; /**< the object it is bound for, or -1 for none (an artifact) */
    int reward;      /**< the credits it pays on delivery */
    int slots;       /**< the hold it takes */
    int relic;       /**< a relic */
    int artifact_level; /**< from 0; -1 for a plain shipment or a relic */
    int64_t pickup_restricted_to; /**< 0 for anyone */
    int resource_type;            /**< what its reward is paid in, 0 for credits */
    int paid_crystal;             /**< a shipment paid in crystals */
    int ever_boosted;             /**< an artifact boost was ever applied to it */
    int artifact_slot_type;       /**< an artifact's module slot type, or -1 */
    char artifact_slot_type_name[64]; /**< its name, or empty */
    int artifact_credit_reward;   /**< the credits an artifact's research pays */
    int artifact_research_seconds; /**< the time an artifact's research takes */
    int artifact_yield;            /**< an artifact's yield bonus */
    int quantum_artifact;          /**< a quantum artifact */
    int quantum_boosted;           /**< a quantum boost was ever applied to it */
    int quantum_credits;           /**< the Quantum Credits it pays */
    int64_t origin;                /**< the player it came from, or 0 */
} hslabs_shipment;

/** A player as a star names them. */
typedef struct hslabs_player_info {
    int64_t id; /**< the player */
    char name[64]; /**< the name they go by */
    int red_star_level; /**< 1 + their highest Red Star as the star knows it; 0 when it does not */
} hslabs_player_info;

/** A gate of a Quantum Star, a corporation member's way in. */
typedef struct hslabs_quantum_gate {
    int object;                /**< the gate's object */
    int has_member;            /**< the gate is a member's: member says whose */
    hslabs_player_info member; /**< when has_member: the member it is for */
    int boosts;                /**< quantum boosts are on during a flare-up */
} hslabs_quantum_gate;

/** An entry of a star's log. */
typedef struct hslabs_log_entry {
    char type[64];               /**< the entry's type, by the game's name */
    int time; /**< its Timestamp */
    int has_player;              /**< player is set; otherwise player_id is the entry's older player id */
    hslabs_player_info player; /**< when has_player: the player it is about */
    int64_t player_id; /**< the older player id field, for an entry with no player */
    int has_player2; /**< player2 is set */
    hslabs_player_info player2; /**< when has_player2: the second player it is about */
    int object; /**< the object it is about */
    int data; /**< the data row it is about */
    int x; /**< where, in the game's units */
    int y; /**< where, in the game's units */
    int channel; /**< the chat channel it went to */
} hslabs_log_entry;

/** A planet, moon, station, building or other object of the star that is not a ship. */
typedef struct hslabs_object {
    int id;                 /**< its object id in the star, as the actions take it */
    int64_t owner;          /**< the player it belongs to, or 0 */
    char object_class[64];  /**< the game's class, such as "LogicPlanet" */
    char type[64];          /**< its data name, or empty when it has none */
    int x;                  /**< its position in the star, in the game's units */
    int y;                  /**< its position in the star, in the game's units */
    int shipment_count;     /**< shipments offered there: hslabs_star_object_shipment */
    int stores_artifacts;   /**< a building that stores artifacts */
    int stored_count;       /**< artifacts stored there: hslabs_star_object_stored */
    int under_construction; /**< a building being built or upgraded */
    int warp_lane;          /**< a warp lane hub: the lane_ fields say how its lane stands */
    int lane_linked_to;     /**< the hub its lane is linked to, or -1 */
    int lane_last_linked_to;    /**< the hub its lane was last linked to, or -1 */
    int lane_activation_ticks;  /**< while its link is active, the ticks it stays so; negative once it has lapsed or
                                     before it was ever active */
    int research_station;   /**< a research station: research_count slots, hslabs_star_object_research */
    int research_count;     /**< its slots */
    int in_sector;          /**< sector_q and sector_r name the sector it is in */
    int sector_q;           /**< the sector it is in */
    int sector_r;           /**< the sector it is in */
    int lane_activation_seconds; /**< a warp lane hub: how long a link stays active */
    int has_level;          /**< a planet or building: level is its upgrade level, from 0 */
    int level;              /**< its upgrade level */
    int construction_seconds_left;   /**< under construction: the seconds the work takes still */
    int construction_seconds_in_all; /**< under construction: the seconds the work takes in all */
    int scanner;            /**< a building that scans sectors: the scan_ fields */
    int scanning;           /**< it scans now: scan_q, scan_r and scan_ticks_left */
    int scan_q;             /**< the sector it reveals */
    int scan_r;             /**< the sector it reveals */
    int scan_ticks_left;    /**< the ticks until the sector is revealed */
    int scan_seconds_left;  /**< the same in whole seconds */
    int scan_seconds;       /**< the time a scan takes at the building's level */
    int moon;               /**< a moon: the moon_ and orbit_ fields */
    int moon_size;          /**< its size */
    int moon_planet;        /**< the planet it orbits */
    int orbit_x;            /**< the orbit's centre */
    int orbit_y;            /**< the orbit's centre */
    int orbit_radius;       /**< the orbit's radius */
    int orbit_angle;        /**< its angle now, in whole degrees */
    int orbit_period_seconds; /**< the time a turn takes */
    int has_hydrogen_left;  /**< an asteroid field: hydrogen_left */
    int hydrogen_left;      /**< the whole hydrogen left in it for the viewing player */
    int makes_shipments;    /**< it makes shipments */
    int max_shipments;      /**< the most shipments it offers at once */
    int can_make_shipments_now; /**< it could make shipments now */
    int storage_max;            /**< for a building that stores artifacts: the most it holds */
    int transfer;               /**< it transfers artifacts, as a Quantum Star's gates: transfer_ fields */
    int transfer_hydrogen_deposit; /**< the hydrogen a transfer takes */
    int transfer_auto; /**< transfers are automatic */
    int artifact_boost;         /**< it boosts artifacts, as the Quantum Star's Ice Planet: boost_ fields */
    int boost_max;              /**< the most it boosts */
    int boost_count;            /**< how many it has boosted */
    int cerberus_base;          /**< a Cerberus base: base_ fields */
    int base_hp; /**< the base's hull */
    int base_shield; /**< the base's shield */
    int base_vulnerable;        /**< it is set against a player: base_vulnerable_to */
    hslabs_player_info base_vulnerable_to; /**< when base_vulnerable: the player it can be hurt by */
    int upgrading;              /**< a planet being colonised or upgraded */
    int hydrogen_left_fp3;  /**< an asteroid field: the hydrogen left in it for the viewing player, in thousandths */
    int holds_shipments;    /**< ships can leave shipments here */
    int free_room;          /**< for one that holds shipments: the shipment slots free, overload allowed */
    int dock_x;             /**< where a ship docks at it, in the game's units */
    int dock_y;             /**< see dock_x */
    int has_shipment_timer;      /**< it makes shipments: shipment_ fields */
    int shipment_ticks_to_next;  /**< the ticks until its timer next fires */
    int shipment_period_seconds; /**< the time between firings at its level */
    int shipment_generating;     /**< it makes shipments now: on, and no artifact here */
} hslabs_object;

/** A slot of a research station. */
typedef struct hslabs_research_slot {
    int slot;                 /**< its place, as the research actions take it */
    int has_artifact;         /**< an artifact is in it */
    hslabs_shipment artifact; /**< when one is: the artifact */
    int ticks_left;           /**< the ticks its research takes still */
    int under_research;       /**< being researched now */
    int ready_to_collect;     /**< finished, waiting to be collected */
} hslabs_research_slot;

/** An artifact in a building's storage. */
typedef struct hslabs_stored_artifact {
    int position;             /**< its place in the storage's list */
    int locked;               /**< locked against pickup */
    hslabs_shipment artifact; /**< the artifact */
} hslabs_stored_artifact;

/** The player logged in. */
typedef struct hslabs_player {
    int64_t id;        /**< the player's id, as owners give it */
    int64_t home_star; /**< the player's own star, where the game starts them */
    int credits;       /**< credits now */
    int hydrogen_fp3;  /**< hydrogen now, in thousandths */
    char name[64];     /**< the name the player goes by */
    int level;         /**< the player's level, from 0 (the HUD shows one more) */
    int xp;            /**< experience now */
    int level_xp;      /**< the experience the level starts at */
    int next_level_xp; /**< the experience the next level starts at */
    int credit_cap;    /**< the credits storage holds */
    int hydrogen;      /**< whole hydrogen now */
    int hydrogen_cap;  /**< the whole hydrogen storage holds */
    int credits_per_hour;    /**< hourly credit income, the corporation's bonus included */
    int hydrogen_per_hour;   /**< hourly hydrogen income, the corporation's bonus included */
    int next_income_seconds; /**< the seconds to the next hourly payment */
    int crystals;      /**< crystals now */
    int ships;         /**< fleet slots in use */
    int ship_slots;    /**< fleet slots the player has */
    int64_t corporation; /**< the player's corporation; 0 for none */
} hslabs_player;

/** Reads the star the client is in. *view is null unless the result is HSLABS_OK. */
hslabs_result hslabs_read_star(hslabs_client *client, hslabs_star_view **view);
/** Reads the star's generation counter now, alone: what a scan reveals its sector from. Cheaper than
 * hslabs_read_star for a loop that follows each roll. HSLABS_OK, or HSLABS_NO_STAR. */
hslabs_result hslabs_read_counter(hslabs_client *client, int *counter);
/** Reads the warp lane hubs a move of a ship to an object would fly through, in order, as the client's lane search
 * gives them to hslabs_move_ship's move: none for a straight flight. Writes at most capacity ids to hubs and the
 * number there are to *count. HSLABS_OK; HSLABS_REFUSED when there is no such move (no such ship or object, or the
 * game has no move there); HSLABS_NO_STAR. */
/** A leg between two objects as the game's client flies it: through the warp lanes its search takes, else
 * straight. */
typedef struct hslabs_leg {
    int64_t distance;       /**< the distance flown: through the hubs, their linked jumps free, or straight */
    int straight;           /**< the straight distance between the docks */
    int crosses_unexplored; /**< the straight line crosses a sector no one has explored */
    int hubs;               /**< how many hubs it flies through; 0 for a straight leg */
} hslabs_leg;

/** Reads the leg from one object's dock to another's, writing at most capacity of its hubs, in order, to hubs.
 * HSLABS_OK; HSLABS_NOT_FOUND for no such object; HSLABS_NO_STAR. */
hslabs_result hslabs_read_leg(hslabs_client *client, int from, int to, hslabs_leg *leg, int *hubs, int capacity);
/** Reads the data tables' checksum the client sends the server when it connects, as 32 lowercase hexadecimal digits
 * and a null into checksum, which holds 33. HSLABS_OK; HSLABS_NOT_FOUND for a client that holds no tables (a
 * forecast). */
hslabs_result hslabs_read_tables_checksum(hslabs_client *client, char checksum[33]);
/** Reads what speeding up that many seconds costs in crystals, as the speed-up buttons price it. HSLABS_OK, or
 * HSLABS_NO_STAR when the client is in none. */
hslabs_result hslabs_crystals_for_seconds(hslabs_client *client, int seconds, int *crystals);
/** Reads the same from the game's tables, which stay loaded in the process once a client has loaded them, with no
 * client: for a program that prices between logins. HSLABS_OK, or HSLABS_NOT_FOUND before any client has loaded
 * them. */
hslabs_result hslabs_crystals_for_seconds_in_tables(int seconds, int *crystals);
hslabs_result hslabs_read_move_path(hslabs_client *client, int ship, int destination, int *hubs, int capacity,
                                    int *count);
/** Reads the sector at a point as the star's hex grid places it. HSLABS_OK; HSLABS_REFUSED outside the grid;
 * HSLABS_NO_STAR. */
hslabs_result hslabs_read_sector_at(hslabs_client *client, int x, int y, int *q, int *r);
/** Reads the sectors a Shipment Drone launched in sector (q, r) can reach, writing at most capacity of them to qs and
 * rs and how many there are to count. HSLABS_OK; HSLABS_NOT_FOUND for no such sector; HSLABS_NO_STAR. */
hslabs_result hslabs_read_drone_sectors(hslabs_client *client, int q, int r, int *qs, int *rs, int capacity,
                                        int *count);
/** Reads the shipment slots a ship would have in one of the player's saved designs. HSLABS_OK; HSLABS_NOT_FOUND for
 * no such ship or design; HSLABS_NO_STAR. */
hslabs_result hslabs_read_design_hold(hslabs_client *client, int ship, int design, int *hold);
void hslabs_free_star(hslabs_star_view *view);

/** A fast-forward of the player's own star as the client made it on arriving, as hslabs_take_fast_forward gives it. */
typedef struct hslabs_fast_forward hslabs_fast_forward;
/** Records each fast-forward the client makes of its player's own star on arriving while on (1), as the game's own
 * code works out the time nobody was logged in, or stops (0). */
void hslabs_record_fast_forwards(hslabs_client *client, int on);
/** Takes the first fast-forward recorded and not yet taken. *fast_forward is null unless the result is HSLABS_OK;
 * HSLABS_NOT_FOUND when there is none. */
hslabs_result hslabs_take_fast_forward(hslabs_client *client, hslabs_fast_forward **fast_forward);
void hslabs_free_fast_forward(hslabs_fast_forward *fast_forward);
/** The star, when the client arrived (Unix milliseconds, the program's clock), the seconds and steps fast-forwarded,
 * and how many states it kept: the star at the save, after a step at most every five minutes of the star's time, and
 * at the arrival. */
void hslabs_fast_forward_info(const hslabs_fast_forward *fast_forward, int64_t *star, int64_t *arrived_ms,
                              int *seconds, int *steps, int *states);
/** A state the fast-forward kept: the seconds into it, and the star then as hslabs_read_star reads one, the caller's
 * to free with hslabs_free_star. HSLABS_OK, or HSLABS_NOT_FOUND for an index out of range. */
hslabs_result hslabs_fast_forward_state(const hslabs_fast_forward *fast_forward, int index, int *seconds_in,
                                        hslabs_star_view **star);
void hslabs_star_info(const hslabs_star_view *view, hslabs_star *star);
/** Each getter returns 0, or -1 for an index out of range. */
int hslabs_star_ship(const hslabs_star_view *view, int ship, hslabs_ship *out);
int hslabs_star_ship_waypoint(const hslabs_star_view *view, int ship, int index, hslabs_waypoint *out);
int hslabs_star_ship_cargo(const hslabs_star_view *view, int ship, int index, hslabs_shipment *out);
int hslabs_star_ship_module(const hslabs_star_view *view, int ship, int index, hslabs_module *out);
int hslabs_star_object(const hslabs_star_view *view, int object, hslabs_object *out);
int hslabs_star_object_shipment(const hslabs_star_view *view, int object, int index, hslabs_shipment *out);
int hslabs_star_object_stored(const hslabs_star_view *view, int object, int index, hslabs_stored_artifact *out);
int hslabs_star_sector(const hslabs_star_view *view, int sector, hslabs_sector *out);
/** -1 also for a ship that is not a Miner. */
int hslabs_star_ship_miner(const hslabs_star_view *view, int ship, hslabs_miner *out);
int hslabs_star_ship_program(const hslabs_star_view *view, int ship, int index, int *q, int *r);
/** A saved design the ship wears, module for module, as its index in the player's design library. */
int hslabs_star_ship_wears(const hslabs_star_view *view, int ship, int index, int *design);
/** The type of the ship's module slot at index (a ModuleSlotType), empty or not, in slot order. */
int hslabs_star_ship_slot(const hslabs_star_view *view, int ship, int index, int *slot_type);
/** -1 also for an object that is not a research station. */
int hslabs_star_object_research(const hslabs_star_view *view, int object, int index, hslabs_research_slot *out);
/** A planet type of a revealed sector's row, as its data name, written into out (size bytes, ended by a 0). */
int hslabs_star_sector_planet_type(const hslabs_star_view *view, int sector, int index, char *out, int size);
/** The object ids of a sector's planets and moons, asteroid fields and buildings, in the game's order. */
int hslabs_star_sector_body(const hslabs_star_view *view, int sector, int index, int *id);
int hslabs_star_sector_field(const hslabs_star_view *view, int sector, int index, int *id);
int hslabs_star_sector_building(const hslabs_star_view *view, int sector, int index, int *id);
/** A player who may enter the star, in the game's order. */
int hslabs_star_player_with_access(const hslabs_star_view *view, int index, int64_t *player);
/** A player in the star now. */
int hslabs_star_player(const hslabs_star_view *view, int index, hslabs_player_info *player);
/** A gate of a Quantum Star. */
int hslabs_star_quantum_gate(const hslabs_star_view *view, int index, hslabs_quantum_gate *gate);
/** An entry of the star's log, oldest first. */
int hslabs_star_log_entry(const hslabs_star_view *view, int index, hslabs_log_entry *entry);

/** What a jump to the corporation's Quantum Star costs the ship, in whole hydrogen, for a player of the given Red Star
 * level (1 + their highest Red Star), or -1 for no such ship. */
int hslabs_quantum_star_jump_cost(hslabs_client *client, int ship, int red_star_level);

hslabs_result hslabs_read_player(hslabs_client *client, hslabs_player *player);

/** The player's saved designs, as the replace loadout list offers them. */
typedef struct hslabs_designs_view hslabs_designs_view;

/** A saved design. */
typedef struct hslabs_design {
    int index;          /**< its place in the player's design library, as hslabs_refit_from_design takes it */
    char name[128];     /**< the name the player gave it, as saved */
    char ship_type[64]; /**< the ship's data name it is for, such as "Miner" */
    int module_count;   /**< its modules: hslabs_design_module */
} hslabs_design;

/** A module of a saved design. */
typedef struct hslabs_design_module {
    int slot;          /**< the ship's slot it goes in */
    char type[64];     /**< the module's data name */
    int quantum_type;  /**< the game's quantum type of the module */
} hslabs_design_module;

/** Reads the player's saved designs. *designs is null unless the result is HSLABS_OK. */
hslabs_result hslabs_read_designs(hslabs_client *client, hslabs_designs_view **designs);
void hslabs_free_designs(hslabs_designs_view *designs);
int hslabs_designs_count(const hslabs_designs_view *designs);
/** Each returns 0, or -1 for an index out of range. */
int hslabs_designs_design(const hslabs_designs_view *designs, int design, hslabs_design *out);
int hslabs_designs_module(const hslabs_designs_view *designs, int design, int index, hslabs_design_module *out);

/** The rows of an object's info screen, as the client's info dialog lists them: so far a planet's and a building's. */
typedef struct hslabs_info_view hslabs_info_view;

/** A row of an info screen. */
typedef struct hslabs_info_row {
    char label[96];          /**< its label's text id */
    char description[96];    /**< the text id of its hint; empty for none */
    char unit[96];           /**< the text id its value is wrapped in, such as TID_INFO_VALUE_PER_DAY; empty for none */
    int kind;                /**< how its value shows: 0 a number, 1 seconds as a time, 2 a percentage, 3 seconds to a
                                  reward, shown once due as available now */
    long long now;           /**< its value now */
    int has_next;            /**< 1 when next is given */
    long long next;          /**< its value at the next level, for the upgrade screen to show the change */
    int of;                  /**< the most a level row's value goes to; 0 for none */
    int resource;            /**< the icon beside its value: 0 credits, 1 hydrogen, -1 none */
    int boosted;             /**< raised by a starter pack's shipment boost */
    int upgrade_only;        /**< shown on the upgrade screen only */
} hslabs_info_row;

/** Reads an object's info rows. *info is null unless the result is HSLABS_OK; HSLABS_NOT_FOUND for no such object. */
hslabs_result hslabs_read_info(hslabs_client *client, int object, hslabs_info_view **info);
void hslabs_free_info(hslabs_info_view *info);
int hslabs_info_count(const hslabs_info_view *info);
/** Returns 0, or -1 for an index out of range. */
int hslabs_info_row_at(const hslabs_info_view *info, int index, hslabs_info_row *out);

/** The chat window's pages. */
typedef enum hslabs_chat_page {
    HSLABS_CHAT_STAR_SYSTEM = 0, /**< the star system the client is in */
    HSLABS_CHAT_CORPORATION = 1, /**< the player's corporation */
} hslabs_chat_page;

/** A chat page's lines, as the chat window keeps them. */
typedef struct hslabs_chat_view hslabs_chat_view;

/** A line of a chat page: a player's chat line, or a notice the page shows among them. */
typedef struct hslabs_chat_line {
    int64_t id;                /**< the server's id of the line */
    char type[64];             /**< its type, by the game's name, such as "ChatLine" or "AllianceJoin" */
    int has_sender;            /**< sender is set */
    hslabs_player_info sender; /**< when has_sender: who sent it */
    int64_t sent_milliseconds; /**< when it was sent, as Unix milliseconds */
    char text[2048];           /**< its text, UTF-8 */
    int channel;               /**< its channel */
    int int_param;             /**< what a notice is about, by its type; -1 for none */
    int64_t long_param;        /**< a shared view's star, for one; -1 for none */
    char string_param[256];    /**< a notice's text parameter */
} hslabs_chat_line;

/** Reads a chat page's lines, oldest first, as the chat window keeps them from what the server sends: the star
 * system page's for the star the client is in, else none. Needs no step. *chat is null unless the result is HSLABS_OK. */
hslabs_result hslabs_read_chat(hslabs_client *client, hslabs_chat_page page, hslabs_chat_view **chat);
void hslabs_free_chat(hslabs_chat_view *chat);
int hslabs_chat_count(const hslabs_chat_view *chat);
/** Returns 0, or -1 for an index out of range. */
int hslabs_chat_line_at(const hslabs_chat_view *chat, int index, hslabs_chat_line *out);

/** Sends a chat line (UTF-8) to a page, as the chat window's send button does: trimmed, and refused when empty, too
 * long, to a star whose chat the window keeps closed to the player, or to the corporation page with no corporation.
 * Free. */
hslabs_result hslabs_send_chat(hslabs_client *client, hslabs_chat_page page, const char *text, int send,
                               hslabs_outcome *outcome);

/** The game's tables a plan reads: the Yellow Star sectors a scan can reveal, planet types, building types and planet
 * upgrades. */
typedef struct hslabs_tables_view hslabs_tables_view;

/** The tables' sizes. */
typedef struct hslabs_tables {
    int sector_row_count;     /**< the Yellow Star sector table's rows: hslabs_tables_sector_row */
    int planet_type_count;    /**< hslabs_tables_planet_type */
    int building_type_count;  /**< hslabs_tables_building_type */
    int planet_upgrade_count; /**< the planet upgrade levels, from 0: hslabs_tables_planet_upgrade */
    char red_star_scanner[64]; /**< the Red Star scanner's building type */
    int hydrogen_unit;         /**< a unit of hydrogen in the game's fixed point */
} hslabs_tables;

/** A row of the Yellow Star sector table: what a scan can reveal. A scan reveals a fixed row (weight of 100 or more)
 * first, in table order, else one of the unused rows at the lowest min_scanner_level with any unused. */
typedef struct hslabs_sector_row {
    int index;               /**< its row of the table */
    char name[64];           /**< such as "SL4_1" */
    int weight;              /**< its weight */
    int min_scanner_level;   /**< the lowest scanner level that reveals it */
    int blue_star_anomaly;   /**< it holds the Blue Star anomaly */
    int planet_type_count;   /**< the planets it holds: hslabs_tables_sector_row_planet_type */
    int moons;               /**< its moons in all */
    int asteroids_max;       /**< its asteroid fields, at most */
    int hydrogen_per_day;    /**< the hydrogen its fields give a day */
    int bases;               /**< its Cerberus bases */
    int has_base_model;      /**< base_model is set */
    char base_model[64];     /**< its bases' model */
} hslabs_sector_row;

/** A planet type. */
typedef struct hslabs_planet_type {
    char name[64];       /**< such as "gas_lv2" */
    int colonize_cost;   /**< what colonising a planet of the type costs */
    int model_count;     /**< its appearance models: hslabs_tables_planet_type_model */
    int storage_count;   /**< the upgrade levels its credit storage is given for: hslabs_tables_planet_type_storage */
} hslabs_planet_type;

/** A building type. */
typedef struct hslabs_building_type {
    char name[64];           /**< such as "Scanner" */
    int levels;              /**< its levels */
    int separate_per_level;  /**< each one built is a level higher */
    int level_count;         /**< the levels its tables give: hslabs_tables_building_level */
} hslabs_building_type;

/** A level of a building type, from 0; -1 for a value its tables do not give at that level. */
typedef struct hslabs_building_level {
    int cost;           /**< what building it costs */
    int build_seconds;  /**< the time building it takes */
    int red_star_level; /**< the Red Star level it needs */
    int scan_cost;      /**< for a scanner: what a scan costs */
    int scan_seconds;   /**< for a scanner: the time a scan takes */
} hslabs_building_level;

/** A level of planet upgrade. */
typedef struct hslabs_planet_upgrade {
    int cost;           /**< what the upgrade costs */
    int seconds;        /**< the time it takes */
    int red_star_level; /**< the Red Star level it needs, 0 for none */
} hslabs_planet_upgrade;

/** What buying a building of a type costs in the client's star now, as the game's buy command works it out. */
typedef struct hslabs_building_quote {
    int similar; /**< the player's buildings of the type in the star */
    int cost;    /**< what it costs */
    int seconds; /**< the time building it takes */
} hslabs_building_quote;

/** Reads the game's tables. *tables is null unless the result is HSLABS_OK. */
hslabs_result hslabs_read_tables(hslabs_client *client, hslabs_tables_view **tables);
void hslabs_free_tables(hslabs_tables_view *tables);
void hslabs_tables_info(const hslabs_tables_view *tables, hslabs_tables *out);
/** Each returns 0, or -1 for an index out of range. */
int hslabs_tables_sector_row(const hslabs_tables_view *tables, int row, hslabs_sector_row *out);
int hslabs_tables_sector_row_planet_type(const hslabs_tables_view *tables, int row, int index, char *type, int capacity);
int hslabs_tables_planet_type(const hslabs_tables_view *tables, int type, hslabs_planet_type *out);
int hslabs_tables_planet_type_model(const hslabs_tables_view *tables, int type, int index, char *model, int capacity);
int hslabs_tables_planet_type_storage(const hslabs_tables_view *tables, int type, int level, int *storage);
int hslabs_tables_building_type(const hslabs_tables_view *tables, int type, hslabs_building_type *out);
int hslabs_tables_building_level(const hslabs_tables_view *tables, int type, int level, hslabs_building_level *out);
int hslabs_tables_planet_upgrade(const hslabs_tables_view *tables, int level, hslabs_planet_upgrade *out);

/** What buying a building of `type` (a building type's name) costs in the client's star now: HSLABS_REFUSED for no
 * such type. */
hslabs_result hslabs_quote_building(hslabs_client *client, const char *type, hslabs_building_quote *quote);

/* ---- Replaying a recording ---- */

/** Hands the client a message a recording kept (`size` bytes, as the message listener gave them), as its connection
 * hands what it receives: a recorded login and star data put a client that never connected in that star. Only before
 * hslabs_connect; a client that replayed a message stays offline, and hslabs_connect refuses it. HSLABS_OK;
 * HSLABS_NOT_FOUND for bytes that are no message of the game's; HSLABS_REFUSED for a client that connected or a
 * forecast. */
hslabs_result hslabs_replay_message(hslabs_client *client, const uint8_t *bytes, int size, hslabs_outcome *outcome);

/* ---- Rebuilt stars ---- */

/** What a message is, as far as a rebuild needs it (hslabs_recorded_message's kind). */
typedef enum hslabs_recorded_kind {
    HSLABS_RECORDED_UNREADABLE = 0,       /**< too short, or cut short */
    HSLABS_RECORDED_UNKNOWN = 1,          /**< of a type the game does not make */
    HSLABS_RECORDED_OTHER = 2,            /**< a message a rebuild does not use */
    HSLABS_RECORDED_STAR_DATA = 3,        /**< a star's snapshot, as the client gets it on arriving */
    HSLABS_RECORDED_PLAYER_UPDATE = 4,    /**< the player's whole record */
    HSLABS_RECORDED_SCHEDULED_ORDERS = 5, /**< orders the server confirmed for a star's ticks */
    HSLABS_RECORDED_HELD_ORDERS = 6,      /**< the orders a corporation holds for a White Star's later ticks */
    HSLABS_RECORDED_CLIENT_TURN = 7,      /**< the client's checksum of a star at a tick, which the client sends */
    HSLABS_RECORDED_CHECKPOINT = 8        /**< the server's checkpoint of a star at a tick */
} hslabs_recorded_kind;

/** What a message says, as far as a rebuild needs it. */
typedef struct hslabs_recorded_message {
    int kind;                 /**< an hslabs_recorded_kind */
    int type;                 /**< its type, the bytes' first two; -1 for fewer than two bytes */
    char name[96];            /**< its class; "unknown" for a type the game does not make */
    int64_t star;             /**< star data, scheduled orders, a client turn, a checkpoint: the star */
    int64_t player;           /**< a player update: the player */
    int subtick;              /**< star data: the tick it starts at; a client turn, a checkpoint: the tick */
    int checksum;             /**< a client turn: the client's checksum */
    int orders;               /**< star data, scheduled orders, held orders: how many orders it carries */
    int fast_forward_seconds; /**< star data: the seconds the client fast-forwards the star on arriving */
} hslabs_recorded_message;

/** Reads what a message's bytes (its type then its body, as the message listener gives them) say. Needs the runtime
 * started. HSLABS_OK, or HSLABS_FAILED on an error inside the library. */
hslabs_result hslabs_read_recorded_message(const uint8_t *bytes, int size, hslabs_recorded_message *out);

/** A star rebuilt from its snapshot and played on in the process, never reaching a server. */
typedef struct hslabs_rebuilt_star hslabs_rebuilt_star;

/** An order the star was to run at its next tick (hslabs_rebuilt_star_due). */
typedef struct hslabs_rebuilt_order {
    int subtick;     /**< the tick it is for */
    char class_name[96]; /**< its class, such as "LogicCommandActivateModule" */
    int64_t player;  /**< whose it is */
    int ship;        /**< the ship it names, or -1 */
    char module[64]; /**< the type of the ship's module it names, or "" */
    int runs;        /**< 1 when the star takes it, checked now */
} hslabs_rebuilt_order;

/** A ship as the rebuilt star has it now (hslabs_rebuilt_star_ship). */
typedef struct hslabs_rebuilt_ship {
    int id;                       /**< its object id */
    int64_t owner;                /**< the player it belongs to; 0 for Cerberus */
    char type[64];                /**< its data name, such as "Battleship" */
    int level;                    /**< ShipUpgradeLevel, from 0 */
    int hp;                       /**< its hull now */
    int max_hp;                   /**< its hull when whole */
    int64_t last_damaged_by;      /**< the player who damaged it last; 0 for none */
    int jumping;                  /**< 1 for a jump under way */
    int destroyed_pending_jump;   /**< 1 when destroyed and jumping home */
    int drone;                    /**< 1 for a drone */
    int drone_lifetime_ticks;     /**< for a drone: the ticks it has left */
} hslabs_rebuilt_ship;

/** Reads each ship of the client's star as a rebuild follows it, by object id: at most capacity into ships, *count set
 * to how many there are. HSLABS_OK; HSLABS_NO_STAR. */
hslabs_result hslabs_read_ship_states(hslabs_client *client, hslabs_rebuilt_ship *ships, int capacity, int *count);

/** A recorded star's or player's message described as the game's C# capture tool exports it beside a recording. */
typedef struct hslabs_recorded_export hslabs_recorded_export;
/** Exports a recorded star data or player update message, loaded as the client loads it. HSLABS_OK;
 * HSLABS_NOT_FOUND for a message of another kind; HSLABS_FAILED for one that cannot be read. Needs a client open, for
 * the data tables. *exported is null unless the result is HSLABS_OK. */
hslabs_result hslabs_export_recorded_message(const uint8_t *bytes, int size, hslabs_recorded_export **exported);
void hslabs_free_recorded_export(hslabs_recorded_export *exported);
/** Whether it is a star's (1) or the player's (0), and for a star the size of its save data. */
void hslabs_recorded_export_info(const hslabs_recorded_export *exported, int *star, int *save_data_size);
/** For a star: its save data, decompressed as the client loads it; save_data_size bytes. */
const uint8_t *hslabs_recorded_export_save_data(const hslabs_recorded_export *exported);
/** The description, as JSON indented by two spaces. */
const char *hslabs_recorded_export_json(const hslabs_recorded_export *exported);

/** Sets up the star a star data message's bytes give, as the client sets it up on arriving, fast-forward included.
 * HSLABS_REFUSED for bytes that are not a readable star data message, HSLABS_FAILED on an error inside the library;
 * *star is null unless the result is HSLABS_OK. */
hslabs_result hslabs_load_rebuilt_star(const uint8_t *bytes, int size, hslabs_rebuilt_star **star);
/** As hslabs_load_rebuilt_star, and records the fast-forward of the star's time away as the load makes it, read for
 * the star's owner: hslabs_rebuilt_star_fast_forward gives it. */
hslabs_result hslabs_load_rebuilt_star_recording_fast_forward(const uint8_t *bytes, int size,
                                                              hslabs_rebuilt_star **star);
/** The fast-forward hslabs_load_rebuilt_star_recording_fast_forward recorded, read with hslabs_fast_forward_info and
 * hslabs_fast_forward_state (its arrival is 0) and freed with hslabs_free_fast_forward. HSLABS_NOT_FOUND for a star
 * loaded otherwise or with no time away. */
hslabs_result hslabs_rebuilt_star_fast_forward(const hslabs_rebuilt_star *star, hslabs_fast_forward **fast_forward);
/** Begins a replay of the star from its tick now, in the capture tool's replay format, for a rebuild that plays it:
 * local_player is the recording account's player; our_corporation, when has_our_corporation, its corporation. A
 * replay already begun is dropped. */
void hslabs_rebuilt_star_record_replay(hslabs_rebuilt_star *star, int64_t local_player, int has_our_corporation,
                                       int64_t our_corporation);
/** For a replay begun: a frame of the star as it is, taken once a tick. */
void hslabs_rebuilt_star_sample_replay(hslabs_rebuilt_star *star);
/** For a replay begun: an order the server confirmed, before the tick it is for runs. ship is -1 and module empty or
 * null for none; ran is 1 for an order that ran. */
void hslabs_rebuilt_star_note_replay_order(hslabs_rebuilt_star *star, const char *class_name, int64_t player, int ship,
                                           const char *module, int ran);
/** For a replay begun: a ship gone, how ("destroyed", "jumped" or "expired"), with the player who damaged it last. */
void hslabs_rebuilt_star_note_replay_loss(hslabs_rebuilt_star *star, int ship, int64_t last_damaged_by,
                                          const char *how);
/** Ends the replay begun, giving it in *replay, read as hslabs_read_replay's is and freed with hslabs_free_replay.
 * HSLABS_NOT_FOUND when none was begun. */
hslabs_result hslabs_rebuilt_star_end_replay(hslabs_rebuilt_star *star, hslabs_replay **replay);
void hslabs_free_rebuilt_star(hslabs_rebuilt_star *star);
int64_t hslabs_rebuilt_star_id(const hslabs_rebuilt_star *star);
/** The tick the star is at. */
int hslabs_rebuilt_star_subtick(const hslabs_rebuilt_star *star);
/** The client's checksum of the star now. */
int hslabs_rebuilt_star_checksum(const hslabs_rebuilt_star *star);
/** The game's ticks a second. Needs the runtime started. */
int hslabs_ticks_per_second(void);
/** Schedules the orders a scheduled orders message for the star holds, those for ticks it has passed left out; gives
 * how many and sets *last_subtick to the last tick one is for, or gives -1 for bytes that are not a readable scheduled
 * orders message. */
int hslabs_rebuilt_star_schedule(hslabs_rebuilt_star *star, const uint8_t *bytes, int size, int *last_subtick);
/** Schedules a held orders message's orders for the star's later ticks; gives how many and sets *last_subtick to the
 * last tick one is for, or gives -1 for bytes that are not a readable held orders message. */
int hslabs_rebuilt_star_schedule_held(hslabs_rebuilt_star *star, const uint8_t *bytes, int size, int *last_subtick);
/** Reads the orders scheduled for the next tick into the star's due list, checked as the star checks them, and gives
 * how many; hslabs_rebuilt_star_due_order reads each. */
int hslabs_rebuilt_star_due(hslabs_rebuilt_star *star);
int hslabs_rebuilt_star_due_order(const hslabs_rebuilt_star *star, int index, hslabs_rebuilt_order *out);
/** Plays the star on one tick. HSLABS_OK, or HSLABS_FAILED on an error inside the library. */
hslabs_result hslabs_rebuilt_star_tick(hslabs_rebuilt_star *star);
/** Reads the star's ships into its ship list, by id, and gives how many; hslabs_rebuilt_star_ship reads each. */
int hslabs_rebuilt_star_ships(hslabs_rebuilt_star *star);
int hslabs_rebuilt_star_ship(const hslabs_rebuilt_star *star, int index, hslabs_rebuilt_ship *out);
/** The name a player goes by in the star: "Cerberus" for 0, "player <id>" for one it does not name. */
void hslabs_rebuilt_star_player_name(const hslabs_rebuilt_star *star, int64_t player, char *name, int capacity);
/** Reads the star in full, for no player, as hslabs_read_star reads a client's. */
hslabs_result hslabs_rebuilt_star_read(const hslabs_rebuilt_star *star, hslabs_star_view **view);
/** Reads a player's corporation as the rebuilt star knows it, 0 for none. HSLABS_OK; HSLABS_NOT_FOUND for a player
 * the star does not list. */
hslabs_result hslabs_rebuilt_star_player_corporation(const hslabs_rebuilt_star *star, int64_t player,
                                                    int64_t *corporation);
/** Records the ships that leave the rebuilt star while on (1), or stops (0). */
void hslabs_rebuilt_star_record_departures(hslabs_rebuilt_star *star, int on);
/** Reads the ships that left the rebuilt star since the last call while recorded, in the order they left, as
 * hslabs_take_departures reads a client's. HSLABS_OK. */
hslabs_result hslabs_rebuilt_star_take_departures(hslabs_rebuilt_star *star, hslabs_departure *departures,
                                                  int capacity, int *count);
/** Reads the orders a recorded HeldOrders message holds, as the answer to hslabs_ask_held_orders gives them: at most
 * capacity into orders, *count set to how many there are. HSLABS_OK; HSLABS_REFUSED for bytes that are not a
 * readable HeldOrders message; HSLABS_FAILED on an error inside the library. */
hslabs_result hslabs_read_recorded_held_orders(const uint8_t *bytes, int size, hslabs_held_order *orders,
                                               int capacity, int *count);

#ifdef __cplusplus
}
#endif

#endif /* HSLABS_H */
