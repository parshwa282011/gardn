#include <Server/Client.hh>

#include <Server/EntityFunctions.hh>
#include <Server/Game.hh>
#include <Server/Master.hh>
#include <Server/PetalTracker.hh>
#include <Server/Server.hh>
#include <Server/Spawn.hh>

#include <Helpers/UTF8.hh>

#include <Shared/Binary.hh>
#include <Shared/Config.hh>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>
#include <ctime>
#include <cmath>

// the /summon chat command (below)
static void _summon_command(Client *, Simulation *, Entity &, std::string const &);

// the mobs in the world that did not come with a zone (the ones the PvP area spawns by itself
// do not count). Counted among all entities: commands come between ticks, many at a time
static uint32_t _summoned_mob_count(Simulation *simulation) {
    uint32_t mobs = 0;
    simulation->for_each_allocated([&](Simulation *, Entity &mob) {
        if (mob.has_component(kMob) && !mob.pending_delete && !BitMath::at(mob.flags, EntityFlags::kSpawnedFromZone)) ++mobs;
    });
    return mobs;
}

Client::Client() : game(nullptr) {
    static uint32_t next_serial = 0;
    serial = ++next_serial;
}

void Client::init(uint64_t recovery_id, uint8_t gamemode, std::vector<PlayerProgress> const &saves) {
    DEBUG_ONLY(assert(game == nullptr);)
    DEBUG_ONLY(recovery_id = 0;)
    EntityID camera_id = NULL_ENTITY;
    Server::games.for_each([&](GameInstance &game){
        game.simulation.for_each<kCamera>([&](Simulation *sim, Entity &ent){
            if (ent.get_recovery_id() == recovery_id) {
                assert(camera_id == NULL_ENTITY);
                camera_id = ent.id;
                gamemode = game.gamemode;
            }
        });
    });
    if (camera_id == NULL_ENTITY && Server::is_draining) {
        disconnect(CloseReason::kOutdated, "Outdated Version");
        return;
    }
    // TDM and the sandbox cannot both be on: the player starts in FFA instead
    uint8_t const wanted = gamemode;
    if (camera_id == NULL_ENTITY && !Server::games.can_open(gamemode, this))
        gamemode = Gamemode::kFFA;
    Server::games.open(gamemode).add_client(this, camera_id);
    if (gamemode != wanted) world_busy(wanted);
    if (camera_id == NULL_ENTITY)
        game->show_progress_saves(this, saves);
}

void Client::world_busy(uint8_t wanted) {
    Writer writer(Server::OUTGOING_PACKET);
    writer.write<uint8_t>(Clientbound::kWorldBusy);
    writer.write<uint8_t>(wanted);
    writer.write<uint8_t>(Server::games.extra_mode());
    send_packet(writer.packet, writer.at - writer.packet);
}

void Client::move(uint8_t mode) {
    if (game->mode() == mode) return;
    Entity &old_camera = game->simulation.get_ent(camera);
    bool entering_sandbox = mode == Gamemode::kSandbox;
    bool leaving_sandbox = game->mode() == Gamemode::kSandbox;
    // copied now: the world left behind may be taken down to make room
    auto const old_level = old_camera.get_respawn_level();
    std::array<PetalID::T, 2 * MAX_SLOT_COUNT> old_inventory;
    for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
        old_inventory[i] = old_camera.get_inventory(i);
    if (entering_sandbox) {
        sandbox_snapshot = true;
        sandbox_respawn_level = old_level;
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
            sandbox_inventory[i] = old_inventory[i];
    }
    // the saves are the entities of the old camera: they move with the player
    std::vector<PlayerProgress> saves = game->progress_of(this);
    game->simulation.request_delete(camera);
    game->remove_client(this);
    Server::games.open(mode).add_client(this, NULL_ENTITY);
    game->show_progress_saves(this, saves);
    Entity &new_camera = game->simulation.get_ent(camera);
    // out of the sandbox the player gets back what they went in with (a player who
    // joined in the sandbox has nothing to get back and starts as everyone does)
    if (!leaving_sandbox || sandbox_snapshot) {
        new_camera.set_respawn_level(leaving_sandbox ? sandbox_respawn_level : old_level);
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i) {
            PetalTracker::remove_petal(new_camera.get_inventory(i));
            new_camera.set_inventory(i, leaving_sandbox ? sandbox_inventory[i] : old_inventory[i]);
            PetalTracker::add_petal(new_camera.get_inventory(i));
        }
    }
    if (leaving_sandbox) sandbox_snapshot = false;
    in_view.clear();
    seen_arena = 0;
}

void Client::remove() {
    if (game == nullptr) return;
    game->remove_client(this);
}

void Client::disconnect(int reason, std::string const &message) {
    if (ws == nullptr) return;
    remove();
    ws->end(reason, message);
}

uint8_t Client::alive() {
    if (game == nullptr) return false;
    Simulation *simulation = &game->simulation;
    return simulation->ent_exists(camera) 
    && simulation->ent_exists(simulation->get_ent(camera).get_player());
}

void Client::on_message(WebSocket *ws, std::string_view message, uint64_t code) {
    if (ws == nullptr) return;
    uint8_t const *data = reinterpret_cast<uint8_t const *>(message.data());
    Reader reader(data);
    Validator validator(data, data + message.size());
    Client *client = ws->getUserData();
    if (client == nullptr) {
        ws->end(CloseReason::kServer, "Server Error");
        return;
    }
    if (client->verifying) return; // the master is checking the account
    if (!client->verified) {
        if (client->check_invalid(
            validator.validate_uint8() &&
            validator.validate_uint64()
        )) return;
        if (reader.read<uint8_t>() != Serverbound::kVerify) {
            client->disconnect();
            return;
        }
        if (reader.read<uint64_t>() != VERSION_HASH) {
            client->disconnect(CloseReason::kOutdated, "Outdated Version");
            return;
        }
        if (client->check_invalid(
            validator.validate_uint64() &&
            validator.validate_uint8()
        )) return;
        uint64_t recovery_id = reader.read<uint64_t>();
        uint8_t gamemode = reader.read<uint8_t>();
        if (client->check_invalid(gamemode < Gamemode::kNumGamemodes)) return;
        // who is playing: the uuid and PL-P from the rrolf login (localStorage
        // on the shared origin). Both empty = anonymous.
        if (client->check_invalid(validator.validate_string(MAX_UUID_LENGTH))) return;
        std::string uuid;
        reader.read<std::string>(uuid);
        if (client->check_invalid(validator.validate_string(MAX_PLP_LENGTH))) return;
        std::string pl_p;
        reader.read<std::string>(pl_p);
#ifdef WASM_SERVER
        if (!uuid.empty()) {
            client->verifying = 1;
            client->account_uuid = uuid;
            client->pending_recovery_id = recovery_id;
            client->pending_gamemode = gamemode;
            Master::request_account(ws->id(), uuid, pl_p);
            return;
        }
#endif
        client->verified = 1;
        client->init(recovery_id, gamemode);
        return;
    }
    if (client->game == nullptr) {
        client->disconnect(CloseReason::kServer, "Server Error");
        return;
    }
    if (client->check_invalid(validator.validate_uint8())) return;
    switch (reader.read<uint8_t>()) {
        case Serverbound::kVerify:
            client->disconnect();
            return;
        case Serverbound::kClientInput: {
            if (!client->alive()) break;
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            Entity &player = simulation->get_ent(camera.get_player());
            bool valid = validator.validate_float() &&
                validator.validate_float() &&
                validator.validate_uint8() &&
                validator.validate_uint8() &&
                validator.validate_uint8();
            for (uint32_t i = 0; i < AUTO_DELETE_MASK_BYTES + 2 * TRACKED_MOB_MASK_BYTES; ++i)
                valid = valid && validator.validate_uint8();
            if (client->check_invalid(valid)) return;
            float x = reader.read<float>();
            float y = reader.read<float>();
            if (x == 0 && y == 0) player.acceleration.set(0,0);
            else {
                if (std::abs(x) > 5e3 || std::abs(y) > 5e3) break;
                Vector accel(x,y);
                float m = accel.magnitude();
                if (m > 200) accel.set_magnitude(PLAYER_ACCELERATION);
                else accel.set_magnitude(m / 200 * PLAYER_ACCELERATION);
                player.acceleration = accel;
            }
            player.input = reader.read<uint8_t>();
            player.settings = reader.read<uint8_t>();
            player.zoom = reader.read<uint8_t>();
            for (uint32_t i = 0; i < AUTO_DELETE_MASK_BYTES; ++i)
                player.auto_delete_mask[i] = reader.read<uint8_t>();
            for (uint32_t i = 0; i < TRACKED_MOB_MASK_BYTES; ++i)
                player.tracked_mob_mask[i] = reader.read<uint8_t>();
            for (uint32_t i = 0; i < TRACKED_MOB_MASK_BYTES; ++i)
                player.tracked_boss_mask[i] = reader.read<uint8_t>();
            break;
        }
        case Serverbound::kClientSpawn: {
            if (client->alive() || client->restoring) break;
            //check string length
            std::string name, pwd;
            if (client->check_invalid(validator.validate_uint64())) return;
            if (client->check_invalid(validator.validate_string(MAX_NAME_LENGTH))) return;
            if (client->check_invalid(validator.validate_string(MAX_DEV_PWD_LENGTH))) return;
            if (client->check_invalid(validator.validate_uint8())) return;
            uint64_t restore_id = reader.read<uint64_t>();
            reader.read<std::string>(name);
            reader.read<std::string>(pwd);
            uint8_t const dev_wanted = reader.read<uint8_t>() != 0;
            if (client->check_invalid(UTF8Parser::is_valid_utf8(name))) return;
            for (char &c : pwd) c ^= pwd.capacity();
            // The dev password is an easter egg: it gives the dev skin and nothing else. A
            // developer account (accounts.is_dev) picks dev mode on the title screen, before
            // spawning (like Parteria): it comes with the spawn and stays until the flower dies.
            bool const pwd_ok = pwd == "ez hax"; // feel free to use
            bool const sandbox = client->game->gamemode == Gamemode::kSandbox;
            if (client->dev_account) {
                client->dev_skin_chosen = 1;
                client->set_dev_skin(dev_wanted);
                // dev mode in a real mode: nothing of this flower is kept. Without it a new
                // flower is a clean one, kept like anybody's
                if (dev_wanted && !sandbox) client->mark_dev_used();
                else if (!dev_wanted) client->clear_dev_used();
            } else
                client->dev_skin = pwd_ok;
            uint8_t const dev = client->dev_skin;
            // a save is never used up in the sandbox (nothing there is kept), nor by a flower in
            // dev mode (it would not be saved again)
            if (sandbox || client->dev_active()) restore_id = 0;
#ifdef WASM_SERVER
            if (restore_id != 0 && !client->account_uuid.empty()) {
                // the save is handed over by the master (and gone from there)
                if (client->restoring) break;
                client->restoring = 1;
                client->restoring_name = name;
                client->restoring_skin = dev;
                client->restoring_id = restore_id;
                Master::request_restore(ws->id(), client->account_uuid, restore_id);
                break;
            }
#endif
            client->spawn(name, dev, nullptr);
            break;
        }
        case Serverbound::kPetalDelete: {
            if (!client->alive()) break;
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            Entity &player = simulation->get_ent(camera.get_player());
            if (client->check_invalid(validator.validate_uint8())) return;
            uint8_t pos = reader.read<uint8_t>();
            if (pos >= MAX_SLOT_COUNT + player.get_loadout_count()) break;
            PetalID::T old_id = player.get_loadout_ids(pos);
            delete_petal(simulation, player, old_id);
            player.set_loadout_ids(pos, PetalID::kNone);
            break;
        }
        case Serverbound::kPetalSwap: {
            if (!client->alive()) break;
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            Entity &player = simulation->get_ent(camera.get_player());
            if (client->check_invalid(validator.validate_uint8() && validator.validate_uint8())) return;
            uint8_t pos1 = reader.read<uint8_t>();
            if (pos1 >= MAX_SLOT_COUNT + player.get_loadout_count()) break;
            uint8_t pos2 = reader.read<uint8_t>();
            if (pos2 >= MAX_SLOT_COUNT + player.get_loadout_count()) break;
            PetalID::T tmp = player.get_loadout_ids(pos1);
            player.set_loadout_ids(pos1, player.get_loadout_ids(pos2));
            player.set_loadout_ids(pos2, tmp);
            if (pos1 < player.get_loadout_count()) player.set_loadout_reloads(pos1, 0);
            if (pos2 < player.get_loadout_count()) player.set_loadout_reloads(pos2, 0);
            break;
        }
        case Serverbound::kChatSend: {
            if (!client->alive()) break;
            std::string text;
            if (client->check_invalid(validator.validate_string(MAX_CHAT_LENGTH))) return;
            reader.read<std::string>(text);
            if (client->check_invalid(UTF8Parser::is_valid_utf8(text))) return;
            if (text.size() == 0) break;
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            Entity &player = simulation->get_ent(camera.get_player());
            text = UTF8Parser::trunc_string(text, MAX_CHAT_LENGTH);
            // the chat command /summon [boss] <mob id or name>, for everybody: a boss summoned this way
            // is like a natural one (the announcement, the limit, the cooldown after its kill). Never
            // shown as a chat bubble.
            if (text.rfind("/summon", 0) == 0) {
                _summon_command(client, simulation, player, text);
                break;
            }
            if (player.chat_sent != NULL_ENTITY) break;
            player.chat_sent = alloc_chat(simulation, text, player).id;
            std::cout << "chat " << name_or_unnamed(player.get_name()) << ": " << text << '\n';
            break;
        }
        case Serverbound::kGamemodeSwitch: {
            if (client->check_invalid(validator.validate_uint8())) return;
            uint8_t gamemode = reader.read<uint8_t>();
            if (client->check_invalid(gamemode < Gamemode::kNumGamemodes)) return;
            // the way out of the sandbox works while playing (the X on the screen)
            bool leaving_sandbox = client->game->gamemode == Gamemode::kSandbox && gamemode != Gamemode::kSandbox;
            // only one of TDM and the sandbox is on at a time
            if (!Server::games.can_open(gamemode, client)) {
                client->world_busy(gamemode);
                break;
            }
            if (client->alive()) {
                if (!leaving_sandbox) break;
                // the flower just goes: no drops, no death
                Simulation *simulation = &client->game->simulation;
                Entity &player = simulation->get_ent(simulation->get_ent(client->camera).get_player());
                player.last_damaged_by = NULL_ENTITY;
                BitMath::set(player.flags, EntityFlags::kIsDespawning);
            }
            client->move(gamemode);
            break;
        }
        case Serverbound::kDevCommand: {
            if (!client->alive()) break;
            if (client->check_invalid(validator.validate_uint8())) return;
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            Entity &player = simulation->get_ent(camera.get_player());
            bool const sandbox = client->game->gamemode == Gamemode::kSandbox;
            // The playground tools (level, petals, mobs, squads...) are for everybody in the sandbox
            // (nothing in there is kept) and, in every game mode, for a developer account that has
            // the dev skin on. The skin switch, the drops and the restore are for developers only.
            bool const tools = sandbox || client->dev_active();
            uint8_t const command = reader.read<uint8_t>();
            switch (command) {
                case DevCommandID::kToggleSkin:
                    // dev mode is picked before spawning (kClientSpawn), never in the game
                    break;
                case DevCommandID::kSetDrops: {
                    if (!client->dev_active()) break;
                    if (client->check_invalid(validator.validate_uint8() && validator.validate_uint8() && validator.validate_uint8())) return;
                    uint8_t mode = reader.read<uint8_t>();
                    uint8_t petal_id = reader.read<uint8_t>();
                    uint8_t count = reader.read<uint8_t>();
                    if (client->check_invalid(mode <= DevDrop::kChosen && petal_id < PetalID::kNumPetals)) return;
                    if (petal_id == PetalID::kNone) petal_id = PetalID::kBasic;
                    client->dev_drop_mode = mode;
                    client->dev_drop_petal = petal_id;
                    client->dev_drop_count = std::min<uint32_t>(std::max<uint32_t>(count, 1), MAX_DEV_DROP_COUNT);
                    client->sync_dev_state();
                    break;
                }
                case DevCommandID::kListPlayers:
                    client->send_dev_players();
                    break;
                case DevCommandID::kSetTempDev: {
                    if (client->check_invalid(validator.validate_uint32() && validator.validate_uint8())) return;
                    uint32_t const target = reader.read<uint32_t>();
                    uint8_t const on = reader.read<uint8_t>();
                    // real developers only, and only for the players of their own arena: a temporary
                    // developer cannot give or take it, and a real developer cannot be changed
                    if (!client->dev_real()) break;
                    for (Client *other : client->game->client_list())
                        if (other->serial == target && other != client) {
                            other->set_temp_dev(on);
                            break;
                        }
                    break;
                }
                case DevCommandID::kRestore: {
                    // (it writes saves to the master: real developers only)
                    if (!client->dev_active() || !client->dev_real()) break;
                    if (client->check_invalid(validator.validate_string(MAX_UUID_LENGTH))) return;
                    std::string uuid, list;
                    reader.read<std::string>(uuid);
                    if (client->check_invalid(validator.validate_string(MAX_COMMAND_LENGTH))) return;
                    reader.read<std::string>(list);
                    if (client->check_invalid(validator.validate_uint8())) return;
                    uint8_t level = reader.read<uint8_t>();
                    // (what the Restore tab of the menu asks for: the account gets a save with that loadout)
                    bool uuid_ok = uuid.size() == 36;
                    for (char c : uuid) uuid_ok = uuid_ok && (c == '-' || isxdigit((unsigned char) c));
                    if (!uuid_ok) { client->dev_notice(DevResult::kBadUuid); break; }
                    for (char &c : list) if (c == ',') c = ' ';
                    std::istringstream ids(list);
                    struct PlayerProgress progress = {};
                    size_t count = 0;
                    long id;
                    bool list_ok = true;
                    while (ids >> id) {
                        if (id < 0 || id >= PetalID::kNumPetals || count >= 2 * MAX_SLOT_COUNT) { list_ok = false; break; }
                        progress.loadout[count++] = (PetalID::T) id;
                    }
                    if (!list_ok || !ids.eof()) { client->dev_notice(DevResult::kBadPetals); break; }
                    if (level < 1 || level > MAX_LEVEL) {
                        // the array is [slots][12 secondary]: the slots are what comes before the last 12
                        size_t used = count;
                        while (used > 0 && progress.loadout[used - 1] == PetalID::kNone) --used;
                        size_t slots = used > MAX_SLOT_COUNT ? used - MAX_SLOT_COUNT : 0;
                        slots = std::min<size_t>(std::max<size_t>(slots, 5), MAX_SLOT_COUNT);
                        level = 1;
                        while (level < MAX_LEVEL && loadout_slots_at_level(level) < slots) ++level;
                    }
                    progress.score = level_to_score(level);
                    while (progress.restore_id == 0)
                        progress.restore_id = (static_cast<uint64_t>(std::rand()) << 32) | std::rand();
                    Master::save(uuid, progress);
                    // the account of the sender sees it at once, anyone else when they log in
                    if (client->account_uuid == uuid)
                        camera.progress_saves.push_back(alloc_progress(simulation, progress, camera).id);
                    std::cout << "restore for " << uuid << " (level " << +level << ") by " << name_or_unnamed(player.get_name()) << '\n';
                    client->dev_notice(DevResult::kRestored);
                    break;
                }
                case DevCommandID::kSetLevel: {
                    if (!tools) break;
                    if (client->check_invalid(validator.validate_uint8())) return;
                    uint32_t level = std::min<uint32_t>(std::max<uint32_t>(reader.read<uint8_t>(), 1), MAX_LEVEL);
                    if (!sandbox) client->mark_dev_used();
                    player.set_score(level_to_score(level));
                    player.health = player.max_health; // max_health follows on the next tick
                    break;
                }
                case DevCommandID::kSetScore: {
                    if (!tools) break;
                    if (client->check_invalid(validator.validate_uint32())) return;
                    if (!sandbox) client->mark_dev_used();
                    player.set_score(std::min<uint32_t>(reader.read<uint32_t>(), level_to_score(MAX_LEVEL)));
                    break;
                }
                case DevCommandID::kGivePetal: {
                    if (!tools) break;
                    if (client->check_invalid(validator.validate_uint8())) return;
                    uint8_t petal_id = reader.read<uint8_t>();
                    if (client->check_invalid(petal_id < PetalID::kNumPetals)) return;
                    // there is only one of each unique petal in all the games
                    if (petal_id == PetalID::kNone || PETAL_DATA[petal_id].rarity == RarityID::kUnique) break;
                    if (!sandbox) client->mark_dev_used();
                    for (uint32_t i = 0; i < player.get_loadout_count() + MAX_SLOT_COUNT; ++i) {
                        if (player.get_loadout_ids(i) != PetalID::kNone) continue;
                        player.set_loadout_ids(i, petal_id);
                        PetalTracker::add_petal(petal_id);
                        break;
                    }
                    break;
                }
                case DevCommandID::kToggleInvincible: {
                    if (!tools) break;
                    if (!sandbox) client->mark_dev_used();
                    uint8_t on = !camera.get_dev_invincible();
                    camera.set_dev_invincible(on);
                    player.set_dev_invincible(on);
                    break;
                }
                case DevCommandID::kSpawnMob: {
                    if (!tools) break;
                    if (client->check_invalid(validator.validate_uint8() && validator.validate_uint8())) return;
                    uint8_t mob_id = reader.read<uint8_t>();
                    bool boss = reader.read<uint8_t>() != 0;
                    if (client->check_invalid(mob_id < MobID::kNumMobs)) return;
                    // the unique mobs drop unique petals: only a developer summons them
                    if (MOB_DATA[mob_id].rarity == RarityID::kUnique && !client->dev_active()) break;
                    if (!mob_can_be_boss(mob_id)) boss = false;
                    // the world has room for a limited number of entities
                    if (_summoned_mob_count(simulation) >= 300) { client->dev_notice(DevResult::kMobLimit); break; }
                    if (sandbox && boss && !client->game->player_boss_allowed(client)) { client->dev_notice(DevResult::kBossLimit); break; }
                    if (!sandbox) client->mark_dev_used();
                    Entity &mob = summon_mob_near(simulation, player, (MobID::T) mob_id, boss);
                    if (sandbox && mob.get_boss()) client->game->add_player_boss(client, mob.id);
                    std::cout << "summon " << (boss ? "boss " : "") << MOB_DATA[mob_id].name << " by " << name_or_unnamed(player.get_name()) << '\n';
                    break;
                }
                case DevCommandID::kReloadPetals: {
                    if (!tools) break;
                    // every petal that is not out is ready to come out right now
                    for (uint32_t i = 0; i < player.get_loadout_count(); ++i) {
                        LoadoutSlot &slot = player.loadout[i];
                        if (slot.get_petal_id() == PetalID::kNone) continue;
                        slot.already_spawned = 1;
                        for (uint32_t j = 0; j < slot.size(); ++j)
                            if (!simulation->ent_alive(slot.petals[j].ent_id))
                                slot.petals[j].reload = std::numeric_limits<game_tick_t>::max();
                    }
                    break;
                }
                case DevCommandID::kSquadCreate:
                    if (!tools) break;
                    client->game->squad_create(client);
                    break;
                case DevCommandID::kSquadJoin: {
                    if (!tools) break;
                    if (client->check_invalid(validator.validate_string(2 * SQUAD_CODE_LENGTH))) return;
                    std::string code;
                    reader.read<std::string>(code);
                    client->game->squad_join(client, code);
                    break;
                }
                case DevCommandID::kSquadLeave:
                    if (!tools) break;
                    client->game->squad_leave(client);
                    break;
                case DevCommandID::kClearMobs: {
                    if (!tools) break;
                    // they just go: no drops, no score (the diggers too, which are flowers as well)
                    simulation->for_each<kMob>([&](Simulation *sim, Entity &mob) {
                        if (mob.pending_delete) return;
                        BitMath::set(mob.flags, EntityFlags::kIsDespawning);
                        mob.despawn_tick = 0;
                        sim->request_delete(mob.id);
                    });
                    break;
                }
                default:
                    client->disconnect();
                    return;
            }
            break;
        }
        case Serverbound::kVoiceState: {
            if (!client->alive()) break;
            if (client->check_invalid(validator.validate_uint8())) return;
            uint8_t state = reader.read<uint8_t>();
            if (client->check_invalid(state <= VoiceState::kTalking)) return;
            Simulation *simulation = &client->game->simulation;
            Entity &player = simulation->get_ent(simulation->get_ent(client->camera).get_player());
            player.set_voice(state);
            break;
        }
        case Serverbound::kVoiceSignal: {
            // the server is only the post office of the WebRTC handshake: the voice itself goes
            // between the two players. Only to a player with the mic open who is close by.
            if (client->check_invalid(validator.validate_uint32() && validator.validate_string(MAX_VOICE_SIGNAL_LENGTH))) return;
            uint32_t target_code = reader.read<uint32_t>();
            std::string payload;
            reader.read<std::string>(payload);
            if (!client->alive() || client->voice_tokens == 0) break;
            --client->voice_tokens;
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            Entity &player = simulation->get_ent(camera.get_player());
            if (player.get_voice() == VoiceState::kOff) break;
            EntityID target_id(target_code & 0xffff, (target_code >> 16) & 0xff);
            if (target_id.id >= ENTITY_CAP || !simulation->ent_alive(target_id)) break;
            Entity &target = simulation->get_ent(target_id);
            if (!target.has_component(kFlower) || target.has_component(kMob) || target.id == player.id) break;
            if (target.get_voice() == VoiceState::kOff) break;
            float dx = target.get_x() - player.get_x(), dy = target.get_y() - player.get_y();
            if (dx * dx + dy * dy > VOICE_SIGNAL_RANGE * VOICE_SIGNAL_RANGE) break;
            if (!simulation->ent_alive(target.get_parent())) break;
            Entity &target_camera = simulation->get_ent(target.get_parent());
            if (target_camera.client == nullptr || !target_camera.client->verified) break;
            Writer writer(Server::OUTGOING_PACKET);
            writer.write<uint8_t>(Clientbound::kVoiceRelay);
            writer.write<uint32_t>((uint32_t) player.id.id | ((uint32_t) player.id.hash << 16));
            writer.write<std::string>(payload);
            target_camera.client->send_packet(writer.packet, writer.at - writer.packet);
            break;
        }
        case Serverbound::kProgressSave: {
            if (!client->alive()) break;
            if (client->account_uuid.empty()) break;
            if (client->game->gamemode == Gamemode::kSandbox) break; // nothing is saved there
            Simulation *simulation = &client->game->simulation;
            Entity &camera = simulation->get_ent(client->camera);
            if (!simulation->ent_alive(camera.get_player())) break;
            camera.set_saving_progress(!camera.get_saving_progress());
            break;
        }
    }
}

void Client::on_disconnect(WebSocket *ws, int code, std::string_view message) {
    std::printf("disconnect: [%d]\n", code);
    Client *client = ws->getUserData();
    if (client == nullptr) return;
    client->remove();
}

void Client::on_account(uint8_t status, std::vector<PlayerProgress> &saves, bool is_dev) {
    verifying = 0;
    if (status == 2) { disconnect(CloseReason::kExpired, "Session Expired"); return; }
    if (status == 3) { disconnect(CloseReason::kServer, "Server Error"); return; }
    if (status != 1) { disconnect(CloseReason::kUnauthorized, "Not Logged In"); return; }
    verified = 1;
    dev_account = is_dev;
    temp_dev = 0;
    // the list is only passed on: the camera gets one entity per save and this
    // server holds on to nothing else
    init(pending_recovery_id, pending_gamemode, saves);
}

void Client::on_restore(uint8_t status, PlayerProgress const *progress) {
    if (!restoring) return;
    restoring = 0;
    if (game == nullptr || alive()) {
        // nowhere to put it: give the save back to the master
        if (status == 1 && progress != nullptr) Master::save(account_uuid, *progress);
        return;
    }
    // gone from the master: the entity on the player's screen is stale
    if (status == 4) game->drop_progress(this, restoring_id);
    // could not ask the master: the save is still there, spawn without it
    spawn(restoring_name, restoring_skin, status == 1 ? progress : nullptr);
    restoring_name.clear();
}

void Client::set_dev_skin(uint8_t on) {
    dev_skin = on;
    if (game == nullptr || !game->simulation.ent_exists(camera)) return;
    Simulation *simulation = &game->simulation;
    Entity &cam = simulation->get_ent(camera);
    cam.set_dev(on);
    if (simulation->ent_alive(cam.get_player())) simulation->get_ent(cam.get_player()).set_dev(on);
    sync_dev_state();
    std::cout << "dev skin " << (on ? "on" : "off") << " for " << (account_uuid.empty() ? "?" : account_uuid) << '\n';
}

void Client::set_temp_dev(uint8_t on) {
    on = on ? 1 : 0;
    if (dev_real() || temp_dev == on) return;
    temp_dev = on;
    dev_account = on;
    // taken back: the skin goes with it
    if (!on) {
        dev_skin_chosen = 0;
        if (dev_skin) set_dev_skin(0);
    }
    sync_dev_state();
    std::cout << "temporary dev " << (on ? "given to " : "taken from ") << "#" << serial << '\n';
}

void Client::send_dev_players() {
    if (game == nullptr || !dev_real()) return;
    Simulation *simulation = &game->simulation;
    Writer writer(Server::OUTGOING_PACKET);
    writer.write<uint8_t>(Clientbound::kDevPlayers);
    uint16_t const count = (uint16_t) std::min<size_t>(game->client_list().size(), 60);
    writer.write<uint16_t>(count);
    uint16_t written = 0;
    for (Client *other : game->client_list()) {
        if (written++ >= count) break;
        std::string name = "(not playing)";
        if (simulation->ent_exists(other->camera)) {
            EntityID const player_id = simulation->get_ent(other->camera).get_player();
            if (simulation->ent_alive(player_id)) {
                name = simulation->get_ent(player_id).get_name();
                if (name.empty()) name = "Unnamed";
            }
        }
        writer.write<uint32_t>(other->serial);
        writer.write<std::string>(name.substr(0, 40));
        writer.write<uint8_t>((other == this ? 1 : 0) | (other->dev_real() ? 2 : 0) | (other->temp_dev ? 4 : 0));
    }
    send_packet(writer.packet, writer.at - writer.packet);
}

void Client::sync_dev_state() {
    if (game == nullptr || !game->simulation.ent_exists(camera)) return;
    Entity &cam = game->simulation.get_ent(camera);
    cam.set_dev_account(dev_account ? (temp_dev ? 2 : 1) : 0);
    // what only a developer with the skin on may have: nobody else's flower drops anything special
    bool const active = dev_active();
    cam.set_dev_drop_mode(active ? dev_drop_mode : DevDrop::kNormal);
    cam.set_dev_drop_petal((PetalID::T) dev_drop_petal);
    cam.set_dev_drop_count(dev_drop_count);
}

void Client::clear_dev_used() {
    dev_used = 0;
    if (game != nullptr && game->simulation.ent_exists(camera))
        BitMath::unset(game->simulation.get_ent(camera).flags, EntityFlags::kDevUsed);
}

void Client::mark_dev_used() {
    dev_used = 1;
    if (game != nullptr && game->simulation.ent_exists(camera))
        BitMath::set(game->simulation.get_ent(camera).flags, EntityFlags::kDevUsed);
}

static std::string _lower(std::string s) {
    for (char &c : s) c = (char) std::tolower((unsigned char) c);
    return s;
}

static void _summon_command(Client *client, Simulation *simulation, Entity &player, std::string const &text) {
    std::istringstream in(text.substr(7));
    std::vector<std::string> words;
    for (std::string w; in >> w;) words.push_back(_lower(w));
    bool boss = !words.empty() && words[0] == "boss";
    if (boss) words.erase(words.begin());
    if (words.empty()) { client->dev_notice(DevResult::kSummonUsage); return; }
    // a number is the mob id, anything else its name (spaces or not: "fire ant", "fireant")
    MobID::T mob_id = MobID::kNumMobs;
    std::string name;
    for (std::string const &w : words) name += w;
    if (std::all_of(name.begin(), name.end(), [](char c){ return std::isdigit((unsigned char) c); }) && name.size() <= 3) {
        uint32_t n = std::stoul(name);
        if (n < MobID::kNumMobs) mob_id = (MobID::T) n;
    } else {
        for (MobID::T id = 0; id < MobID::kNumMobs && mob_id == MobID::kNumMobs; ++id) {
            std::string mob_name = _lower(MOB_DATA[id].name);
            std::erase(mob_name, ' ');
            if (mob_name == name) mob_id = id;
        }
    }
    if (mob_id >= MobID::kNumMobs) { client->dev_notice(DevResult::kSummonUsage); return; }
    // the unique mobs drop unique petals: only a developer summons them
    if (MOB_DATA[mob_id].rarity == RarityID::kUnique && !client->dev_active()) { client->dev_notice(DevResult::kSummonDenied); return; }
    if (_summoned_mob_count(simulation) >= 300) { client->dev_notice(DevResult::kMobLimit); return; }
    if (boss && !mob_can_be_boss(mob_id)) boss = false;
    bool const sandbox_boss = boss && client->game->gamemode == Gamemode::kSandbox;
    if (sandbox_boss && !client->game->player_boss_allowed(client)) { client->dev_notice(DevResult::kBossLimit); return; }
    Entity &mob = summon_mob_near(simulation, player, mob_id, boss);
    if (sandbox_boss && mob.get_boss()) client->game->add_player_boss(client, mob.id);
    if (boss && mob.get_boss()) announce_natural_boss(simulation, mob);
    std::cout << "/summon " << (boss ? "boss " : "") << MOB_DATA[mob_id].name << " by " << name_or_unnamed(player.get_name()) << '\n';
}

void Client::dev_notice(uint8_t result) {
    if (game == nullptr || !game->simulation.ent_exists(camera)) return;
    Entity &cam = game->simulation.get_ent(camera);
    cam.set_dev_result((uint8_t) ((((cam.get_dev_result() >> 4) + 1) << 4) | (result & 15)));
}

void Client::spawn(std::string const &name, uint8_t dev, PlayerProgress const *progress) {
    Simulation *simulation = &game->simulation;
    Entity &camera = simulation->get_ent(this->camera);
    uint32_t score = progress != nullptr ? game->apply_progress(this, *progress) : 0;
    Entity &player = alloc_player(simulation, camera.get_team());
    player_spawn(simulation, camera, player);
    if (score != 0) player.set_score(score);
    player.set_name(name);
    camera.set_dev(dev);
    player.set_dev(dev);
    sync_dev_state();
    // In the normal modes a new flower (a restore is one too) gets 5 seconds to get
    // out of danger: no collisions, and nothing targets it or hurts it. The sandbox
    // does not need it.
    if (game->gamemode != Gamemode::kSandbox) {
        player.immunity_ticks = SPAWN_PROTECTION_SECONDS * TPS;
        player.ghost_ticks = SPAWN_PROTECTION_SECONDS * TPS;
        // the curse of the leader does not touch a new flower (Process/Curse.cc)
        player.curse_free_ticks = SPAWN_CURSE_FREE_SECONDS * TPS;
    }
    std::cout << "player_spawn" << (dev ? "_dev " : " ") << name_or_unnamed(name)
        << " <" << +game->gamemode << "," << +player.id.hash << "," << +player.id.id << ">\n";
}

bool Client::check_invalid(bool valid) {
    if (valid) return false;
    std::cout << "client sent an invalid packet\n";
    //optional
    disconnect();

    return true;
}