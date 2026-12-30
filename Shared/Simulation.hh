#pragma once

#include <Shared/Arena.hh>
#include <Shared/Entity.hh>

#ifdef SERVERSIDE
#include <Server/SpatialHash.hh>
#endif

#include <functional>
#include <string>

inline uint32_t const ENTITY_CAP = 8192;

class Simulation {
    std::array<uint8_t, div_round_up(ENTITY_CAP, 8)> entity_tracker;
    // every id below this one is taken (what alloc_ent does not have to look at again): the
    // lowest free id is this one or higher
    EntityID::id_type lowest_free = 1;
    std::array<EntityID::hash_type, ENTITY_CAP> hash_tracker;
    std::array<Entity, ENTITY_CAP> entities;
    StaticArray<EntityID::id_type, ENTITY_CAP> active_entities;
public:
    SERVER_ONLY(std::array<uint32_t, MAP_DATA.size()> zone_mob_counts;)
    // what the clovers of the players in each zone add up to (0 to MAX_ZONE_LUCK)
    SERVER_ONLY(std::array<float, MAP_DATA.size()> zone_drop_luck;)
    SERVER_ONLY(SpatialHash spatial_hash;)
    // the ticks since the world began, and when the last natural boss was killed (the clock of
    // the natural bosses: BOSS_KILL_COOLDOWN_SECONDS, BOSS_BOOST_AFTER_SECONDS in StaticDefinitions.hh)
    SERVER_ONLY(uint64_t world_ticks = 0;)
    SERVER_ONLY(uint64_t last_boss_kill_tick = 0;)
    SERVER_ONLY(uint8_t boss_ever_killed = 0;)
    Arena arena_info;
    Simulation();
    void reset();
    Entity &alloc_ent();
    void _delete_ent(EntityID const &); //DANGEROUS
    void force_alloc_ent(EntityID const &);
    void request_delete(EntityID const &);
    Entity &get_ent(EntityID const &);
    uint8_t ent_exists(EntityID const &) const;
    uint8_t ent_alive(EntityID const &) const;
    void tick();
    void on_tick();
    void post_tick();

    // every entity there is right now, the ones made since the start of the tick included
    void for_each_allocated(std::function<void (Simulation *, Entity &)>);
    //will only consider active entities from the start of the tick() call
    void for_each_entity(std::function<void (Simulation *, Entity &)>);
    template <uint8_t>
    void for_each(std::function<void (Simulation *, Entity &)>);
};