#include <Server/Process.hh>

#include <Shared/Simulation.hh>
#include <Shared/Entity.hh>
#include <Shared/StaticData.hh>
#include <algorithm>

void tick_entity_motion(Simulation *sim, Entity &ent) {
    if (ent.pending_delete) return;
    if (ent.slow_ticks > 0) {
        ent.speed_ratio = std::min(ent.speed_ratio, 0.5f);
        --ent.slow_ticks;
    }
    if (ent.honey_ticks > 0) {
        ent.speed_ratio = std::min(ent.speed_ratio, 0.8f);
        --ent.honey_ticks;
    }
    ent.velocity *= (1 - ent.friction);
    float speed = ent.speed_ratio;
    if (ent.has_component(kMob) && ent.get_boss()) speed *= BOSS_DATA[ent.get_mob_id()].speed_multiplier;
    ent.velocity += (ent.acceleration * speed);
    ent.set_x(ent.get_x() + ent.velocity.x + ent.collision_velocity.x);
    ent.set_y(ent.get_y() + ent.velocity.y + ent.collision_velocity.y);
    ent.collision_velocity *= 0.5;
    ent.velocity += ent.collision_velocity;
    if (!ent.has_component(kPetal) && !ent.has_component(kWeb) && !ent.has_component(kChat)) {
        ent.set_x(fclamp(ent.get_x(), ent.get_radius(), arena_width_of(sim->arena_info.gamemode) - ent.get_radius()));
        ent.set_y(fclamp(ent.get_y(), ent.get_radius(), arena_height_of(sim->arena_info.gamemode) - ent.get_radius()));
    }
    // the mobs that spawn by themselves in the sandbox stay in the PvP area (the ones
    // summoned from the dev menu go wherever they want)
    if (sim->arena_info.gamemode == Gamemode::kSandbox && ent.has_component(kMob) &&
        BitMath::at(ent.flags, EntityFlags::kSpawnedFromZone))
        ent.set_x(std::max<float>(ent.get_x(), SANDBOX_PVP_LEFT + ent.get_radius()));
    //ent.acceleration.set(0,0);
    ent.collision_velocity.set(0,0);
    ent.speed_ratio = 1;
}