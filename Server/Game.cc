#include <Server/Game.hh>

#include <Server/Client.hh>
#include <Server/EntityFunctions.hh>
#include <Server/Master.hh>
#include <Server/PetalTracker.hh>
#include <Server/Server.hh>
#include <Server/Spawn.hh>

#include <Shared/Binary.hh>
#include <Shared/Entity.hh>
#include <Shared/Map.hh>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <iterator>
#include <cstdlib>
#include <ctime>

// What one entity changed this tick (Entity::write<false>) is the same bytes for every client
// that sees it, so with more than one client in the world it is written once and copied
struct DeltaCache {
    static uint32_t const kCapacity = 256 * 1024;
    // no entity has a change anywhere near this long: when less than this is left, nothing more is kept
    static uint32_t const kMaxDelta = 4096;
    uint32_t serial = 0;
    uint32_t used = 0;
    // by the id of the entity: stamp == serial when this tick's bytes are in the buffer
    uint32_t stamp[ENTITY_CAP] = {};
    uint32_t offset[ENTITY_CAP];
    uint16_t length[ENTITY_CAP];
    uint8_t bytes[kCapacity];

    // a new tick: what was kept is not good any more
    void begin() {
        if (++serial == 0) {
            std::fill(std::begin(stamp), std::end(stamp), 0);
            serial = 1;
        }
        used = 0;
    }
    // writes the changes of `ent` (not its creation) to `writer`
    void write(Writer *writer, Entity &ent) {
        uint32_t const slot = ent.id.id;
        if (stamp[slot] != serial) {
            if (used + kMaxDelta > kCapacity) {
                ent.write(writer, 0);
                return;
            }
            Writer kept(bytes + used);
            ent.write(&kept, 0);
            offset[slot] = used;
            length[slot] = kept.at - kept.packet;
            used += length[slot];
            stamp[slot] = serial;
        }
        std::memcpy(writer->at, bytes + offset[slot], length[slot]);
        writer->at += length[slot];
    }
};
static DeltaCache g_deltas;

// The entities a client is told about this tick, as keys (EntityID::make_hash) lowest first, like
// Client::in_view which it is compared with. Kept between calls: nothing allocates in steady state
static std::vector<uint32_t> g_view;

static EntityID _key_id(uint32_t key) {
    return EntityID(static_cast<EntityID::id_type>(key >> 16), static_cast<EntityID::hash_type>(key & 0xffff));
}

static void _update_client(Simulation *sim, Client *client, DeltaCache *deltas) {
    if (client == nullptr) return;
    if (!client->verified) return;
    if (sim == nullptr) return;
    if (!sim->ent_exists(client->camera)) return;
    std::vector<uint32_t> &view = g_view;
    view.clear();
    view.push_back(EntityID::make_hash(client->camera));
    Entity &camera = sim->get_ent(client->camera);
    if (sim->ent_exists(camera.get_player())) 
        view.push_back(EntityID::make_hash(camera.get_player()));
    if (sim->arena_info.gamemode == Gamemode::kTDM) {
        Entity &team = sim->get_ent(camera.get_team());
        for (EntityID dot_id : team.minimap_dots) view.push_back(EntityID::make_hash(dot_id));
    }
    for (EntityID dot_id : sim->arena_info.leader_dots) {
        if (sim->get_ent(dot_id).get_team() != camera.get_team())
            view.push_back(EntityID::make_hash(dot_id));
    }
    for (EntityID save_id : camera.progress_saves) view.push_back(EntityID::make_hash(save_id));
    for (EntityID dot_id : camera.tracker_dots)
        if (sim->ent_exists(dot_id)) view.push_back(EntityID::make_hash(dot_id));
    Writer writer(Server::OUTGOING_PACKET);
    writer.write<uint8_t>(Clientbound::kClientUpdate);
    writer.write<uint8_t>(client->seen_arena);
    writer.write<uint8_t>(Server::is_draining);
    writer.write<EntityID>(client->camera);
    sim->spatial_hash.query(camera.get_camera_x(), camera.get_camera_y(), 
    960 / camera.get_fov() + 100, 540 / camera.get_fov() + 100, 
    [&](Simulation *, Entity &ent){
        view.push_back(EntityID::make_hash(ent.id));
        if (ent.has_component(kSegmented) && ent.has_component(kAnimation)) {
            if (sim->ent_exists(ent.get_seg_head())) view.push_back(EntityID::make_hash(ent.get_seg_head()));
            if (sim->ent_exists(ent.get_seg_tail())) view.push_back(EntityID::make_hash(ent.get_seg_tail()));
        }
    });
    std::sort(view.begin(), view.end());
    view.erase(std::unique(view.begin(), view.end()), view.end());

    // what the client had and does not have now goes (both lists are in order, so this is one pass)
    std::vector<uint32_t> const &had = client->in_view;
    for (size_t h = 0, v = 0; h < had.size(); ++h) {
        while (v < view.size() && view[v] < had[h]) ++v;
        if (v < view.size() && view[v] == had[h]) continue;
        writer.write<EntityID>(_key_id(had[h]));
    }

    writer.write<EntityID>(NULL_ENTITY);
    //upcreates
    for (size_t v = 0, h = 0; v < view.size(); ++v) {
        while (h < had.size() && had[h] < view[v]) ++h;
        uint8_t create = !(h < had.size() && had[h] == view[v]);
        EntityID id = _key_id(view[v]);
        DEBUG_ONLY(assert(sim->ent_exists(id));)
        Entity &ent = sim->get_ent(id);
        writer.write<EntityID>(id);
        writer.write<uint8_t>(create | (ent.pending_delete << 1));
        if (create || deltas == nullptr) ent.write(&writer, create);
        else deltas->write(&writer, ent);
    }
    writer.write<EntityID>(NULL_ENTITY);
    // it has all of these now
    client->in_view.assign(view.begin(), view.end());
    //write arena stuff
    sim->arena_info.write(&writer, !client->seen_arena);
    client->seen_arena = 1;
    client->send_packet(writer.packet, writer.at - writer.packet);
}

GameInstance::GameInstance(uint8_t mode) : simulation(), clients(), team_manager(&simulation), gamemode(mode) {}

void GameInstance::init() {
    simulation.arena_info.set_gamemode(gamemode);
    if (gamemode == Gamemode::kSandbox) {
        // mobs only in the PvP area (the right half), the normal area has none
        for (uint32_t i = 0; i < SANDBOX_MOB_CAP; ++i)
            Map::spawn_random_mob(&simulation, SANDBOX_PVP_LEFT + 200 + frand() * (SANDBOX_WIDTH - SANDBOX_PVP_LEFT - 400), 200 + frand() * (SANDBOX_HEIGHT - 400));
        // the teams of the squads (each squad has its own color)
        uint8_t const squad_colors[MAX_SQUADS] = { ColorID::kPurple, ColorID::kOrange };
        for (uint32_t i = 0; i < MAX_SQUADS; ++i) {
            Entity &team = simulation.alloc_ent();
            team.add_component(kRelations);
            team.set_color(squad_colors[i]);
            team.set_team(team.id);
            team.set_parent(team.id);
            squads[i].team = team.id;
            squads[i].color = squad_colors[i];
        }
    } else
        for (uint32_t i = 0; i < ENTITY_CAP / 2; ++i)
            Map::spawn_random_mob(&simulation, frand() * ARENA_WIDTH, frand() * ARENA_HEIGHT);
    if (gamemode == Gamemode::kTDM) {
        team_manager.add_team(ColorID::kBlue);
        team_manager.add_team(ColorID::kRed);
    }
}

static std::string _boss_owner(Client const *client) {
    if (!client->account_uuid.empty()) return client->account_uuid;
    return "#" + std::to_string(client->serial);
}

bool GameInstance::player_boss_allowed(Client *client) {
    std::vector<EntityID> &bosses = player_bosses[_boss_owner(client)];
    std::erase_if(bosses, [&](EntityID const &id){ return !simulation.ent_alive(id); });
    return bosses.size() < SANDBOX_PLAYER_BOSS_LIMIT;
}

void GameInstance::add_player_boss(Client *client, EntityID id) {
    player_bosses[_boss_owner(client)].push_back(id);
}

void GameInstance::clear_overflowing_sandbox() {
    uint32_t mobs = 0;
    simulation.for_each_allocated([&](Simulation *, Entity &ent) {
        if (ent.has_component(kMob) && !ent.pending_delete) ++mobs;
    });
    if (mobs <= SANDBOX_MOB_OVERFLOW) return;
    std::cout << "sandbox overflow: " << mobs << " mobs, disconnecting " << clients.size() << " players and clearing\n";
    // the players first (a copy: disconnecting takes them out of the set)
    std::vector<Client *> const kicked(clients.begin(), clients.end());
    for (Client *client : kicked)
        client->disconnect(CloseReason::kSandboxCleared, "Sandbox cleared: too many mobs");
    // then everything in it: no drops, no score. Their cameras and flowers go too, so that
    // nothing of what they had is there to come back to
    simulation.for_each_allocated([](Simulation *sim, Entity &ent) {
        if (ent.pending_delete) return;
        if (!ent.has_component(kMob) && !ent.has_component(kFlower) && !ent.has_component(kCamera) &&
            !ent.has_component(kPetal) && !ent.has_component(kDrop) && !ent.has_component(kWeb)) return;
        BitMath::set(ent.flags, EntityFlags::kIsDespawning);
        BitMath::set(ent.flags, EntityFlags::kNoDrops);
        ent.despawn_tick = 0;
        sim->request_delete(ent.id);
    });
    player_bosses.clear();
}

bool GameInstance::has_others(Client const *client) const {
    for (Client const *other : clients)
        if (other != client) return true;
    return false;
}

void GameInstance::shutdown() {
    // first everything is marked as going (a flower whose camera is going does not
    // respawn), then each gets what happens when it goes: no drops, no score
    simulation.for_each_allocated([](Simulation *, Entity &ent) {
        BitMath::set(ent.flags, EntityFlags::kIsDespawning);
        BitMath::set(ent.flags, EntityFlags::kNoDrops);
        ent.despawn_tick = 0;
        ent.last_damaged_by = NULL_ENTITY;
        ent.pending_delete = 1;
    });
    simulation.for_each_allocated([](Simulation *sim, Entity &ent) {
        if (ent.deletion_tick == 0) {
            ent.deletion_tick = 1;
            entity_on_death(sim, ent);
        }
    });
    player_bosses.clear();
}

void GameInstance::tick() {
    if (clients.empty()) ++empty_ticks;
    else empty_ticks = 0;
    simulation.tick();
    if (gamemode == Gamemode::kSandbox)
        clear_overflowing_sandbox();
    if (gamemode == Gamemode::kSandbox)
        squad_cleanup();
    if (gamemode == Gamemode::kTDM)
        team_manager.tick();
    // (with one client there is nobody to share the bytes of a change with)
    DeltaCache *deltas = nullptr;
    if (clients.size() >= 2) {
        g_deltas.begin();
        deltas = &g_deltas;
    }
    for (Client *client : clients) {
        if (client != nullptr && client->voice_tokens < 60) client->voice_tokens += 3;
        _update_client(&simulation, client, deltas);
    }
    simulation.post_tick();
}

void GameInstance::add_client(Client *client, EntityID camera_id) {
    DEBUG_ONLY(assert(client->game != this);)
    if (client->game != nullptr)
        client->game->remove_client(client);
    client->game = this;
    clients.insert(client);
    if (camera_id == NULL_ENTITY) {
        EntityID team;
        if (gamemode == Gamemode::kTDM)
            team = team_manager.get_random_team();
        client->camera = alloc_camera(&simulation, team).id;
    } else
        client->camera = camera_id;
    Entity &camera = simulation.get_ent(client->camera);
    if (camera.client != nullptr)
        camera.client->disconnect(CloseReason::kRecovered, "Session Recovered");
    camera.client = client;
    BitMath::unset(camera.flags, EntityFlags::kZombie);
    BitMath::unset(camera.flags, EntityFlags::kIsDespawning);
    // a new camera (a new game mode) shows the developer state of the player; a camera that
    // comes back (a lost connection) has its own: the skin and what the dev tools did to it
    if (camera_id == NULL_ENTITY) {
        camera.set_dev(client->dev_skin);
        if (client->dev_used) BitMath::set(camera.flags, EntityFlags::kDevUsed);
    } else {
        client->dev_skin = camera.get_dev();
        client->dev_skin_chosen = client->dev_account;
        if (BitMath::at(camera.flags, EntityFlags::kDevUsed)) client->dev_used = 1;
    }
    client->sync_dev_state();
}

void GameInstance::remove_client(Client *client) {
    DEBUG_ONLY(assert(client->game == this);)
    // a player who goes is not in a squad any more (the squad ends with its last member)
    if (gamemode == Gamemode::kSandbox && simulation.ent_alive(client->camera))
        squad_leave(client);
    clients.erase(client);
    if (simulation.ent_exists(client->camera)) {
        Entity &camera = simulation.get_ent(client->camera);
        DEBUG_ONLY(simulation.request_delete(camera.id);)
        BitMath::set(camera.flags, EntityFlags::kZombie);
        camera.client = nullptr;
    }
    client->game = nullptr;
}

void GameInstance::save_progress(Client *client) {
    // saves belong to accounts; anonymous players cannot make them
    if (client->account_uuid.empty()) return;
    if (gamemode == Gamemode::kSandbox) return;
    Entity &camera = simulation.get_ent(client->camera);
    Entity &player = simulation.get_ent(camera.get_player());
    player.last_damaged_by = NULL_ENTITY;
    BitMath::set(player.flags, EntityFlags::kIsDespawning);
    simulation.request_delete(player.id);

    uint64_t restore_id = 0;
    while (restore_id == 0)
        restore_id = (static_cast<uint64_t>(std::rand()) << 32) | std::rand();
    std::array<PetalID::T, 2 * MAX_SLOT_COUNT> loadout = {};
    for (uint8_t i = 0; i < player.get_loadout_count() + MAX_SLOT_COUNT; ++i)
        loadout[i] = player.get_loadout_ids(i);
    struct PlayerProgress progress = { .restore_id = restore_id, .score = player.get_score(), .loadout = loadout };
    // to the master at once; this server keeps only the entity the player sees
    Master::save(client->account_uuid, progress);
    DEBUG_ONLY(assert(camera.progress_saves.size() < MAX_PROGRESS_SAVES);)
    camera.progress_saves.push_back(alloc_progress(&simulation, progress, camera).id);
}

void GameInstance::collect_backup(std::vector<BackupPlayer> &out) {
    // nothing that happens in the sandbox is kept
    if (gamemode == Gamemode::kSandbox) return;
    for (Client *client : clients) {
        // anonymous players have no account to give a save to; a player who is
        // not in the world has no loadout to lose (their save is already made)
        if (client->account_uuid.empty() || !client->alive()) continue;
        Entity &camera = simulation.get_ent(client->camera);
        Entity &player = simulation.get_ent(camera.get_player());
        BackupPlayer backup = { client->account_uuid, player.get_score(), {} };
        for (uint8_t i = 0; i < player.get_loadout_count() + MAX_SLOT_COUNT; ++i)
            backup.loadout[i] = player.get_loadout_ids(i);
        out.push_back(backup);
    }
}

void GameInstance::drop_progress(Client *client, uint64_t restore_id) {
    Entity &camera = simulation.get_ent(client->camera);
    for (auto it = camera.progress_saves.begin(); it != camera.progress_saves.end();) {
        Entity &ent = simulation.get_ent(*it);
        if (ent.get_restore_id() == restore_id) {
            simulation.request_delete(ent.id);
            it = camera.progress_saves.erase(it);
        } else
            ++it;
    }
}

uint32_t GameInstance::apply_progress(Client *client, struct PlayerProgress const &progress) {
    Entity &camera = simulation.get_ent(client->camera);
    camera.set_respawn_level(score_to_level(progress.score));
    for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
        PetalTracker::remove_petal(camera.get_inventory(i));
    for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i) {
        PetalID::T id = progress.loadout[i];
        if (PETAL_DATA[id].rarity == RarityID::kUnique && PetalTracker::get_count(id) > 0)
            id = PetalID::kNone;
        camera.set_inventory(i, id);
        PetalTracker::add_petal(id);
    }
    drop_progress(client, progress.restore_id);
    return progress.score;
}

std::vector<PlayerProgress> GameInstance::progress_of(Client *client) {
    std::vector<PlayerProgress> list;
    if (!simulation.ent_exists(client->camera)) return list;
    Entity &camera = simulation.get_ent(client->camera);
    for (EntityID id : camera.progress_saves) {
        if (!simulation.ent_exists(id)) continue;
        Entity &ent = simulation.get_ent(id);
        PlayerProgress progress = {};
        progress.restore_id = ent.get_restore_id();
        progress.score = ent.get_score();
        for (uint8_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
            progress.loadout[i] = ent.get_saved_loadout(i);
        list.push_back(progress);
    }
    return list;
}

void GameInstance::show_progress_saves(Client *client, std::vector<PlayerProgress> const &saves) {
    Entity &camera = simulation.get_ent(client->camera);
    DEBUG_ONLY(assert(camera.progress_saves.size() == 0);)
    if (client->account_uuid.empty()) return;
    for (PlayerProgress const &progress : saves) {
        if (camera.progress_saves.size() >= MAX_PROGRESS_SAVES) break;
        PlayerProgress copy = progress;
        camera.progress_saves.push_back(alloc_progress(&simulation, copy, camera).id);
    }
}


// puts the player's camera, flower and what belongs to the flower (petals, webs) in a team
// and color, and tells them how it went
void GameInstance::squad_set(Client *client, EntityID team, uint8_t color, std::string const &code, uint8_t result) {
    if (!simulation.ent_alive(client->camera)) return;
    Entity &camera = simulation.get_ent(client->camera);
    camera.set_team(team);
    camera.set_color(color);
    camera.set_squad_code(code);
    // (a counter in the high bits: the same answer twice in a row is still a change)
    camera.set_squad_result((uint8_t) ((((camera.get_squad_result() >> 3) + 1) << 3) | result));
    if (!simulation.ent_alive(camera.get_player())) return;
    Entity &player = simulation.get_ent(camera.get_player());
    player.set_team(team);
    player.set_color(color);
    simulation.for_each_entity([&](Simulation *, Entity &ent) {
        if (!ent.has_component(kRelations) || ent.pending_delete) return;
        if (!ent.has_component(kPetal) && !ent.has_component(kWeb)) return;
        if (ent.get_parent() != player.id) return;
        ent.set_team(team);
        ent.set_color(color);
    });
}

// a squad with nobody in it is over (its code is free again)
void GameInstance::squad_cleanup() {
    for (Squad &squad : squads) {
        if (squad.code.empty()) continue;
        bool has_member = false;
        for (Client *client : clients)
            if (simulation.ent_alive(client->camera) && simulation.get_ent(client->camera).get_team() == squad.team)
                has_member = true;
        if (!has_member) squad.code.clear();
    }
}

void GameInstance::squad_create(Client *client) {
    if (gamemode != Gamemode::kSandbox || !simulation.ent_alive(client->camera)) return;
    squad_cleanup();
    Squad *free_squad = nullptr;
    for (Squad &squad : squads) {
        if (squad.code.empty()) {
            free_squad = &squad;
            break;
        }
    }
    if (free_squad == nullptr) {
        // no change: the player stays where they are
        Entity &camera = simulation.get_ent(client->camera);
        squad_set(client, camera.get_team(), camera.get_color(), camera.get_squad_code(), SquadResult::kSquadsFull);
        return;
    }
    std::string code;
    bool unique = false;
    while (!unique) {
        code.clear();
        for (uint32_t i = 0; i < SQUAD_CODE_LENGTH; ++i)
            code.push_back((char) ('a' + (uint32_t) (frand() * 26) % 26));
        unique = true;
        for (Squad const &squad : squads)
            if (squad.code == code) unique = false;
    }
    free_squad->code = code;
    // (making a squad leaves the one the player is in: the join below changes their team)
    squad_set(client, free_squad->team, free_squad->color, code, SquadResult::kCreated);
}

void GameInstance::squad_join(Client *client, std::string const &typed) {
    if (gamemode != Gamemode::kSandbox || !simulation.ent_alive(client->camera)) return;
    std::string code;
    for (char c : typed)
        if (!std::isspace((unsigned char) c)) code.push_back((char) std::tolower((unsigned char) c));
    Entity &camera = simulation.get_ent(client->camera);
    for (Squad &squad : squads) {
        if (squad.code.empty() || squad.code != code) continue;
        squad_set(client, squad.team, squad.color, squad.code, SquadResult::kJoined);
        return;
    }
    // no change: the player stays where they are
    squad_set(client, camera.get_team(), camera.get_color(), camera.get_squad_code(), SquadResult::kNoSuchSquad);
}

void GameInstance::squad_leave(Client *client) {
    if (gamemode != Gamemode::kSandbox || !simulation.ent_alive(client->camera)) return;
    Entity &camera = simulation.get_ent(client->camera);
    squad_set(client, camera.id, ColorID::kYellow, "", SquadResult::kLeft);
    squad_cleanup();
}
