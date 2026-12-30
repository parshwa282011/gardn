#pragma once

#include <Shared/Binary.hh>
#include <Shared/EntityDef.hh>

#include <array>
#include <cstdint>
#include <set>
#include <string>

#ifdef WASM_SERVER
class WebSocket;
#else
#include <App.h>
class Client;
typedef uWS::WebSocket<false, true, Client> WebSocket;
#endif

class GameInstance;

class Client {
public:
    GameInstance *game;
    EntityID camera;
    // what the client has been told about: the keys (EntityID::make_hash) of the entities in its
    // view, lowest first (_update_client in Game.cc keeps them that way)
    std::vector<uint32_t> in_view;
    WebSocket *ws;
    uint8_t verified = 0;
    uint8_t seen_arena = 0;
    // account (empty uuid = anonymous: can play, cannot save progress)
    std::string account_uuid;
    // voice chat handshake pieces this client may still send (refilled every tick)
    uint16_t voice_tokens = 60;
    // Developer status. dev_account comes from the account on the master (accounts.is_dev, the
    // same flag Parteria uses): it is what opens the dev menu in every game mode. The dev password
    // typed in the browser only gives the dev skin (a looks-only easter egg).
    uint8_t dev_account = 0;
    // a developer gave this player developer tools for as long as they stay on this server: only
    // here, in memory (nothing is told to the master, it ends with the connection). Then dev_account
    // is 1 as well, so everything that asks for a developer works, and the camera says 2
    uint8_t temp_dev = 0;
    uint8_t dev_skin = 0;       // the dev skin is on (a developer can switch it in the menu)
    uint8_t dev_skin_chosen = 0; // a developer already picked: the password is not looked at again
    // once a developer used the tools in a real mode this connection's progress is never saved,
    // counted for the leaderboards or kept in the crash backup
    uint8_t dev_used = 0;
    // what the flower drops when it dies (DevDrop), set in the menu
    uint8_t dev_drop_mode = 0;
    uint8_t dev_drop_petal = 0;
    uint8_t dev_drop_count = 1;
    uint8_t verifying = 0;      // waiting for the master to answer
    uint64_t pending_recovery_id = 0;
    uint8_t pending_gamemode = 0;
    // a spawn that is waiting for the master to hand over the save it restores
    uint8_t restoring = 0;
    uint8_t restoring_skin = 0;
    std::string restoring_name;
    uint64_t restoring_id = 0;
    // what the player had before going into the sandbox (nothing that happens in the
    // sandbox is kept): it is put back when they leave it
    bool sandbox_snapshot = false;
    uint32_t sandbox_respawn_level = 1;
    std::array<PetalID::T, 2 * MAX_SLOT_COUNT> sandbox_inventory = {};
    // tells the connections apart (who an anonymous player's sandbox bosses belong to)
    uint32_t serial = 0;
    Client();
    // `saves`: what the master has for the account, shown as progress entities
    void init(uint64_t, uint8_t, std::vector<struct PlayerProgress> const & = {});
    // status: 1 accepted, 2 PL-P expired, 3 master unreachable, else refused
    void on_account(uint8_t status, std::vector<struct PlayerProgress> &saves, bool is_dev = false);
    // the answer to Master::request_restore. status: 1 here it is (`progress`),
    // 4 the save is gone, anything else: the master could not be asked
    void on_restore(uint8_t status, struct PlayerProgress const *progress);
    // puts a player into the world (name, dev skin, the save it restores or null)
    void spawn(std::string const &name, uint8_t skin, struct PlayerProgress const *progress);
    // a developer with the skin on: the tools of the dev menu work in every game mode
    bool dev_active() const { return dev_account && dev_skin; }
    // a developer account for real, not a temporary one: only these give and take temporary tools
    bool dev_real() const { return dev_account && !temp_dev; }
    // gives (1) or takes back (0) temporary developer tools; nothing for a real developer
    void set_temp_dev(uint8_t on);
    // tells a real developer who is in the arena (Clientbound::kDevPlayers)
    void send_dev_players();
    // the dev skin on / off, on the camera and the flower
    void set_dev_skin(uint8_t on);
    // copies the developer state to the camera (the menu shows it): after a new camera or a change
    void sync_dev_state();
    // a developer used the tools in a real mode: from now on nothing of this player is kept
    void mark_dev_used();
    // a new flower without dev mode: it is kept again like anybody's
    void clear_dev_used();
    // says something about a developer command to the player (DevResult)
    void dev_notice(uint8_t result);
    void move(uint8_t gamemode);
    // tells the player that a world cannot be opened now
    void world_busy(uint8_t wanted);
    void remove();
    void disconnect(int = CloseReason::kProtocol, std::string const & = "Protocol Error");
    uint8_t alive();

    void send_packet(uint8_t const *, size_t);
    //takes in a bool expr
    //if true, packet reading should be terminated
    //optionally, the client can also be disconnected
    bool check_invalid(bool);
    static void on_message(WebSocket *, std::string_view, uint64_t);
    static void on_disconnect(WebSocket *, int, std::string_view);
};

#ifdef WASM_SERVER
class WebSocket {
    int ws_id;
public:
    Client client;
    WebSocket(int);
    Client *getUserData();
    int id() const { return ws_id; }
    void send(uint8_t const *, size_t);
    void end(int, std::string const &);
};
#endif