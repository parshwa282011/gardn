#pragma once

#include <Shared/StaticDefinitions.hh>

#include <cstdint>
#include <vector>

class Client;

typedef uint16_t game_tick_t;

#define PERCOMPONENT \
    COMPONENT(Physics) \
    COMPONENT(Camera) \
    COMPONENT(Relations) \
    COMPONENT(Flower) \
    COMPONENT(Petal) \
    COMPONENT(Health) \
    COMPONENT(Mob) \
    COMPONENT(Drop) \
    COMPONENT(Segmented) \
    COMPONENT(Web) \
    COMPONENT(Score) \
    COMPONENT(Name) \
    COMPONENT(Chat) \
    COMPONENT(Dot) \
    COMPONENT(Animation) \
    COMPONENT(Progress)

#define PERFIELD \
FIELDS_Physics \
FIELDS_Camera \
FIELDS_Relations \
FIELDS_Flower \
FIELDS_Petal \
FIELDS_Health \
FIELDS_Mob \
FIELDS_Drop \
FIELDS_Segmented \
FIELDS_Web \
FIELDS_Score \
FIELDS_Name \
FIELDS_Chat \
FIELDS_Dot \
FIELDS_Animation \
FIELDS_Progress

#define FIELDS_Physics \
SINGLE(Physics, x, Float) \
SINGLE(Physics, y, Float) \
SINGLE(Physics, radius, Float) \
SINGLE(Physics, angle, Float)

#define FIELDS_Camera \
SINGLE(Camera, player, EntityID) \
SINGLE(Camera, respawn_level, uint8_t) \
MULTIPLE(Camera, inventory, PetalID::T, 2 * MAX_SLOT_COUNT) \
SINGLE(Camera, killed_by, std::string) \
SINGLE(Camera, camera_x, Float) \
SINGLE(Camera, camera_y, Float) \
SINGLE(Camera, fov, Float) \
SINGLE(Camera, recovery_id, uint64_t) \
SINGLE(Camera, saving_progress, uint8_t) \
SINGLE(Camera, squad_code, std::string) \
SINGLE(Camera, squad_result, uint8_t) \
SINGLE(Camera, dev_account, uint8_t) \
SINGLE(Camera, dev_drop_mode, uint8_t) \
SINGLE(Camera, dev_drop_petal, PetalID::T) \
SINGLE(Camera, dev_drop_count, uint8_t) \
SINGLE(Camera, dev_result, uint8_t)

#define FIELDS_Relations \
SINGLE(Relations, team, EntityID) \
SINGLE(Relations, parent, EntityID) \
SINGLE(Relations, color, uint8_t) \
SINGLE(Relations, dev, uint8_t) \
SINGLE(Relations, dev_invincible, uint8_t)

#define FIELDS_Flower \
SINGLE(Flower, overlevel_timer, Float) \
SINGLE(Flower, saving_timer, Float) \
SINGLE(Flower, loadout_count, uint8_t) \
SINGLE(Flower, face_flags, uint8_t) \
SINGLE(Flower, sponge_stored, uint32_t) \
SINGLE(Flower, equip_flags, uint8_t) \
SINGLE(Flower, voice, uint8_t) \
SINGLE(Flower, stab_timer, uint8_t) \
SINGLE(Flower, stab_blast, uint8_t) \
SINGLE(Flower, leaderboard_pos, uint8_t) \
SINGLE(Flower, auto_delete_ticks, uint8_t) \
SINGLE(Flower, auto_delete_petal, PetalID::T) \
MULTIPLE(Flower, loadout_ids, PetalID::T, 2 * MAX_SLOT_COUNT) \
MULTIPLE(Flower, loadout_reloads, float, MAX_SLOT_COUNT)

#define FIELDS_Petal \
SINGLE(Petal, petal_id, PetalID::T) \
SINGLE(Petal, petal_flags, uint8_t)

#define FIELDS_Health \
SINGLE(Health, health_ratio, Float) \
SINGLE(Health, shield_ratio, Float) \
SINGLE(Health, damaged, StickyFlag) \
SINGLE(Health, revived, StickyFlag)

#define FIELDS_Mob \
SINGLE(Mob, mob_id, MobID::T) \
SINGLE(Mob, boss, uint8_t) \
SINGLE(Mob, boss_reload, uint8_t)

#define FIELDS_Drop \
SINGLE(Drop, drop_id, PetalID::T) \
SINGLE(Drop, deleted_by, EntityID)

#define FIELDS_Segmented \
SINGLE(Segmented, seg_head, EntityID) \
SINGLE(Segmented, seg_tail, EntityID)

#define FIELDS_Web

#define FIELDS_Score \
SINGLE(Score, score, uint32_t)

#define FIELDS_Name \
SINGLE(Name, name, std::string) \
SINGLE(Name, nametag_visible, uint8_t)

#define FIELDS_Chat \
SINGLE(Chat, text, std::string)

// the mob an observer's dot follows: its id + 1, with TRACKED_BOSS_BIT for a boss (0: no mob)
#define FIELDS_Dot \
SINGLE(Dot, tracked_mob, uint8_t)

#define FIELDS_Animation \
SINGLE(Animation, anim_type, uint8_t)

#define FIELDS_Progress \
SINGLE(Progress, restore_id, uint64_t) \
MULTIPLE(Progress, saved_loadout, PetalID::T, 2 * MAX_SLOT_COUNT)

#ifdef SERVERSIDE
#define PER_EXTRA_FIELD \
    SINGLE(velocity, Vector, .set(0,0)) \
    SINGLE(collision_velocity, Vector, .set(0,0)) \
    SINGLE(acceleration, Vector, .set(0,0)) \
    SINGLE(friction, float, =0) \
    SINGLE(mass, float, =1) \
    SINGLE(speed_ratio, float, =1) \
    \
    MULTIPLE(loadout, LoadoutSlot, MAX_SLOT_COUNT, .reset()) \
    SINGLE(heading_angle, float, =0) \
    SINGLE(player_count, uint32_t, =0) \
    SINGLE(flags, uint16_t, =0) \
    SINGLE(input, uint8_t, =0) \
    SINGLE(settings, uint8_t, =0) \
    SINGLE(zoom, uint8_t, =255) \
    SINGLE(auto_delete_mask, auto_delete_mask_t, ={}) \
    /* the drop auto-delete waits on (AUTO_DELETE_HOLD_SECONDS), and the one stood on this tick */ \
    SINGLE(auto_delete_hold, EntityID, =NULL_ENTITY) \
    SINGLE(auto_delete_touch, EntityID, =NULL_ENTITY) \
    SINGLE(tracked_mob_mask, tracked_mob_mask_t, ={}) \
    SINGLE(tracked_boss_mask, tracked_mob_mask_t, ={}) \
    SINGLE(tracked_target, EntityID, =NULL_ENTITY) \
    SINGLE(tracker_dots, std::vector<EntityID>, ={}) \
    \
    SINGLE(stab_ticks, game_tick_t, =0) \
    SINGLE(stab_blast_ticks, game_tick_t, =0) \
    SINGLE(stab_tnt_fired, uint32_t, =0) \
    SINGLE(stab_owner, EntityID, =NULL_ENTITY) \
    SINGLE(slow_ticks, game_tick_t, =0) \
    SINGLE(slow_inflict, game_tick_t, =0) \
    SINGLE(immunity_ticks, game_tick_t, =0) \
    SINGLE(ghost_ticks, game_tick_t, =0) \
    SINGLE(curse_free_ticks, game_tick_t, =0) \
    SINGLE(dandy_ticks, game_tick_t, =0) \
    SINGLE(honey_ticks, game_tick_t, =0) \
    SINGLE(poison_ticks, game_tick_t, =0) \
    SINGLE(despawn_tick, game_tick_t, =0) \
    SINGLE(secondary_reload, game_tick_t, =0) \
    SINGLE(ai_tick, game_tick_t, =0) \
    SINGLE(ai_shooting_tick, game_tick_t, =0) \
    SINGLE(boss_tick, game_tick_t, =0) \
    SINGLE(boss_charge_ticks, game_tick_t, =0) \
    SINGLE(boss_charge_angle, float, =0) \
    SINGLE(boss_reload_ticks, game_tick_t, =0) \
    SINGLE(boss_life_health, float, =0) \
    SINGLE(boss_base_radius, float, =0) \
    SINGLE(boss_provoked, uint8_t, =0) \
    /* the players that hit this boss: the only ones it goes after (empty: no one in particular) */ \
    SINGLE(boss_aggro, std::vector<EntityID>, ={}) \
    SINGLE(boss_natural, uint8_t, =0) \
    SINGLE(boss_history, BossHistory, ={}) \
    \
    SINGLE(poison_inflicted, float, =0) \
    SINGLE(poison_dealer, EntityID, =NULL_ENTITY) \
    SINGLE(poison_damage, PoisonDamage, ={}) \
    SINGLE(health, float, =0) \
    SINGLE(shield, float, =0) \
    SINGLE(max_health, float, =0) \
    SINGLE(damage, float, =0) \
    SINGLE(armor, float, =0) \
    SINGLE(poison_armor, float, =0) \
    SINGLE(damage_reflection, float, =0) \
    SINGLE(last_damaged_by, EntityID, =NULL_ENTITY) \
    SINGLE(score_reward, uint32_t, =0) \
    \
    SINGLE(base_entity, EntityID, =NULL_ENTITY) \
    SINGLE(target, EntityID, =NULL_ENTITY) \
    SINGLE(last_target_angle, float, =0) \
    SINGLE(detection_radius, float, =0) \
    SINGLE(ai_state, uint8_t, =0) \
    SINGLE(activated, uint8_t, =0) \
    SINGLE(pending_spawn_count, uint32_t, =0) \
    \
    SINGLE(zone, uint8_t, =0) \
    SINGLE(deletion_tick, uint8_t, =0) \
    SINGLE(deleted_petals, deleted_petals_t, ={}) \
    SINGLE(delayed_damage, delayed_damage_t, ={}) \
    SINGLE(client, Client *, =nullptr) \
    \
    SINGLE(chat_sent, EntityID, =NULL_ENTITY) \
    SINGLE(chat_pos, uint8_t, =0) \
    \
    SINGLE(minimap_dots, std::vector<EntityID>, ={}) \
    SINGLE(progress_saves, std::vector<EntityID>, ={})
#else
#define PER_EXTRA_FIELD \
    SINGLE(last_damaged_time, double, =0) \
    SINGLE(healthbar_lag, float, =0) \
    SINGLE(healthbar_opacity, float, =0) \
    SINGLE(deletion_animation, float, =0) \
    SINGLE(special_animation, float, =0) \
    SINGLE(eye_x, float, =2) \
    SINGLE(eye_y, float, =0) \
    SINGLE(mouth, float, =15) \
    SINGLE(animation, float, =0) \
    SINGLE(damage_flash, float, =0) \
    SINGLE(revival_burst, float, =0)
#endif

class EntityID {
public:
    typedef uint8_t hash_type;
    typedef uint16_t id_type;
    id_type id;
    hash_type hash;
    EntityID();
    EntityID(id_type, hash_type);
    static uint32_t make_hash(EntityID const);
    static bool equal_to(EntityID const, EntityID const);
    bool null() const;
};

bool operator<(EntityID const, EntityID const);
bool operator==(EntityID const, EntityID const);

inline const EntityID NULL_ENTITY;

#ifdef SERVER_ONLY
class Simulation;

// the last positions of the player a boss runs after (one per tick: 20 of them are a second):
// the beetles use them to guess where the player is going (Process/Boss.cc)
struct BossHistory {
    static constexpr uint32_t kLength = 20;
    float x[kLength];
    float y[kLength];
    uint8_t count;
    uint8_t head;
    EntityID of;
};

struct LoadoutPetal {
    EntityID ent_id;
    game_tick_t reload;
};

class LoadoutSlot {
    PetalID::T id;
public:
    uint8_t already_spawned;
    LoadoutPetal petals[MAX_PETALS_IN_CLUMP];    
    LoadoutSlot();
    void reset();
    void update_id(Simulation *, PetalID::T);
    void force_reload();
    PetalID::T get_petal_id() const;
    uint32_t size() const;
};
#endif