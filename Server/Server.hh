#pragma once

#include <Server/Game.hh>

#include <set>
#include <csignal>

class Client;

size_t const MAX_PACKET_LEN = 64 * 1024;

#ifdef WASM_SERVER
class WebSocketServer {
public:
    WebSocketServer();
};
#else
#include <App.h>
typedef uWS::App WebSocketServer;
#endif

namespace Server {
    extern uint8_t OUTGOING_PACKET[MAX_PACKET_LEN];
    // The worlds. FFA always runs. TDM and the sandbox are made when somebody goes
    // there, only ONE of the two at a time, and it is taken down after 30 seconds
    // without players. The two share one place in memory, which holds nothing
    // until it is first used
    class Games {
        GameInstance *ffa = nullptr;
        GameInstance *extra = nullptr; // TDM or the sandbox
    public:
        // the world of this mode if it exists, else nullptr
        GameInstance *find(uint8_t mode);
        // false: the other of TDM / sandbox is on with somebody (other than `asking`) in it
        bool can_open(uint8_t mode, Client const *asking) const;
        // the world of this mode, made now if needed (only when can_open)
        GameInstance &open(uint8_t mode);
        // the mode that holds the second place, kNumGamemodes = none
        uint8_t extra_mode() const;
        // takes the second world down when nobody has been on it for 30 seconds
        void close_idle();
        template<typename F> void for_each(F f) {
            if (ffa != nullptr) f(*ffa);
            if (extra != nullptr) f(*extra);
        }
    };
    extern Games games;
    extern std::array<uint32_t, PetalID::kNumPetals> petal_count_tracker;
    #ifdef WASM_SERVER
    extern WebSocketServer server;
    #endif
    extern volatile sig_atomic_t is_draining;
    extern bool is_stopping;
    extern uint32_t player_count;
    extern void init();
    extern void run();
    extern void tick();
    extern void stop();
};