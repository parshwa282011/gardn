#include <Server/Process.hh>

#include <Server/EntityFunctions.hh>

#include <Shared/Simulation.hh>
#include <Shared/Entity.hh>
#include <Shared/Map.hh>
#include <Shared/StaticData.hh>

#include <cmath>
#include <iostream>

static bool _no_collision(Entity const &ent) {
    return ent.has_component(kPetal) && PETAL_DATA[ent.get_petal_id()].attributes.no_collision;
}

static bool _is_digger_boss(Entity const &ent) {
    return ent.has_component(kMob) && ent.get_boss() && ent.get_mob_id() == MobID::kDigger;
}

static bool _should_interact(Entity const &ent1, Entity const &ent2) {
    if (ent1.pending_delete || ent2.pending_delete) return false;
    if (_no_collision(ent1) || _no_collision(ent2)) return false;
    // a flower that just spawned goes through everything (but still picks up drops)
    if ((ent1.ghost_ticks > 0 && !ent2.has_component(kDrop)) ||
        (ent2.ghost_ticks > 0 && !ent1.has_component(kDrop))) return false;
    if (!(ent1.get_team() == ent2.get_team())) return true;
    if (BitMath::at((ent1.flags | ent2.flags), EntityFlags::kNoFriendlyCollision)) return false;
    if ((ent1.has_component(kMob) || ent1.has_component(kFlower)) &&
        (ent2.has_component(kMob) || ent2.has_component(kFlower))) return true;
    return false;
}

static void _auto_delete_drop(Simulation *sim, Entity &player, Entity &drop) {
    delete_petal(sim, player, drop.get_drop_id());
    drop.set_deleted_by(player.id);
    drop.set_x(player.get_x());
    drop.set_y(player.get_y());
    BitMath::unset(drop.flags, EntityFlags::kIsDespawning);
    sim->request_delete(drop.id);
    //peaceful transfer, no petal tracking needed
}

void pickup_drop(Simulation *sim, Entity &player, Entity &drop, bool touching) {
    if (!sim->ent_alive(player.get_parent())) return;
    if (drop.immunity_ticks > 0) return;

    for (uint32_t i = 0; i <  player.get_loadout_count() + MAX_SLOT_COUNT; ++i) {
        if (player.get_loadout_ids(i) != PetalID::kNone) continue;
        player.set_loadout_ids(i, drop.get_drop_id());
        drop.set_x(player.get_x());
        drop.set_y(player.get_y());
        BitMath::unset(drop.flags, EntityFlags::kIsDespawning);
        sim->request_delete(drop.id);
        //peaceful transfer, no petal tracking needed
        return;
    }

    if (!BitMath::at(player.settings, SettingFlags::kAutoDelete)) return;
    uint32_t power = Map::difficulty_at_level(score_to_level(player.get_score()));
    uint8_t rarity = PETAL_DATA[drop.get_drop_id()].rarity;
    // the petals picked in the petal gallery are deleted too (only with the loadout and
    // the inventory full, and the setting on, like the rest)
    PetalID::T drop_id = drop.get_drop_id();
    bool picked = drop_id > PetalID::kBasic && drop_id < PetalID::kNumPetals &&
        BitMath::at(player.auto_delete_mask[drop_id / 8], drop_id % 8);
    if (!(picked || rarity < power || (rarity == power && score_to_level(player.get_score()) == MAX_LEVEL)))
        return;
    if (rarity < RarityID::kLegendary) {
        _auto_delete_drop(sim, player, drop);
        return;
    }
    // a Legendary or better one only after the flower stayed on it (tick_auto_delete_hold);
    // of several under it, the one already waited on goes first
    if (!touching) return;
    if (!sim->ent_alive(player.auto_delete_touch) || drop.id == player.auto_delete_hold)
        player.auto_delete_touch = drop.id;
}

void tick_auto_delete_hold(Simulation *sim) {
    sim->for_each<kFlower>([](Simulation *sim, Entity &player) {
        EntityID const touched = player.auto_delete_touch;
        player.auto_delete_touch = NULL_ENTITY;
        if (!sim->ent_alive(touched)) {
            // off it: the next time it starts from the beginning
            player.auto_delete_hold = NULL_ENTITY;
            player.set_auto_delete_ticks(0);
            return;
        }
        Entity &drop = sim->get_ent(touched);
        if (!(touched == player.auto_delete_hold)) {
            player.auto_delete_hold = touched;
            player.set_auto_delete_ticks(0);
            player.set_auto_delete_petal(drop.get_drop_id());
        }
        player.set_auto_delete_ticks(player.get_auto_delete_ticks() + 1);
        if (player.get_auto_delete_ticks() < AUTO_DELETE_HOLD_SECONDS * TPS) return;
        _auto_delete_drop(sim, player, drop);
        player.auto_delete_hold = NULL_ENTITY;
        player.set_auto_delete_ticks(0);
    });
}

#define NO(component) (!ent1.has_component(component) && !ent2.has_component(component))
#define BOTH(component) (ent1.has_component(component) && ent2.has_component(component))
#define EITHER(component) (ent1.has_component(component) || ent2.has_component(component))

static void _deal_push(Entity &ent, Vector knockback, float mass_ratio, float scale) {
    if (fabsf(mass_ratio) < 0.01) return;
    knockback *= scale * mass_ratio;
    ent.collision_velocity += knockback;
}

static void _deal_knockback(Entity &ent, Vector knockback, float mass_ratio) {
    if (fabsf(mass_ratio) < 0.01) return;
    float scale = PLAYER_ACCELERATION * 2;
    knockback *= scale * mass_ratio;
    ent.collision_velocity += knockback;
    ent.velocity += knockback * 2;
}

static void _cancel_movement(Entity &ent, Vector dir, Vector add) {
    Vector push = dir;
    push.normalize();
    float dot = fclamp(push.x * add.x + push.y * add.y, PLAYER_ACCELERATION * 0.5, PLAYER_ACCELERATION * 25);
    ent.velocity += push * (PLAYER_ACCELERATION + dot * 2);
    ent.collision_velocity += push * (0.5 * PLAYER_ACCELERATION);
}

void on_collide(Simulation *sim, Entity &ent1, Entity &ent2) {
    //do a distance dependent check first (it's faster)
    float min_dist = ent1.get_radius() + ent2.get_radius();
    if (fabs(ent1.get_x() - ent2.get_x()) > min_dist || fabs(ent1.get_y() - ent2.get_y()) > min_dist) return;
    //check if collide (distance independent)
    if (!_should_interact(ent1, ent2)) return;
    //finer distance check
    Vector separation(ent1.get_x() - ent2.get_x(), ent1.get_y() - ent2.get_y());
    float dist = min_dist - separation.magnitude();
    if (dist < 0) return;
    if (NO(kDrop) && NO(kWeb) && NO(kChat)) {
        if (separation.x == 0 && separation.y == 0)
            separation.unit_normal(frand() * 2 * M_PI);
        else
            separation.normalize();
        float ratio = ent2.mass / (ent1.mass + ent2.mass);
        if (!(ent1.get_team() == ent2.get_team())) {
            if (ent1.has_component(kFlower) && !ent2.has_component(kPetal))
                _cancel_movement(ent1, separation, ent2.velocity - ent1.velocity);
            else
                _deal_knockback(ent1, separation, ratio);
            if (ent2.has_component(kFlower) && !ent1.has_component(kPetal))
                _cancel_movement(ent2, separation*-1, ent1.velocity - ent2.velocity);
            else
                _deal_knockback(ent2, separation*-1, 1 - ratio);
        } else {
            if (ent1.has_component(kFlower) && !ent1.has_component(kMob) && ent2.has_component(kMob))
                ratio = 0;
            if (ent2.has_component(kFlower) && !ent2.has_component(kMob) && ent1.has_component(kMob))
                ratio = 1;
        }
        _deal_push(ent1, separation, ratio, dist);
        _deal_push(ent2, separation*-1, 1 - ratio, dist);
    }

    // (the Digger boss is at war with everything it touches, whatever the team)
    if (BOTH(kHealth) && (!(ent1.get_team() == ent2.get_team()) || _is_digger_boss(ent1) || _is_digger_boss(ent2))) {
        if ((ent1.health > 0 || ent1.max_health == 0) && (ent2.health > 0 || ent2.max_health == 0)) {
            inflict_damage(sim, ent1.id, ent2.id, ent1.damage, DamageType::kContact);
            inflict_damage(sim, ent2.id, ent1.id, ent2.damage, DamageType::kContact);
            apply_stab(sim, ent1, ent2);
            apply_stab(sim, ent2, ent1);
            tank_shell_hit(sim, ent1);
            tank_shell_hit(sim, ent2);
        }
        if (ent1.health == 0 && ent1.max_health > 0) sim->request_delete(ent1.id);
        if (ent2.health == 0 && ent2.max_health > 0) sim->request_delete(ent2.id);
    }

    if (ent1.has_component(kDrop) && ent2.has_component(kFlower)) 
        pickup_drop(sim, ent2, ent1, true);
    if (ent2.has_component(kDrop) && ent1.has_component(kFlower))
        pickup_drop(sim, ent1, ent2, true);

    if (ent1.has_component(kWeb) && !ent2.has_component(kPetal) && !ent2.has_component(kDrop))
        ent2.speed_ratio = std::min(ent2.speed_ratio, 0.5f);
    if (ent2.has_component(kWeb) && !ent1.has_component(kPetal) && !ent1.has_component(kDrop))
        ent1.speed_ratio = std::min(ent1.speed_ratio, 0.5f);
}