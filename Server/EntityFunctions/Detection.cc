#include <Server/EntityFunctions.hh>

#include <Shared/Simulation.hh>
#include <Shared/Entity.hh>

void boss_add_aggro(Entity &boss, EntityID who) {
    boss.boss_provoked = 1;
    for (EntityID const id : boss.boss_aggro)
        if (id == who) return;
    // (a boss that is hit by this many players forgets the oldest one)
    if (boss.boss_aggro.size() >= 32) boss.boss_aggro.erase(boss.boss_aggro.begin());
    boss.boss_aggro.push_back(who);
}

bool boss_may_target(Entity const &boss, Entity const &candidate) {
    if (!boss.has_component(kMob) || !boss.get_boss()) return true;
    // (only the flowers of players are picked: the mobs are fair game, the Digger boss' war)
    if (!candidate.has_component(kFlower) || candidate.has_component(kMob)) return true;
    // (a boss that was woken without anyone to blame, like what comes out of a hole, goes for anyone)
    if (boss.boss_aggro.empty()) return true;
    for (EntityID const id : boss.boss_aggro)
        if (id == candidate.id) return true;
    return false;
}

EntityID find_nearest_enemy(Simulation *simulation, Entity const &entity, float radius) {
    if ((entity.id.id - entity.lifetime) % (TPS / 5) != 0) return NULL_ENTITY;
    if (entity.immunity_ticks > 0) return NULL_ENTITY;
    EntityID ret;
    float min_dist = radius;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (ent.get_team() == entity.get_team()) return;
        if (ent.immunity_ticks > 0) return;
        if (!ent.has_component(kMob) && !ent.has_component(kFlower)) return;
        if (!boss_may_target(entity, ent)) return;
        if (sim->ent_alive(entity.get_parent())) {
            Entity &parent = sim->get_ent(entity.get_parent());
            float dist = Vector(ent.get_x()-parent.get_x(),ent.get_y()-parent.get_y()).magnitude();
            if (dist > 1.2 * entity.detection_radius) return;
        }
        float dist = Vector(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y()).magnitude();
        if (dist < min_dist) { min_dist = dist; ret = ent.id; }
    });
    return ret;
}

EntityID find_nearest_anything(Simulation *simulation, Entity const &entity, float radius) {
    if ((entity.id.id - entity.lifetime) % (TPS / 5) != 0) return NULL_ENTITY;
    EntityID ret;
    float min_dist = radius;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id) || ent.id == entity.id) return;
        if (ent.immunity_ticks > 0) return;
        if (!ent.has_component(kMob) && !ent.has_component(kFlower)) return;
        if (!boss_may_target(entity, ent)) return;
        float dist = Vector(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y()).magnitude();
        if (dist < min_dist) { min_dist = dist; ret = ent.id; }
    });
    return ret;
}

EntityID find_nearest_enemy_within_angle(Simulation *simulation, Entity const &entity, float radius, float angle) {
    EntityID ret;
    float min_dist = radius;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (ent.get_team() == entity.get_team()) return;
        if (ent.immunity_ticks > 0) return;
        if (!ent.has_component(kMob) && !ent.has_component(kFlower)) return;
        Vector v(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y());
        float dist = v.magnitude();
        if (dist < min_dist && angle_within(entity.get_angle(), v.angle(), angle)) {
            min_dist = dist;
            ret = ent.id;
        }
    });
    return ret;
}

EntityID find_nearest_enemy_to_strike(Simulation *simulation, Entity const &entity,
Entity const &last, float radius, std::function<bool(Entity const &)> predicate) {
    EntityID ret;
    float min_dist = radius + last.get_radius();
    simulation->spatial_hash.query(last.get_x(), last.get_y(), radius + last.get_radius(), radius + last.get_radius(),
    [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (ent.get_team() == entity.get_team()) return;
        if (ent.immunity_ticks > 0) return;
        if (!ent.has_component(kMob) && !ent.has_component(kFlower)) return;
        if (ent.health == 0 && ent.max_health > 0) return;
        if (!predicate(ent)) return;
        float dist = Vector(ent.get_x()-last.get_x(),ent.get_y()-last.get_y()).magnitude() - ent.get_radius();
        if (dist < min_dist) { min_dist = dist; ret = ent.id; }
    });
    return ret;
}

std::vector<EntityID> find_enemies_to_radiate(Simulation *simulation, Entity const &entity, float radius) {
    std::vector<EntityID> ret;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (ent.get_team() == entity.get_team()) return;
        if (ent.immunity_ticks > 0) return;
        if (!ent.has_component(kMob) && !ent.has_component(kFlower)) return;
        float dist = Vector(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y()).magnitude() - ent.get_radius();
        if (dist < radius) ret.push_back(ent.id);
    });
    return ret;
}

EntityID find_teammate_to_heal(Simulation *simulation, Entity const &entity, float radius) {
    EntityID ret;
    float min_health_ratio = 1;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (ent.get_team() != entity.get_team()) return;
        if (ent.dandy_ticks > 0) return;
        if (!ent.has_component(kFlower)) return;
        if (BitMath::at(ent.flags, EntityFlags::kZombie)) return;
        float dist = Vector(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y()).magnitude();
        float health_ratio = ent.health / ent.max_health;
        if (dist < radius && health_ratio < min_health_ratio) {
            min_health_ratio = health_ratio;
            ret = ent.id;
        }
    });
    return ret;
}

EntityID find_teammate_to_shield(Simulation *simulation, Entity const &entity, float radius, float shield) {
    EntityID ret;
    float min_shield = 10000;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (ent.get_team() != entity.get_team()) return;
        if (!ent.has_component(kFlower)) return;
        if (BitMath::at(ent.flags, EntityFlags::kZombie)) return;
        float dist = Vector(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y()).magnitude();
        if (dist < radius && ent.shield < min_shield && ent.shield + shield <= ent.max_health) {
            min_shield = ent.shield;
            ret = ent.id;
        }
    });
    return ret;
}

EntityID find_nearest_magnet(Simulation *simulation, Entity const &entity, float radius) {
    EntityID ret;
    float min_dist = radius;
    simulation->spatial_hash.query(entity.get_x(), entity.get_y(), radius, radius, [&](Simulation *sim, Entity &ent){
        if (!sim->ent_alive(ent.id)) return;
        if (!ent.has_component(kPetal)) return;
        if (PETAL_DATA[ent.get_petal_id()].attributes.pickup_range == 0) return;
        DEBUG_ONLY(assert(PETAL_DATA[ent.get_petal_id()].attributes.pickup_range <= radius);)
        float dist = Vector(ent.get_x()-entity.get_x(),ent.get_y()-entity.get_y()).magnitude();
        if (dist < min_dist && dist < PETAL_DATA[ent.get_petal_id()].attributes.pickup_range) {
            min_dist = dist;
            ret = ent.id;
        }
    });
    return ret;
}
