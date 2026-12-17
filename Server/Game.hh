#pragma once

#include <Server/TeamManager.hh>

#include <Shared/Simulation.hh>

#include <array>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class Client;

class GameInstance {
    std::set<Client *> clients;
    // how long nobody has been here
    uint32_t empty_ticks = 0;
    TeamManager team_manager;
    // The squads of the sandbox. A squad exists while it has a code; its team entity
    // (made once in init) is what the flowers of its members have as their team.
    struct Squad {
        EntityID team;
        uint8_t color = 0;
        std::string code;
    };
    std::array<Squad, MAX_SQUADS> squads;
    void squad_set(Client *, EntityID team, uint8_t color, std::string const &code, uint8_t result);
    void squad_cleanup();
    // sandbox: the bosses each player spawned (some of them dead by now), by account, or by
    // connection for an anonymous player
    std::unordered_map<std::string, std::vector<EntityID>> player_bosses;
    // sandbox: more than SANDBOX_MOB_OVERFLOW mobs: everybody is disconnected, everything goes
    void clear_overflowing_sandbox();
public:
    Simulation simulation;
    uint8_t gamemode;
    GameInstance(uint8_t);
    uint8_t mode() const { return gamemode; }
    // the connections in this world (the developer menu's Players tab)
    std::set<Client *> const &client_list() const { return clients; }
    uint32_t idle_ticks() const { return empty_ticks; }
    // is anybody in it besides `client`?
    bool has_others(Client const *client) const;
    // before the world is taken down: everything in it goes, so that what is counted
    // for the whole server (players, petals) stays right
    void shutdown();
    // the signed-in players that are in the world (for the master's crash backup)
    void collect_backup(std::vector<struct BackupPlayer> &);
    void init();
    void tick();
    void add_client(Client *, EntityID);
    void remove_client(Client *);
    // sandbox: whether the player has room for one more boss (SANDBOX_PLAYER_BOSS_LIMIT), and
    // the note of the one they spawned
    bool player_boss_allowed(Client *);
    void add_player_boss(Client *, EntityID);
    // The squads (sandbox only): a player is in one, or in the normal group. Each tells
    // the player how it went (SquadResult)
    void squad_create(Client *);
    void squad_join(Client *, std::string const &code);
    void squad_leave(Client *);
    // The progress saves of an account only exist as the entities of its camera
    // (and in the master). save_progress sends a new one to the master,
    // apply_progress puts a restored one into the camera and its inventory and
    // returns the score, drop_progress removes the entity of one, and
    // show_progress_saves makes entities of the list the master sent.
    void save_progress(Client *);
    uint32_t apply_progress(Client *, struct PlayerProgress const &);
    void drop_progress(Client *, uint64_t restore_id);
    void show_progress_saves(Client *, std::vector<struct PlayerProgress> const &);
    // the saves a camera shows (for a client that moves to the other game)
    std::vector<struct PlayerProgress> progress_of(Client *);
};