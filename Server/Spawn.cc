#include <Server/Spawn.hh>

#include <Server/EntityFunctions.hh>
#include <Server/PetalTracker.hh>
#include <Server/Server.hh>

#include <Shared/Map.hh>
#include <Shared/Simulation.hh>
#include <Shared/StaticData.hh>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <ctime>

Entity &alloc_drop(Simulation *sim, PetalID::T drop_id) {
    DEBUG_ONLY(assert(drop_id < PetalID::kNumPetals);)
    PetalTracker::add_petal(drop_id);
    Entity &drop = sim->alloc_ent();
    drop.add_component(kPhysics);
    drop.set_radius(25);
    drop.set_angle(frand() * 0.2 - 0.1);
    drop.friction = 0.25;

    drop.add_component(kRelations);
    drop.set_team(NULL_ENTITY);

    drop.add_component(kDrop);
    drop.set_drop_id(drop_id);
    entity_set_despawn_tick(drop, 10 * (2 + PETAL_DATA[drop_id].rarity) * TPS);
    drop.immunity_ticks = TPS / 3;
    return drop;
}

// (the Boulder and the Mountain are not bosses, and the boss Rock was taken out)
bool mob_can_be_boss(MobID::T id) {
    return id < MobID::kNumMobs && id != MobID::kBoulder && id != MobID::kMountain && id != MobID::kRock;
}

bool mob_is_natural_boss(MobID::T id) {
    switch (id) {
        case MobID::kHornet: case MobID::kSpider:
            return true;
        default:
            return false;
    }
}

void announce_natural_boss(Simulation *sim, Entity &boss) {
    boss.boss_natural = 1;
    sim->arena_info.set_boss_alert_mob(boss.get_mob_id());
    sim->arena_info.set_boss_alert_count(sim->arena_info.boss_alert_count + 1);
}

float natural_boss_chance(Simulation *sim) {
    if (count_bosses(sim, true) >= MAX_NATURAL_BOSSES) return 0;
    uint64_t const since = sim->world_ticks - sim->last_boss_kill_tick;
    if (sim->boss_ever_killed && since < (uint64_t) BOSS_KILL_COOLDOWN_SECONDS * TPS) return 0;
    if (since >= (uint64_t) BOSS_BOOST_AFTER_SECONDS * TPS) return BOSS_BOOSTED_SPAWN_CHANCE;
    return BOSS_NATURAL_SPAWN_CHANCE;
}

uint32_t count_bosses(Simulation *sim, bool natural_only) {
    uint32_t n = 0;
    sim->for_each<kMob>([&](Simulation *, Entity &mob) {
        if (!mob.get_boss() || mob.pending_delete || mob.has_component(kSegmented)) return;
        if (natural_only && !mob.boss_natural) return;
        ++n;
    });
    return n;
}

// The boss tag: BOSS_HEALTH_MULTIPLIER times the health, BOSS_DAMAGE_MULTIPLIER times the damage
// and BOSS_SIZE_MULTIPLIER times the size (and mass and reach). Its special ability is in Process/Boss.cc.
static void make_boss(Entity &mob) {
    MobID::T id = mob.get_mob_id();
    mob.set_boss(1);
    mob.set_radius(mob.get_radius() * BOSS_SIZE_MULTIPLIER);
    mob.boss_base_radius = mob.get_radius();
    mob.mass *= BOSS_SIZE_MULTIPLIER;
    float health_multiplier = BOSS_DATA[id].health_multiplier;
    mob.health = mob.max_health = mob.max_health * health_multiplier;
    mob.boss_life_health = mob.max_health;
    mob.boss_reload_ticks = 0;
    mob.set_boss_reload(255);
    mob.damage *= BOSS_DAMAGE_MULTIPLIER;
    mob.detection_radius = mob.detection_radius * 1.5 + mob.get_radius();
    // the Fire Ant boss gives back 5% of every hit it takes
    if (id == MobID::kFireAnt) mob.damage_reflection += 0.05;
}

static Entity &__alloc_mob(
    Simulation *sim, MobID::T mob_id, float x, float y, 
    EntityID const team, std::function<void(Entity &)> on_spawn, bool boss = false
) {
    DEBUG_ONLY(assert(mob_id < MobID::kNumMobs);)
    struct MobData const &data = MOB_DATA[mob_id];
    float seed = frand();
    Entity &mob = sim->alloc_ent();

    mob.add_component(kPhysics);
    mob.set_radius(data.radius.get_single(seed));
    mob.set_angle(frand() * 2 * M_PI);
    mob.set_x(x);
    mob.set_y(y);
    mob.friction = DEFAULT_FRICTION;
    mob.mass = (1 + mob.get_radius() / BASE_FLOWER_RADIUS) * (data.attributes.stationary ? 10000 : 1);
    // the Mountain is so heavy that nothing moves it, not even the other stationary mobs it overlaps
    if (mob_id == MobID::kMountain) mob.mass *= 100000;
    if (data.attributes.hole)
        BitMath::set(mob.flags, EntityFlags::kNoFriendlyCollision);
        
    mob.add_component(kRelations);
    mob.set_team(team);

    mob.add_component(kMob);
    mob.set_mob_id(mob_id);

    mob.add_component(kHealth);
    mob.health = mob.max_health = data.health.get_single(seed);
    mob.damage = data.damage;
    mob.poison_damage = data.attributes.poison_damage;
    mob.armor = data.attributes.armor;
    mob.set_health_ratio(1);

    mob.detection_radius = data.attributes.aggro_radius;
    //mob.score_reward = data.xp;

    mob.add_component(kName);
    mob.set_name(data.name);

    mob.base_entity = mob.id;
    if (boss) make_boss(mob);
    if (mob_id == MobID::kDigger) {
        mob.add_component(kFlower);
        mob.set_angle(0);
        mob.set_color(ColorID::kGray);
    }
    if (on_spawn) 
        on_spawn(mob);
    // (after on_spawn, which sets the score)
    if (boss) mob.score_reward *= BOSS_SCORE_MULTIPLIER;
    return mob;
}

Entity &alloc_mob(
    Simulation *sim, MobID::T mob_id, float x, float y, 
    EntityID const team, std::function<void(Entity &)> on_spawn, bool boss
) {
    struct MobData const &data = MOB_DATA[mob_id];
    if (boss && !mob_can_be_boss(mob_id)) boss = false;
    if (data.attributes.segments <= 1) {
        Entity &ent = __alloc_mob(sim, mob_id, x, y, team, on_spawn, boss);
        if (mob_id == MobID::kAntHole) {
            std::vector<MobID::T> const spawns = { 
                MobID::kBabyAnt, MobID::kBabyAnt, MobID::kBabyAnt, 
                MobID::kWorkerAnt, MobID::kWorkerAnt, MobID::kSoldierAnt
            };
            for (MobID::T mob_id : spawns) {
                Vector rand = Vector::rand(ent.get_radius() * 2);
                // (a boss hole lets boss versions out, which drop like any boss)
                Entity &ant = __alloc_mob(sim, mob_id, x + rand.x, y + rand.y, team, on_spawn, boss);
                ant.set_parent(ent.id);
            }
        }
        return ent;
    }
    else {
        Entity &head = __alloc_mob(sim, mob_id, x, y, team, on_spawn, boss);
        //head.add_component(kSegmented);
        Entity *curr = &head;
        uint32_t count = data.attributes.segments;
        if (frand() < 0.001) count *= 5;
        for (uint32_t i = 1; i < count; ++i) {
            Entity &seg = __alloc_mob(sim, mob_id, x, y, team, on_spawn, boss);
            seg.add_component(kSegmented);
            seg.set_seg_head(curr->id);
            seg.set_angle(curr->get_angle() + frand() * 0.1 - 0.05);
            seg.set_x(curr->get_x() - (curr->get_radius() + seg.get_radius()) * cosf(seg.get_angle()));
            seg.set_y(curr->get_y() - (curr->get_radius() + seg.get_radius()) * sinf(seg.get_angle()));
            curr = &seg;
        }
        return head;
    }
}

Entity &summon_mob_near(Simulation *sim, Entity const &player, MobID::T mob_id, bool boss) {
    float const distance = 600;
    float const margin = 200;
    float const angle = frand() * 2 * M_PI;
    float x = player.get_x() + distance * cosf(angle);
    float y = player.get_y() + distance * sinf(angle);
    x = std::min(std::max(x, margin), arena_width_of(sim->arena_info.gamemode) - margin);
    y = std::min(std::max(y, margin), arena_height_of(sim->arena_info.gamemode) - margin);
    // a mob like the ones the zones spawn, without the zone bookkeeping
    return alloc_mob(sim, mob_id, x, y, NULL_ENTITY, [](Entity &mob){
        mob.immunity_ticks = TPS;
        BitMath::set(mob.flags, EntityFlags::kHasCulling);
        mob.score_reward = MOB_DATA[mob.get_mob_id()].xp;
    }, boss);
}

Entity &alloc_player(Simulation *sim, EntityID const team) {
    Entity &player = sim->alloc_ent();

    player.add_component(kPhysics);
    player.set_radius(BASE_FLOWER_RADIUS);
    player.friction = DEFAULT_FRICTION;
    player.mass = 1;

    player.add_component(kFlower);

    player.add_component(kRelations);
    player.set_team(team);

    player.add_component(kHealth);
    player.health = player.max_health = BASE_HEALTH;
    player.set_health_ratio(1);
    player.damage = BASE_BODY_DAMAGE;
    // nothing targets or hurts a new flower for its first 3 seconds
    player.immunity_ticks = 3 * TPS;

    player.add_component(kScore);

    player.add_component(kName);
    player.set_nametag_visible(1);

    player.base_entity = player.id;
    return player;
}

Entity &alloc_petal(Simulation *sim, PetalID::T petal_id, Entity const &parent) {
    DEBUG_ONLY(assert(petal_id < PetalID::kNumPetals);)
    struct PetalData const &petal_data = PETAL_DATA[petal_id];
    Entity &petal = sim->alloc_ent();
    petal.add_component(kPhysics);
    petal.set_x(parent.get_x());
    petal.set_y(parent.get_y());
    petal.set_radius(petal_data.radius);
    if (petal_data.attributes.rotation_style == PetalAttributes::kPassiveRot)
        petal.set_angle(frand() * 2 * M_PI);
    petal.mass = petal_data.attributes.mass;
    petal.friction = DEFAULT_FRICTION * 1.5;
    petal.add_component(kRelations);
    petal.set_parent(parent.id);
    petal.set_team(parent.get_team());
    petal.set_color(parent.get_color());
    petal.add_component(kPetal);
    petal.set_petal_id(petal_id);
    if (petal_data.attributes.split_projectile)
        petal.set_petal_flags(petal.get_petal_flags() | (1 << PetalFlags::kSplitProjectile));
    petal.add_component(kHealth);
    petal.health = petal.max_health = petal_data.health;
    petal.damage = petal_data.damage;
    petal.set_health_ratio(1);
    petal.poison_damage = petal_data.attributes.poison_damage;
    petal.armor = petal_data.attributes.armor;
    petal.slow_inflict = TPS * petal_data.attributes.slow_inflict_seconds;

    if (parent.id == NULL_ENTITY) petal.base_entity = petal.id;
    else petal.base_entity = parent.id;
    return petal;
}

Entity &alloc_web(Simulation *sim, float radius, Entity const &parent) {
    Entity &web = sim->alloc_ent();
    web.add_component(kPhysics);
    web.set_x(parent.get_x());
    web.set_y(parent.get_y());
    web.set_angle(frand() * 2 * M_PI);
    web.set_radius(radius);
    web.mass = 1.0;
    web.friction = 1.0;
    web.add_component(kRelations);
    web.set_team(parent.get_team());
    web.set_parent(parent.id);
    web.set_color(parent.get_color());
    web.add_component(kWeb);
    entity_set_despawn_tick(web, 10 * TPS);
    return web;
}

Entity &alloc_chat(Simulation *sim, std::string &text, Entity const &parent) {
    Entity &chat = sim->alloc_ent();
    chat.add_component(kPhysics);
    chat.set_radius(18 / 2 * text.size());
    chat.add_component(kRelations);
    chat.set_parent(parent.id);
    chat.set_color(parent.get_color());
    chat.add_component(kChat);
    chat.set_text(text);
    entity_set_despawn_tick(chat, 10 * TPS);
    return chat;
}

Entity &alloc_dot(Simulation *sim, Entity const &parent) {
    Entity &dot = sim->alloc_ent();
    dot.add_component(kPhysics);
    dot.add_component(kRelations);
    dot.set_parent(parent.id);
    dot.set_team(parent.get_team());
    dot.set_color(parent.get_color());
    dot.add_component(kDot);
    return dot;
}

Entity &alloc_tracker_dot(Simulation *sim, Entity const &camera, Entity const &mob) {
    Entity &dot = sim->alloc_ent();
    dot.add_component(kPhysics);
    dot.set_x(mob.get_x());
    dot.set_y(mob.get_y());
    dot.add_component(kRelations);
    dot.set_parent(camera.id);
    dot.add_component(kDot);
    // (0 is no mob: the dots of the players and of the leader have it)
    dot.set_tracked_mob((mob.get_mob_id() + 1) | (mob.get_boss() ? TRACKED_BOSS_BIT : 0));
    dot.tracked_target = mob.id;
    return dot;
}

Entity &alloc_progress(Simulation *sim, struct PlayerProgress &progress, Entity const &parent) {
    Entity &ent = sim->alloc_ent();
    ent.add_component(kRelations);
    ent.set_parent(parent.id);
    ent.add_component(kScore);
    ent.set_score(progress.score);
    ent.add_component(kProgress);
    ent.set_restore_id(progress.restore_id);
    for (uint8_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
        ent.set_saved_loadout(i, progress.loadout[i]);
    return ent;
}

Entity &alloc_camera(Simulation *sim, EntityID const team) {
    ++Server::player_count;
    Entity &ent = sim->alloc_ent();
    ent.add_component(kCamera);
    ent.set_recovery_id((static_cast<uint64_t>(std::time(0)) << 32) | std::rand());
    ent.add_component(kRelations);
    if (sim->arena_info.gamemode == Gamemode::kTDM) {
        ent.set_team(team);
        ent.set_color(sim->get_ent(team).get_color());
        ++sim->get_ent(team).player_count;
    } else {
        ent.set_team(ent.id);
        ent.set_color(ColorID::kYellow); 
    }
    
    ent.set_fov(BASE_FOV);
    ent.set_respawn_level(1);
    for (uint32_t i = 0; i < loadout_slots_at_level(ent.get_respawn_level()); ++i)
        ent.set_inventory(i, PetalID::kBasic);
    if (frand() < 0.001 && PetalTracker::get_count(PetalID::kUniqueBasic) == 0)
        ent.set_inventory(0, PetalID::kUniqueBasic);
    for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
        PetalTracker::add_petal(ent.get_inventory(i));
    return ent;
}

Entity &alloc_cpu_camera(Simulation *sim, EntityID const team) {
    Entity &ent = sim->alloc_ent();
    ent.add_component(kCamera);
    ent.add_component(kRelations);

    ent.set_fov(BASE_FOV);
    ent.set_respawn_level(frand() * 30);
    ent.set_team(team);
    ent.set_color(ColorID::kGray);
    
    //need to auto add to petaltracker
    std::vector<PetalID::T> const inventory = {
        PetalID::kRose, PetalID::kBasic, PetalID::kBasic, 
        PetalID::kRose, PetalID::kBasic, PetalID::kBasic,
        PetalID::kRose, PetalID::kBasic, PetalID::kBasic
    };

    for (uint32_t i = 0; i < loadout_slots_at_level(ent.get_respawn_level()); ++i)
        ent.set_inventory(i, inventory[i]);
    
    if (frand() < 0.001 && PetalTracker::get_count(PetalID::kUniqueBasic) == 0)
        ent.set_inventory(0, PetalID::kUniqueBasic);
    for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
        PetalTracker::add_petal(ent.get_inventory(i));
    return ent;
}

void player_spawn(Simulation *sim, Entity &camera, Entity &player) {
    camera.set_player(player.id);
    player.set_parent(camera.id);
    player.set_color(camera.get_color());
    if (sim->arena_info.gamemode == Gamemode::kTDM)
        alloc_dot(sim, player);
    uint32_t power = Map::difficulty_at_level(camera.get_respawn_level());
    ZoneDefinition const &zone = MAP_DATA[Map::get_suitable_difficulty_zone(power)];
    float spawn_x = lerp(zone.left, zone.right, frand());
    // everybody spawns at the bottom of the zone (a strip of SPAWN_BOTTOM_STRIP above the wall)
    float spawn_y = lerp(zone.bottom - SPAWN_BOTTOM_MARGIN - SPAWN_BOTTOM_STRIP, zone.bottom - SPAWN_BOTTOM_MARGIN, frand());
    if (sim->arena_info.gamemode == Gamemode::kSandbox) {
        // the normal area (the left half, no mobs), at the bottom, away from the walls
        spawn_x = lerp(300.0f, SANDBOX_PVP_LEFT - 300.0f, frand());
        spawn_y = lerp(SANDBOX_HEIGHT - SPAWN_BOTTOM_MARGIN - SPAWN_BOTTOM_STRIP, SANDBOX_HEIGHT - SPAWN_BOTTOM_MARGIN, frand());
    }
    // the invincibility of the dev menu stays on when the player respawns
    player.set_dev_invincible(camera.get_dev_invincible());
    camera.set_camera_x(spawn_x);
    camera.set_camera_y(spawn_y);
    player.set_x(spawn_x);
    player.set_y(spawn_y);
    player.set_score(level_to_score(camera.get_respawn_level()));
    player.set_loadout_count(loadout_slots_at_level(camera.get_respawn_level()));
    player.health = player.max_health = hp_at_level(camera.get_respawn_level());
    for (uint32_t i = 0; i < player.get_loadout_count(); ++i) {
        PetalID::T id = camera.get_inventory(i);
        LoadoutSlot &slot = player.loadout[i];
        player.set_loadout_ids(i, id);
        slot.update_id(sim, id);
        slot.force_reload();
    }

    for (uint32_t i = player.get_loadout_count(); i < player.get_loadout_count() + MAX_SLOT_COUNT; ++i)
        player.set_loadout_ids(i, camera.get_inventory(i));
    for (uint32_t i = 0; i < MAX_SPONGE_PERIOD; ++i)
        player.delayed_damage.push_back(0);

    //peaceful transfer, no petal tracking needed
    for (uint32_t i = 0; i < MAX_SLOT_COUNT * 2; ++i)
        camera.set_inventory(i, PetalID::kNone);
}