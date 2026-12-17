#pragma once

#include <Shared/EntityDef.hh>

#include <cstdint>
#include <string>
#include <vector>


enum Clientbound {
    kClientUpdate,
    kVoiceRelay,
    // TDM / sandbox cannot be opened: u8 the mode asked for, u8 the one that is on
    kWorldBusy,
    // the players of the developer's arena (answer to DevCommandID::kListPlayers): u16 count, then
    // for each u32 id, string name, u8 flags (1 you, 2 a developer account, 4 temporary developer)
    kDevPlayers
};

enum Serverbound {
    kVerify,
    kClientInput,
    kClientSpawn,
    kPetalSwap,
    kPetalDelete,
    kChatSend,
    kGamemodeSwitch,
    kProgressSave,
    kDevCommand,
    // proximity voice chat: uint8 0 off / 1 mic open / 2 talking
    kVoiceState,
    // a piece of the WebRTC handshake for a nearby player (uint32 flower, string)
    kVoiceSignal
};

// subcommands of Serverbound::kDevCommand: the developer menu. The playground tools are for
// everybody in the sandbox and, in every mode, for a developer (accounts.is_dev on the master)
// who has the dev skin on. The skin switch is for developers only, and so are the drops and
// the restore
namespace DevCommandID {
    enum : uint8_t {
        kSetLevel,        // uint8: the level (1 - MAX_LEVEL), the score follows
        kSetScore,        // uint32: the score
        kGivePetal,       // uint8: petal id, goes to the first empty slot
        kToggleInvincible,
        kSpawnMob,        // uint8: mob id, appears near the player
        kClearMobs,
        kReloadPetals,    // no argument: every petal of the loadout is ready at once
        kSquadCreate,     // no argument: a new squad, the player is in it
        kSquadJoin,       // string: the code of the squad
        kSquadLeave,      // no argument: back to the normal group (FFA)
        kToggleSkin,      // no argument: the dev skin on / off (developers only)
        kSetDrops,        // uint8 mode (DevDrop), uint8 petal id, uint8 count 1 - 3
        kRestore,         // string account uuid, string petal ids, uint8 level (0: from the petals)
        kListPlayers,     // no argument: the server answers with Clientbound::kDevPlayers (real developers only)
        kSetTempDev       // uint32 player id (from that list), uint8 1 give / 0 take back temporary developer
                          // tools: kept in this server's memory only, until the player leaves (real developers only)
    };
}

enum CloseReason {
    kServer = 4001,
    kProtocol = 4002,
    kOutdated = 4003,
    kRecovered = 4004,
    kExpired = 4005,      // PL-P older than a week: log in again
    kUnauthorized = 4006, // uuid / PL-P not accepted by the master
    kSandboxCleared = 4007 // the sandbox had too many mobs: everybody out, everything cleared
};

class Writer {
public:
    uint8_t *at;
    uint8_t *packet;
    template<typename T>
    class Encoder {
        friend class Writer;
        static void write(Writer &, T const &);
    };

    template<typename T>
    class Encoder<std::vector<T>> {
        friend class Writer;
        static void write(Writer &w, std::vector<T> const &v) {
            w.write<uint32_t>(v.size());
            for (T const &x : v) w.write<T>(x);
        };
    };

    Writer(uint8_t *);
    template<typename T>
    void write(T const &v) {
        Encoder<T>::write(*this, v);
    };
    void push(uint8_t);
};

class Reader {
public:
    template<typename T>
    class Decoder {
        friend class Reader;
        static T read(Reader &);
        static void read(Reader &, T &);
    };

    template<typename T>
    class Decoder<std::vector<T>> {
        friend class Reader;
        static std::vector<T> read(Reader &r) {
            uint32_t len = r.read<uint32_t>();
            std::vector<T> ret(len);
            for (uint32_t i = 0; i < len; ++i)
                r.read<T>(ret[i]);
            return ret;
        }

        static void read(Reader &r, std::vector<T> &v) {
            uint32_t len = r.read<uint32_t>();
            v.resize(len);
            for (uint32_t i = 0; i < len; ++i)
                r.read<T>(v[i]);
        }
    };

    uint8_t const *packet;
    uint8_t const *at;
    Reader(uint8_t const *);

    template<typename T>
    T read() {
        return Decoder<T>::read(*this);
    }

    template<typename T>
    void read(T &v) {
        Decoder<T>::read(*this, v);
    }

    uint8_t next();
};

class Validator {
public:
    uint8_t const *at;
    uint8_t const *end;
    Validator(uint8_t const *, uint8_t const *);

    uint8_t validate_uint8();
    uint8_t validate_uint32();
    uint8_t validate_uint64();
    uint8_t validate_float();
    uint8_t validate_string(uint32_t);
};
