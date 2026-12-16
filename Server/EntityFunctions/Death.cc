#include <Server/EntityFunctions.hh>

#include <Server/Client.hh>
#include <Server/Master.hh>
#include <Server/PetalTracker.hh>
#include <Server/Server.hh>
#include <Server/Spawn.hh>

#include <Shared/Entity.hh>
#include <Shared/Map.hh>
#include <Shared/Simulation.hh>

#include <algorithm>
#include <iostream>

static void _alloc_drops(Simulation *sim, std::vector<PetalID::T> &success_drops, float x, float y) {
    #ifdef DEBUG
    for (PetalID::T id : success_drops)
        assert(id != PetalID::kNone && id < PetalID::kNumPetals);
    #endif
    size_t count = success_drops.size();
    for (size_t i = count; i > 0; --i) {
        PetalID::T drop_id = success_drops[i - 1];
        if (PETAL_DATA[drop_id].rarity == RarityID::kUnique && PetalTracker::get_count(drop_id) > 0) {
            success_drops[i - 1] = success_drops[count - 1];
            --count;
            success_drops.pop_back();
        }
    }
    DEBUG_ONLY(assert(success_drops.size() == count);)
    if (count > 1) {
        for (size_t i = 0; i < count; ++i) {
            Entity &drop = alloc_drop(sim, success_drops[i]);
            drop.set_x(x);
            drop.set_y(y);
            drop.velocity.unit_normal(i * 2 * M_PI / count).set_magnitude(25);
        }
    } else if (count == 1) {
        Entity &drop = alloc_drop(sim, success_drops[0]);
        drop.set_x(x);
        drop.set_y(y);
    }
}

// the promise of a boss' loot table (BossData::guaranteed_rarity): when the rolls gave nothing
// that good, one petal that is, picked by the chances of the table
static void _add_guaranteed_drop(MobID::T mob_id, std::vector<PetalID::T> &success_drops) {
    BossData const &data = BOSS_DATA[mob_id];
    if (data.guaranteed_rarity >= RarityID::kNumRarities) return;
    for (PetalID::T id : success_drops)
        if (PETAL_DATA[id].rarity >= data.guaranteed_rarity) return;
    // (never a unique one: there may be no more of it to give)
    auto weight = [&](uint32_t i) {
        uint8_t const rarity = PETAL_DATA[data.drops[i].id].rarity;
        if (rarity < data.guaranteed_rarity || rarity == RarityID::kUnique) return 0.0f;
        return boss_drop_chance(mob_id, i);
    };
    float total = 0;
    for (uint32_t i = 0; i < data.drops.size(); ++i) total += weight(i);
    if (total <= 0) return;
    float pick = frand() * total;
    PetalID::T chosen = PetalID::kNone;
    for (uint32_t i = 0; i < data.drops.size(); ++i) {
        float const w = weight(i);
        if (w <= 0) continue;
        chosen = data.drops[i].id;
        pick -= w;
        if (pick <= 0) break;
    }
    success_drops.push_back(chosen);
}

static void _add_score(Simulation *sim, EntityID const killer_id, Entity const &target) {
    if (!sim->ent_exists(killer_id)) return;
    Entity &killer = sim->get_ent(killer_id);
    if (killer.has_component(kScore))
        killer.set_score(killer.get_score() + target.score_reward);
}

// a kill of another player's flower by a logged in player, for the leaderboards
// (mobs do not count)
static void _add_kill(Simulation *sim, EntityID const killer_id, Entity const &target) {
    if (sim->arena_info.gamemode == Gamemode::kSandbox) return; // nothing counts there
    if (!sim->ent_exists(killer_id) || killer_id == target.id) return;
    Entity const &killer = sim->get_ent(killer_id);
    if (!killer.has_component(kFlower) || !sim->ent_exists(killer.get_parent())) return;
    Entity const &camera = sim->get_ent(killer.get_parent());
    if (camera.client == nullptr || camera.client->account_uuid.empty() || camera.client->dev_used) return;
    Master::add_kill(camera.client->account_uuid);
}

// a developer's flower with its drops turned off in the dev menu: its death gives nothing to anybody
// (no petals, no score for the killer, no kill for the leaderboards) and counts for nothing of its own
static bool dev_drops_off(Simulation *sim, Entity const &ent) {
    if (!ent.has_component(kFlower) || ent.has_component(kMob) || !sim->ent_alive(ent.get_parent())) return false;
    Entity const &owner = sim->get_ent(ent.get_parent());
    return owner.client != nullptr && owner.client->dev_active() && owner.client->dev_drop_mode == DevDrop::kNone;
}

void entity_on_death(Simulation *sim, Entity const &ent) {
    //don't do on_death for any despawned entity
    uint8_t natural_despawn = BitMath::at(ent.flags, EntityFlags::kIsDespawning) && ent.despawn_tick == 0;
    bool const no_transfer = dev_drops_off(sim, ent);
    if (ent.score_reward > 0 && !natural_despawn && !no_transfer) {
        _add_score(sim, ent.last_damaged_by, ent);
        if (ent.has_component(kFlower)) _add_kill(sim, ent.last_damaged_by, ent);
    }
    if (ent.has_component(kFlower) && sim->ent_alive(ent.get_parent())) {
        Entity &camera = sim->get_ent(ent.get_parent());
        // the score the flower dies with counts for the "Highest score" leaderboard, saved or not
        if (sim->arena_info.gamemode != Gamemode::kSandbox && camera.client != nullptr && !no_transfer &&
            !camera.client->account_uuid.empty() && !camera.client->dev_used && ent.get_score() > 0)
            Master::add_death_score(camera.client->account_uuid, ent.get_score());
        if (sim->ent_exists(ent.last_damaged_by)) {
            Entity const &killer = sim->get_ent(ent.last_damaged_by);
            if (killer.has_component(kName)) camera.set_killed_by(killer.get_name());
            else camera.set_killed_by("");
        } else if (ent.poison_ticks > 0) camera.set_killed_by("Poison");
        else camera.set_killed_by("");
    }
    if (ent.has_component(kMob)) {
        if (BitMath::at(ent.flags, EntityFlags::kSpawnedFromZone))
            Map::remove_mob(sim, ent.zone);
        // a natural boss killed: none come for a while (natural_boss_chance)
        if (ent.get_boss() && ent.boss_natural && !natural_despawn && !ent.has_component(kSegmented)) {
            sim->last_boss_kill_tick = sim->world_ticks;
            sim->boss_ever_killed = 1;
        }
        if (!natural_despawn && !(BitMath::at(ent.flags, EntityFlags::kNoDrops))) {
            MobID::T const mob_id = ent.get_mob_id();
            struct MobData const &mob_data = MOB_DATA[mob_id];
            std::vector<PetalID::T> success_drops = {};
            // the drop luck of the biome it dies in
            float drop_mult = Map::drop_multiplier(Map::drop_luck_at(sim, ent.get_x(), ent.get_y()));
            if (ent.get_boss()) {
                // a boss drops from its own loot table (BOSS_DATA). Its chances are per boss, so a
                // segmented one splits them over its segments
                BossData const &boss_data = BOSS_DATA[mob_id];
                float mult = drop_mult / std::max<uint32_t>(1, mob_data.attributes.segments);
                for (uint32_t i = 0; i < boss_data.drops.size(); ++i)
                    if (frand() < fclamp(boss_drop_chance(mob_id, i) * mult, 0, 1)) success_drops.push_back(boss_data.drops[i].id);
                _add_guaranteed_drop(mob_id, success_drops);
            } else if (mob_data.fixed_drops.size() > 0) {
                for (struct FixedDrop const &drop : mob_data.fixed_drops)
                    if (frand() < fclamp(drop.chance * drop_mult, 0, 1))
                        for (uint32_t k = 0; k < drop.count; ++k) success_drops.push_back(drop.id);
            } else {
                StaticArray<float, MAX_DROPS_PER_MOB> const &drop_chances = MOB_DROP_CHANCES[mob_id];
                for (uint32_t i = 0; i < mob_data.drops.size(); ++i)
                    if (frand() < fclamp(drop_chances[i] * drop_mult, 0, 1)) success_drops.push_back(mob_data.drops[i]);
            }
            _alloc_drops(sim, success_drops, ent.get_x(), ent.get_y());
        }
        // a hole always lets a Digger out when it is a boss, and then it is a boss digger (at war with everybody)
        // (not when it is only cleared away)
        if (MOB_DATA[ent.get_mob_id()].attributes.hole && !natural_despawn &&
            ((BitMath::at(ent.flags, EntityFlags::kSpawnedFromZone) && frand() < DIGGER_SPAWN_CHANCE) ||
             ent.get_boss())) { 
            EntityID team = NULL_ENTITY;
            uint8_t dev = 0;
            if (sim->ent_exists(ent.last_damaged_by)) {
                team = sim->get_ent(ent.last_damaged_by).get_team();
                dev = sim->get_ent(ent.last_damaged_by).get_dev();
            }
            if (ent.get_boss()) team = NULL_ENTITY;
            Entity &digger = alloc_mob(sim, MobID::kDigger, ent.get_x(), ent.get_y(), team, nullptr, ent.get_boss() != 0);
            digger.set_dev(dev);
            // (the boss digger of a broken boss hole comes out fighting)
            digger.boss_provoked = 1;
            digger.boss_aggro = ent.boss_aggro;
        }

    } else if (ent.has_component(kPetal)) {
        if (ent.get_petal_id() == PetalID::kWeb ||
            ent.get_petal_id() == PetalID::kTriweb ||
            ent.get_petal_id() == PetalID::kLargeWeb) {
            // (a cleared area leaves no webs behind)
            if (!BitMath::at(ent.flags, EntityFlags::kNoDrops))
                alloc_web(sim, PETAL_DATA[ent.get_petal_id()].attributes.radius, ent);
        }
        else if (PETAL_DATA[ent.get_petal_id()].attributes.period > 0) {
            Entity &parent = sim->get_ent(ent.get_parent());
            if (get_sponge_period(sim, parent) == 0) {
                float dmg = 0;
                for (uint32_t i = 0; i < MAX_SPONGE_PERIOD; ++i) {
                    dmg += parent.delayed_damage[i];
                    parent.delayed_damage[i] = 0;
                }
                inflict_damage(sim, parent.last_damaged_by, parent.id, dmg, DamageType::kSponge);
            }
        }
    } else if (ent.has_component(kFlower)) {
        std::vector<PetalID::T> potential = {};
        for (uint32_t i = 0; i < ent.get_loadout_count() + MAX_SLOT_COUNT; ++i) {
            DEBUG_ONLY(assert(ent.get_loadout_ids(i) < PetalID::kNumPetals));
            PetalTracker::remove_petal(ent.get_loadout_ids(i));
            if (ent.get_loadout_ids(i) != PetalID::kNone && ent.get_loadout_ids(i) != PetalID::kBasic && frand() < 0.95)
                potential.push_back(ent.get_loadout_ids(i));
        }
        for (uint32_t i = 0; i < ent.deleted_petals.size(); ++i) {
            DEBUG_ONLY(assert(ent.deleted_petals[i] < PetalID::kNumPetals));
            PetalTracker::remove_petal(ent.deleted_petals[i]);
            if (ent.deleted_petals[i] != PetalID::kNone && ent.deleted_petals[i] != PetalID::kBasic && frand() < 0.95)
                potential.push_back(ent.deleted_petals[i]);
        }
        //no need to deleted_petals.clear, the player dies
        std::sort(potential.begin(), potential.end(), [](PetalID::T a, PetalID::T b) {
            return PETAL_DATA[a].rarity < PETAL_DATA[b].rarity;
        });

        if (BitMath::at(ent.flags, EntityFlags::kIsDespawning))
            potential.clear();
        std::vector<PetalID::T> success_drops = {};
        uint32_t numDrops = potential.size();
        if (numDrops > 3)
            numDrops = 3;
        // A developer's menu can change what the flower drops: nothing (the petals stay with the
        // player) or a petal they picked. A flower that just goes (leaving the sandbox) drops nothing.
        uint8_t dev_drop = DevDrop::kNormal;
        PetalID::T dev_petal = PetalID::kNone;
        uint32_t dev_count = 0;
        if (sim->ent_alive(ent.get_parent())) {
            Entity const &owner = sim->get_ent(ent.get_parent());
            if (owner.client != nullptr && owner.client->dev_active() && !BitMath::at(ent.flags, EntityFlags::kIsDespawning)) {
                dev_drop = owner.client->dev_drop_mode;
                dev_petal = (PetalID::T) owner.client->dev_drop_petal;
                dev_count = owner.client->dev_drop_count;
            }
        }
        if (dev_drop != DevDrop::kNormal) {
            numDrops = 0;
            if (dev_drop == DevDrop::kChosen && dev_petal != PetalID::kNone && dev_petal < PetalID::kNumPetals)
                for (uint32_t i = 0; i < dev_count && i < MAX_DEV_DROP_COUNT; ++i) success_drops.push_back(dev_petal);
        }
        for (uint32_t i = 0; i < numDrops; ++i) {
            PetalID::T p_id = potential.back();
            if (PETAL_DATA[p_id].rarity >= RarityID::kRare && frand() < 0.05) p_id = PetalID::kPollen;
            success_drops.push_back(p_id);
            potential.pop_back();
        }
        _alloc_drops(sim, success_drops, ent.get_x(), ent.get_y());
        //if the camera is the one that disconnects
        //no need to re-add the petals to the petal tracker
        if (!sim->ent_alive(ent.get_parent()))
            return;
        Entity &camera = sim->get_ent(ent.get_parent());
        //reset all reloads and stuff
        uint32_t num_left = potential.size();
        //set respawn level
        uint32_t respawn_level = div_round_up(3 * score_to_level(ent.get_score()), 4);
        if (respawn_level > MAX_LEVEL) respawn_level = MAX_LEVEL;
        if (BitMath::at(ent.flags, EntityFlags::kIsDespawning))
            respawn_level = 1;
        camera.set_respawn_level(respawn_level);
        uint32_t max_possible = MAX_SLOT_COUNT + loadout_slots_at_level(respawn_level);
        num_left = std::min(num_left, max_possible);
        //fill petals
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
            camera.set_inventory(i, PetalID::kNone); //force reset
        for (uint32_t i = 0; i < num_left; ++i) {
            DEBUG_ONLY(assert(potential.back() < PetalID::kNumPetals));
            PetalTracker::add_petal(potential.back());
            camera.set_inventory(i, potential.back());
            potential.pop_back();
        }
        //only track up to max_possible
        for (uint32_t i = num_left; i < max_possible; ++i)
            camera.set_inventory(i, PetalID::kNone); //don't track kNone
        //fill with basics
        for (uint32_t i = num_left; i < loadout_slots_at_level(respawn_level); ++i) {
            PetalTracker::add_petal(PetalID::kBasic);
            camera.set_inventory(i, PetalID::kBasic);
        }
    } else if (ent.has_component(kDrop)) {
        if (BitMath::at(ent.flags, EntityFlags::kIsDespawning))
            PetalTracker::remove_petal(ent.get_drop_id());
    } else if (ent.has_component(kCamera)) {
        --Server::player_count;
        if (sim->arena_info.gamemode == Gamemode::kTDM)
            --sim->get_ent(ent.get_team()).player_count;
        if (sim->ent_exists(ent.get_player()))
            sim->request_delete(ent.get_player());
        for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
            PetalTracker::remove_petal(ent.get_inventory(i));
        for (EntityID id : ent.progress_saves)
            sim->request_delete(id);
    }
}