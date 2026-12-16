#pragma once

#include <Shared/EntityDef.hh>

#include <functional>

class Simulation;
class Entity;
class EntityID;

void inflict_damage(Simulation *, EntityID const, EntityID const, float, uint8_t);
void inflict_lightning(Simulation *, Entity &, Entity &, float, uint32_t);
void inflict_heal(Simulation *, Entity &, float);
void inflict_sheild(Simulation *, Entity &, float);

void entity_on_death(Simulation *, Entity const &);

// A boss goes after the players that hit it and after nobody else: boss_add_aggro remembers a
// player that did, boss_may_target says whether a boss may pick `candidate` as its target
void boss_add_aggro(Entity &boss, EntityID who);
bool boss_may_target(Entity const &boss, Entity const &candidate);

EntityID find_nearest_enemy(Simulation *, Entity const &, float);
// the nearest mob or flower of any team, itself left out (the Digger boss does not care who it hits)
EntityID find_nearest_anything(Simulation *, Entity const &, float);
EntityID find_nearest_enemy_within_angle(Simulation *, Entity const &, float, float);
EntityID find_nearest_enemy_to_strike(Simulation *, Entity const &, Entity const &, float, std::function<bool(Entity const &)>);
std::vector<EntityID> find_enemies_to_radiate(Simulation *, Entity const &, float);
EntityID find_teammate_to_heal(Simulation *, Entity const &, float);
EntityID find_teammate_to_shield(Simulation *, Entity const &, float, float);
EntityID find_nearest_magnet(Simulation *, Entity const &, float);

void entity_set_despawn_tick(Entity &, game_tick_t);
void entity_clear_references(Simulation *, Entity &);

void delete_petal(Simulation *, Entity &, PetalID::T);
// touching: the flower is on the drop (not only pulling it with a magnet)
void pickup_drop(Simulation *, Entity &, Entity &, bool touching);
game_tick_t get_sponge_period(Simulation *, Entity &);
