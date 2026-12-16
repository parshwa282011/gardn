#include <Shared/StaticData.hh>

#include <cmath>

float const PETAL_DISABLE_DELAY = 45.0f; //seconds
float const PROGRESS_SAVE_DELAY = 90.0f;
float const PLAYER_ACCELERATION = 5.0f;
float const DEFAULT_FRICTION = 1.0f/3.0f;
float const LIGHTNING_STRIKE_RADIUS = 300.0f;
float const URANIUM_RADIATION_RADIUS = 1200.0f;
float const DIGGER_SPAWN_CHANCE = 0.1f;
float const TEAMMATE_HEAL_RADIUS = 200.0f;
float const MAX_PICKUP_RANGE = 300.0f;

float const BASE_FLOWER_RADIUS = 25.0f;
float const BASE_PETAL_ROTATION_SPEED = 2.5f;
float const BASE_FOV = 0.9f;
float const BASE_HEALTH = 100.0f;
float const BASE_BODY_DAMAGE = 25.0f;

std::array<struct PetalData, PetalID::kNumPetals> const PETAL_DATA = {{
    {
        .name = "None",
        .description = "How can you see this?",
        .health = 0.0, 
        .damage = 0.0,
        .radius = 0.0,
        .reload = 1.0,
        .count = 0,
        .rarity = RarityID::kCommon,
        .attributes = {}
    },
    {
        .name = "Basic",
        .description = "A nice petal, not too strong but not too weak",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kCommon,
        .attributes = {}
    },
    {
        .name = "Fast",
        .description = "Weaker than most petals, but reloads very quickly",
        .health = 5.0,
        .damage = 8.0,
        .radius = 7.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kCommon,
        .attributes = {}
    },
    {
        .name = "Heavy",
        .description = "Very resilient and deals more damage, but reloads very slowly",
        .health = 20.0,
        .damage = 20.0,
        .radius = 12.0,
        .reload = 4.5,
        .count = 1,
        .rarity = RarityID::kCommon,
        .attributes = {}
    },
    {
        .name = "Stinger",
        .description = "It really hurts, but it's really fragile",
        .health = 5.0,
        .damage = 35.0,
        .radius = 7.0,
        .reload = 3.5,
        .count = 1,
        .rarity = RarityID::kUnusual,
        .attributes = {}
    },
    {
        .name = "Leaf",
        .description = "Gathers energy from the sun to passively heal your flower",
        .health = 10.0,
        .damage = 8.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kUnusual,
        .attributes = {
            .constant_heal = 1,
            .icon_angle = -1
        }
    },
    {
        .name = "Twin",
        .description = "Why stop at one? Why not TWO?!",
        .health = 5.0,
        .damage = 8.0,
        .radius = 7.0,
        .reload = 1.0,
        .count = 2,
        .rarity = RarityID::kUnusual,
        .attributes = {}
    },
    {
        .name = "Rose",
        .description = "Its healing properties are amazing. Not so good at combat though",
        .health = 5.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 3.5,
        .count = 1,
        .rarity = RarityID::kUnusual,
        .attributes = { 
            .secondary_reload = 1.0,
            .burst_heal = 10,
            .defend_only = 1
        }
    },
    {
        .name = "Iris",
        .description = "Very poisonous, but takes a while to do its work",
        .health = 5.0,
        .damage = 5.0,
        .radius = 7.0,
        .reload = 5.0,
        .count = 1,
        .rarity = RarityID::kUnusual,
        .attributes = { 
            .poison_damage = {
                .damage = 10.0,
                .time = 6.0
            }
        }
    },
    {
        .name = "Missile",
        .description = "You can actually shoot this one",
        .health = 5.0,
        .damage = 25.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .secondary_reload = 0.5, 
            .defend_only = 1,
            .icon_angle = 1,
            .rotation_style = PetalAttributes::kFollowRot 
        }
    },
    {
        .name = "Dandelion",
        .description = "Its interesting properties prevent healing effects on affected units",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .icon_angle = 1,
            .rotation_style = PetalAttributes::kFollowRot 
        }
    },
    {
        .name = "Bubble",
        .description = "You can right click to pop it and propel your flower",
        .health = 1.0,
        .damage = 0.0,
        .radius = 12.0,
        .reload = 2.0,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .secondary_reload = 0.5,
            .defend_only = 1,
        }
    },
    {
        .name = "Faster",
        .description = "It's so light it makes your other petals spin faster",
        .health = 5.0,
        .damage = 7.0,
        .radius = 7.0,
        .reload = 0.5,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .extra_rotation_speed = 1.0
        }
    },
    {
        .name = "Rock",
        .description = "Even more durable, but slower to recharge",
        .health = 100.0,
        .damage = 10.0,
        .radius = 12.0,
        .reload = 7.5,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {}
    },
    {
        .name = "Cactus",
        .description = "Not very strong, but somehow increases your maximum health",
        .health = 15.0,
        .damage = 5.0, 
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .extra_health = 20
        }
    },
    {
        .name = "Web",
        .description = "It's really sticky",
        .health = 10.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 3.0,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .secondary_reload = 0.5,
            .radius = 100,
            .defend_only = 1,
        }
    },
    {
        .name = "Wing",
        .description = "It comes and goes",
        .health = 15.0,
        .damage = 15.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .icon_angle = 1,
        }
    },
    {
        .name = "Peas",
        .description = "4 in 1 deal",
        .health = 5.0,
        .damage = 8.0,
        .radius = 7.0,
        .reload = 1.0,
        .count = 4,
        .rarity = RarityID::kRare,
        .attributes = {
            .clump_radius = 8,
            .secondary_reload = 0.5,
            .defend_only = 1,
            .split_projectile = 1
        }
    },
    {
        .name = "Sand",
        .description = "It's coarse, rough, and gets everywhere",
        .health = 10.0,
        .damage = 4.0,
        .radius = 7.0,
        .reload = 1.5,
        .count = 4,
        .rarity = RarityID::kRare,
        .attributes = {
            .clump_radius = 10,
        }
    },
    {
        .name = "Pincer",
        .description = "Stuns and poisons targets for a short duration",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .slow_inflict_seconds = 2,
            .poison_damage = {
                .damage = 5.0,
                .time = 1.0
            },
            .icon_angle = 0.7
        }
    },
    {
        .name = "Rose",
        .description = "Its healing properties are amazing. Not so good at combat though",
        .health = 5.0,
        .damage = 5.0,
        .radius = 7.0,
        .reload = 3.5,
        .count = 3,
        .rarity = RarityID::kRare,
        .attributes = { 
            .clump_radius = 10,
            .secondary_reload = 1.0,
            .burst_heal = 3.5,
            .defend_only = 1
        }
    },
    {
        .name = "Triplet",
        .description = "How about THREE?!",
        .health = 5.0,
        .damage = 8.0,
        .radius = 7.0,
        .reload = 1.0,
        .count = 3,
        .rarity = RarityID::kEpic,
        .attributes = {}
    },
    {
        .name = "Egg",
        .description = "Something interesting might pop out of this",
        .health = 50.0,
        .damage = 1.0,
        .radius = 12.5,
        .reload = 1.0,
        .count = 2,
        .rarity = RarityID::kEpic,
        .attributes = { 
            .secondary_reload = 3.5,
            .defend_only = 1,
            .rotation_style = PetalAttributes::kNoRot,
            .spawns = MobID::kSoldierAnt
        }
    },
    {
        .name = "Iris",
        .description = "Deals its effects quicker than traditional irises",
        .health = 10.0,
        .damage = 5.0,
        .radius = 7.0,
        .reload = 5.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = { 
            .poison_damage = {
                .damage = 15.0,
                .time = 4.0
            }
        }
    },
    {
        .name = "Pollen",
        .description = "Asthmatics beware",
        .health = 7.0,
        .damage = 8.0,
        .radius = 7.0,
        .reload = 1.5,
        .count = 3,
        .rarity = RarityID::kEpic,
        .attributes = {
            .secondary_reload = 0.5,
            .defend_only = 1
        }
    },
    {
        .name = "Peas",
        .description = "4 in 1 deal, now with a secret ingredient: poison",
        .health = 5.0,
        .damage = 8.0,
        .radius = 7.0,
        .reload = 1.0,
        .count = 4,
        .rarity = RarityID::kEpic,
        .attributes = {
            .clump_radius = 8,
            .secondary_reload = 0.5,
            .poison_damage = {
                .damage = 3.0,
                .time = 1.0
            },
            .defend_only = 1,
            .split_projectile = 1,
        }
    },
    {
        .name = "Egg",
        .description = "Something interesting might pop out of this",
        .health = 50.0,
        .damage = 1.0,
        .radius = 15.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = { 
            .secondary_reload = 4.5,
            .defend_only = 1,
            .rotation_style = PetalAttributes::kNoRot,
            .spawns = MobID::kBeetle
        }
    },
    {
        .name = "Rose",
        .description = "Extremely powerful rose, almost unheard of",
        .health = 5.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 3.5,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = { 
            .secondary_reload = 1.0,
            .burst_heal = 22,
            .defend_only = 1
        }
    },
    {
        .name = "Stick",
        .description = "Harnesses the power of the wind",
        .health = 10.0,
        .damage = 1.0,
        .radius = 15.0,
        .reload = 3.0,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = { 
            .secondary_reload = 4.0,
            .defend_only = 1,
            .icon_angle = 1,
            .spawns = MobID::kSandstorm,
            .spawn_count = 2
        }
    },
    {
        .name = "Stinger",
        .description = "It really hurts, but it's really fragile",
        .health = 5.0,
        .damage = 35.0,
        .radius = 7.0,
        .reload = 4.5,
        .count = 3,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .clump_radius = 10
        }
    },
    {
        .name = "Web",
        .description = "It's really sticky",
        .health = 10.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 3.0,
        .count = 3,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .clump_radius = 10,
            .secondary_reload = 0.5,
            .radius = 100,
            .defend_only = 1,
        }
    },
    {
        .name = "Antennae",
        .description = "Allows your flower to sense foes from farther away",
        .health = 0.0,
        .damage = 0.0,
        .radius = 12.5,
        .reload = 0.0,
        .count = 0,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .vision_factor = 0.6,
            .equipment = EquipmentFlags::kAntennae 
        }
    },
    {
        .name = "Cactus",
        .description = "Not very strong, but somehow increases your maximum health",
        .health = 15.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 3,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .clump_radius = 10,
            .extra_health = 60,
        }
    },
    {
        .name = "Heaviest",
        .description = "This thing is so heavy that nothing gets in the way",
        .health = 200.0,
        .damage = 10.0,
        .radius = 12.0,
        .reload = 15.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {}
    },
    {
        .name = "Third Eye",
        .description = "Allows your flower to extend petals further out",
        .health = 0.0,
        .damage = 0.0,
        .radius = 20.0,
        .reload = 0.0,
        .count = 0,
        .rarity = RarityID::kMythic,
        .attributes = {
            .extra_range = 75,
            .equipment = EquipmentFlags::kThirdEye
        }
    },
    {
        .name = "Observer",
        .description = "The one who sees all. Mobs you select in the mob gallery show up as colored dots on the minimap",
        .health = 0.0,
        .damage = 0.0,
        .radius = 12.5,
        .reload = 0.0,
        .count = 0,
        .rarity = RarityID::kMythic,
        .attributes = {
            .vision_factor = 0.25,
            .equipment = EquipmentFlags::kObserver
        }
    },
    {
        .name = "Cactus",
        .description = "Turns your flower poisonous. Enemies will take poison damage on contact",
        .health = 15.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .extra_health = 20,
            .poison_damage = {
                .damage = 1.0,
                .time = 5.0
            }
        }
    },
    {
        .name = "Salt",
        .description = "Reflects some damage dealt to the flower. Does not stack with itself",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {
            .damage_reflection = 0.25
        }
    },
    {
        .name = "Basic",
        .description = "Something incredibly rare and useless",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kUnique,
        .attributes = {}
    },
    {
        .name = "Square",
        .description = "This shape... it looks familiar...",
        .health = 10.0,
        .damage = 10.0,
        .radius = 15.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kUnique,
        .attributes = {
            .icon_angle = M_PI / 4 + 1
        }
    },
    {
        .name = "Moon",
        .description = "Where did this come from?",
        .health = 1000.0,
        .damage = 1.0,
        .radius = 50.0,
        .reload = 10.0,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .secondary_reload = 0.5,
            .mass = 200
        }
    },
    {
        .name = "Lotus",
        .description = "Absorbs some poison damage taken by the flower",
        .health = 5.0,
        .damage = 5.0,
        .radius = 12.0,
        .reload = 2.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .poison_armor = 5,
            .icon_angle = 0.1
        }
    },
    {
        .name = "Cutter",
        .description = "Increases the flower's body damage",
        .health = 0.0,
        .damage = 0.0,
        .radius = 40.0,
        .reload = 0.0,
        .count = 0,
        .rarity = RarityID::kEpic,
        .attributes = { 
            .extra_body_damage = 15,
            .equipment = EquipmentFlags::kCutter
        }
    },
    {
        .name = "Yin Yang",
        .description = "Alters the flower's petal rotation in interesting ways",
        .health = 15.0,
        .damage = 15.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {}
    },
    {
        .name = "Yggdrasil",
        .description = "Rumored to be able to bring the fallen back to life",
        .health = 0.0,
        .damage = 1.0,
        .radius = 12.0,
        .reload = 100.0,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .defend_only = 1,
            .icon_angle = M_PI
        }
    },
    {
        .name = "Rice",
        .description = "Spawns instantly, but not very strong",
        .health = 2.0,
        .damage = 5.0,
        .radius = 13.0,
        .reload = 0.05,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .icon_angle = 0.7
        }
    },
    {
        .name = "Bone",
        .description = "Sturdy",
        .health = 15.0,
        .damage = 15.0,
        .radius = 12.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .armor = 10,
            .icon_angle = 1
        }
    },
    {
        .name = "Yucca",
        .description = "Heals the flower, but only while in the defensive position",
        .health = 10.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kUnusual,
        .attributes = {
            .constant_heal = 1.5,
            .icon_angle = -1
        }
    },
    {
        .name = "Corn", 
        .description = "Takes a long time to spawn, but has a lot of health",
        .health = 500.0,
        .damage = 2.5,
        .radius = 16.0,
        .reload = 10.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .icon_angle = 0.5
        }
    },
    {
        .name = "Missile",
        .description = "You can actually shoot this one",
        .health = 5.0,
        .damage = 25.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .secondary_reload = 0.5,
            .defend_only = 1,
            .icon_angle = 1,
            .rotation_style = PetalAttributes::kFollowRot
        }
    },
    {
        .name = "Missile",
        .description = "Locked on",
        .health = 5.0,
        .damage = 25.0,
        .radius = 11.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .secondary_reload = 0.5,
            .defend_only = 1,
            .icon_angle = 1,
            .rotation_style = PetalAttributes::kFollowRot
        }
    },
    {
        .name = "Egg",
        .description = "Something interesting might pop out of this",
        .health = 50.0,
        .damage = 1.0,
        .radius = 17.0,
        .reload = 1.0,
        .count = 2,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .secondary_reload = 7,
            .defend_only = 1,
            .rotation_style = PetalAttributes::kNoRot,
            .spawns = MobID::kHornet
        }
    },
    {
        .name = "Egg",
        .description = "Something massive might pop out of this",
        .health = 250.0,
        .damage = 1.0,
        .radius = 20.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .secondary_reload = 35,
            .defend_only = 1,
            .rotation_style = PetalAttributes::kNoRot,
            .spawns = MobID::kMassiveBeetle
        }
    },
    {
        .name = "Leaf",
        .description = "Allows your petals to recharge slower but do more damage",
        .health = 10.0,
        .damage = 8.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .extra_damage_factor = 1.2,
            .extra_reload_factor = 1.2,
            .icon_angle = -1
        }
    },
    {
        .name = "Lightning",
        .description = "Strikes several nearby enemies",
        .health = 0.0,
        .damage = 8.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .bounces = 5
        }
    },
    {
        .name = "Lightning",
        .description = "Strikes several nearby enemies",
        .health = 1.0,
        .damage = 8.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .secondary_reload = 0.25,
            .defend_only = 1,
            .bounces = 15
        }
    },
    {
        .name = "Uranium",
        .description = "Periodically releases radiation in a large radius. Deals 3x the damage to yourself",
        .health = 10.0,
        .damage = 4.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .secondary_reload = 1.0,
            .defend_only = 1
        }
    },
    {
        .name = "Stinger",
        .description = "It really hurts, but it's really fragile",
        .health = 5.0,
        .damage = 35.0,
        .radius = 7.0,
        .reload = 5.5,
        .count = 5,
        .rarity = RarityID::kMythic,
        .attributes = {
            .clump_radius = 10,
            .icon_angle = M_PI
        }
    },
    {
        .name = "Web",
        .description = "It's really sticky",
        .health = 10.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 3.0,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .secondary_reload = 0.5,
            .radius = 200,
            .defend_only = 1,
        }
    },
    {
        .name = "Soil",
        .description = "Increases health, but also increases flower size and decreases movement speed",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .extra_health = 100,
            .extra_radius = 10,
            .speed_factor = 0.9
        }
    },
    {
        .name = "Powder",
        .description = "RAQUETASO!",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .speed_factor = 1.1,
            .health_factor = 0.9
        }
    },
    {
        .name = "Shell",
        .description = "Adds a temporary shield to yourself or allies",
        .health = 25.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 3.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .secondary_reload = 1.0,
            .burst_shield = 22,
            .defend_only = 1
        }
    },
    {
        .name = "Sponge",
        .description = "Spreads damage taken by the flower over a period of time",
        .health = 100.0,
        .damage = 1.0,
        .radius = 12.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .period = 10.0,
            .defend_only = 1
        }
    },
    {
        .name = "Honey",
        .description = "This is so sticky it slows down whatever it hits",
        .health = 10.0,
        .damage = 10.0,
        .radius = 11.0,
        .reload = 1.7,
        .count = 1,
        .rarity = RarityID::kRare,
        .attributes = {}
    },
    {
        .name = "Magnet",
        .description = "Increases drop pickup range",
        .health = 15.0,
        .damage = 5.0,
        .radius = 10.0,
        .reload = 1.5,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .pickup_range = 300,
            .defend_only = 1,
            .icon_angle = -1
        }
    },
    {
        .name = "Butterfly",
        .description = "Heals and shields passively by stealing a little butterfly's power",
        .health = 10.0,
        .damage = 1.0,
        .radius = 10.0,
        .reload = 5,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .constant_heal = 2,
            .constant_sheild = 2,
            .defend_only = 1
        }
    },
    {
        .name = "Iris",
        .description = "Its poison lingers for a very long time",
        .health = 5.0,
        .damage = 5.0,
        .radius = 7.0,
        .reload = 5.0,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = { 
            .poison_damage = {
                .damage = 10.0,
                .time = 18.0
            }
        }
    },
    {
        .name = "Sponge",
        .description = "SOAK DAMAGE!",
        .health = 0.0,
        .damage = 0.0,
        .radius = 12.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .period = 15.0,
            .defend_only = 1,
            .no_collision = 1
        }
    },
    {
        .name = "Fastest",
        .description = "Idk how fat petal speeds up roatation speed, but it does",
        .health = 5.0,
        .damage = 14.0,
        .radius = 10.0,
        .reload = 0.5,
        .count = 1,
        .rarity = RarityID::kLegendary,
        .attributes = {
            .extra_rotation_speed = 2.0
        }
    },
    {
        .name = "Dandelion",
        .description = "Prevents healing and is shootable.",
        .health = 10.0,
        .damage = 10.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kEpic,
        .attributes = {
            .secondary_reload = 0.5,
            .defend_only = 1,
            .icon_angle = 1,
            .rotation_style = PetalAttributes::kFollowRot
        }
    },
    {
        .name = "Clover",
        .description = "Better drops!",
        .health = 10.0,
        .damage = 1.0,
        .radius = 10.0,
        .reload = 2.5,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .defend_only = 1,
            .drop_luck = 2
        }
    },
    {
        .name = "devStabOSC",
        .description = "NUKE",
        .health = 5.0,
        .damage = 25.0,
        .radius = 10.0,
        .reload = 1.0,
        .count = 1,
        .rarity = RarityID::kMythic,
        .attributes = {
            .secondary_reload = 0.5,
            .defend_only = 1,
            .icon_angle = 1,
            .rotation_style = PetalAttributes::kFollowRot
        }
    },
}};

std::array<struct MobData, MobID::kNumMobs> const MOB_DATA = {{
    {
        .name = "Baby Ant",
        .description = "Weak and defenseless, but big dreams.",
        .rarity = RarityID::kCommon,
        .health = {10.0},
        .damage = 10.0,
        .radius = {14.0},
        .xp = 1,
        .drops = {
            PetalID::kLight, PetalID::kLeaf, PetalID::kTwin, PetalID::kRice, PetalID::kTriplet
        }, 
        .attributes = {}
    },
    {
        .name = "Worker Ant",
        .description = "It's temperamental, probably from working all the time.",
        .rarity = RarityID::kCommon,
        .health = {25.0},
        .damage = 10.0,
        .radius = {19.0},
        .xp = 3,
        .drops = {
            PetalID::kLight, PetalID::kLeaf, PetalID::kTwin, PetalID::kCorn, PetalID::kBone
        }, 
        .attributes = {}
    },
    {
        .name = "Soldier Ant",
        .description = "It's got wings and it's ready to use them.",
        .rarity = RarityID::kUnusual,
        .health = {40.0},
        .damage = 10.0,
        .radius = {19.0},
        .xp = 5,
        .drops = {
            PetalID::kTwin, PetalID::kIris, PetalID::kWing, PetalID::kFaster, PetalID::kTriplet, PetalID::kClover
        }, 
        .attributes = {}
    },
    {
        .name = "Bee",
        .description = "It stings. Don't touch it.",
        .rarity = RarityID::kCommon,
        .health = {15.0},
        .damage = 50.0,
        .radius = {20.0},
        .xp = 4,
        .drops = {
            PetalID::kLight, PetalID::kStinger, PetalID::kTwin, PetalID::kWing, PetalID::kPinger, PetalID::kHoney
        },
        .attributes = {}
    },
    {
        .name = "Ladybug",
        .description = "Cute and harmless.",
        .rarity = RarityID::kCommon,
        .health = {25.0},
        .damage = 10.0,
        .radius = {30.0},
        .xp = 3,
        .drops = {
            PetalID::kLight, PetalID::kRose, PetalID::kTwin, PetalID::kBubble
        },
        .attributes = {}
    },
    {
        .name = "Beetle",
        .description = "It's hungry and flowers are its favorite meal.",
        .rarity = RarityID::kUnusual,
        .health = {40.0},
        .damage = 35.0,
        .radius = {35.0},
        .xp = 10,
        .drops = {
            PetalID::kIris, PetalID::kSalt, PetalID::kWing, PetalID::kTriplet, PetalID::kMassiveBeetleEgg
        },
        .attributes = {}
    },
    {
        .name = "Massive Ladybug",
        .description = "Much larger, but still cute.",
        .rarity = RarityID::kEpic,
        .health = {1000.0},
        .damage = 10.0,
        .radius = {90.0},
        .xp = 400,
        .drops = {
            PetalID::kRose, PetalID::kDahlia, PetalID::kBubble, PetalID::kAzalea, PetalID::kButterfly, PetalID::kObserver
        }, 
        .attributes = {}
    },
    {
        .name = "Massive Beetle",
        .description = "Someone overfed this one, you might be next.",
        .rarity = RarityID::kRare,
        .health = {600.0},
        .damage = 35.0,
        .radius = {75.0},
        .xp = 50,
        .drops = {
            PetalID::kIris, PetalID::kWing, PetalID::kBlueIris, PetalID::kTriplet, PetalID::kBeetleEgg, PetalID::kThirdEye
        }, 
        .attributes = { 
            .aggro_radius = 750
        }
    },
    {
        .name = "Ladybug",
        .description = "Cute and harmless... if left unprovoked.",
        .rarity = RarityID::kUnusual,
        .health = {35.0},
        .damage = 10.0,
        .radius = {30.0},
        .xp = 5,
        .drops = {
            PetalID::kDahlia, PetalID::kWing, PetalID::kYinYang, PetalID::kAzalea, PetalID::kTriplet
        },
        .attributes = {}
    },
    {
        .name = "Hornet",
        .description = "These aren't quite as nice as the little bees.",
        .rarity = RarityID::kUnusual,
        .health = {40.0},
        .damage = 40.0,
        .radius = {40.0},
        .xp = 12,
        .drops = {
            PetalID::kDandelion, PetalID::kMissile, PetalID::kWing, PetalID::kBubble, PetalID::kAntennae, PetalID::kHornetEgg
        },
        .attributes = {
            .aggro_radius = 600
        }
    },
    {
        .name = "Cactus",
        .description = "This one's prickly, don't touch it either.",
        .rarity = RarityID::kCommon,
        .health = {25.0, 50.0},
        .damage = 30.0,
        .radius = {30.0, 60.0},
        .xp = 2,
        .drops = {
            PetalID::kStinger, PetalID::kYucca, PetalID::kCactus, PetalID::kPoisonCactus, PetalID::kTricac
        },
        .attributes = {
            .stationary = 1
        }
    },
    {
        .name = "Rock",
        .description = "A rock. It doesn't do much.",
        .rarity = RarityID::kCommon,
        .health = {5.0, 15.0},
        .damage = 10.0,
        .radius = {10.0, 25.0},
        .xp = 1,
        .drops = {
            PetalID::kHeavy, PetalID::kLight, PetalID::kRock, PetalID::kShell
        },
        .attributes = {
            .stationary = 1
        }
    },
    {
        .name = "Boulder",
        .description = "A bigger rock. It also doesn't do much.",
        .rarity = RarityID::kUnusual,
        .health = {40.0, 60.0},
        .damage = 10.0,
        .radius = {50.0, 75.0},
        .xp = 10,
        .drops = {
            PetalID::kHeavy, PetalID::kRock, PetalID::kHeaviest, PetalID::kMoon, PetalID::kSponge
        }, 
        .attributes = {
            .stationary = 1
        }
    },
    {
        .name = "Centipede",
        .description = "It's just there doing its thing.",
        .rarity = RarityID::kUnusual,
        .health = {50.0},
        .damage = 10.0,
        .radius = {35.0},
        .xp = 2,
        .drops = {
            PetalID::kLight, PetalID::kTwin, PetalID::kLeaf, PetalID::kPeas, PetalID::kTriplet, PetalID::kGoldenLeaf
        },
        .attributes = {
            .segments = 10
        }
    },
    {
        .name = "Evil Centipede",
        .description = "This one loves flowers.",
        .rarity = RarityID::kRare,
        .health = {50.0},
        .damage = 10.0,
        .radius = {35.0},
        .xp = 3,
        .drops = {
            PetalID::kIris, PetalID::kPoisonPeas, PetalID::kBlueIris, PetalID::kTriplet, PetalID::kLightning
        },
        .attributes = { 
            .segments = 10, 
            .poison_damage = {
                .damage = 5.0,
                .time = 2.0
            }
        }
    },
    {
        .name = "Desert Centipede",
        .description = "It doesn't like it when you interrupt its run.",
        .rarity = RarityID::kRare,
        .health= {50.0},
        .damage = 10.0,
        .radius = {35.0},
        .xp = 4,
        .drops = {
            PetalID::kSand, PetalID::kFaster, PetalID::kSalt, PetalID::kStick, PetalID::kPowder
        },
        .attributes = {
            .segments = 6
        }
    },
    {
        .name = "Sandstorm",
        .description = "Quite unpredictable.",
        .rarity = RarityID::kUnusual,
        .health = {30.0, 45.0},
        .damage = 40.0,
        .radius = {32.0, 48.0},
        .xp = 5,
        .drops = {
            PetalID::kSand, PetalID::kFaster, PetalID::kStick, PetalID::kLargeWeb, PetalID::kFastest
        },
        .attributes = {}
    },
    {
        .name = "Scorpion",
        .description = "This one stings, now with poison.",
        .rarity = RarityID::kUnusual,
        .health = {35.0},
        .damage = 10.0,
        .radius = {35.0},
        .xp = 10,
        .drops = {
            PetalID::kIris, PetalID::kPincer, PetalID::kTriplet, PetalID::kLotus, PetalID::kGuidedMissile
        }, 
        .attributes = {
            .poison_damage = {
                .damage = 10.0,
                .time = 1.0
            }
        }
    },
    {
        .name = "Spider",
        .description = "Spooky.",
        .rarity = RarityID::kUnusual,
        .health = {35.0},
        .damage = 10.0,
        .radius = {15.0},
        .xp = 8,
        .drops = {
            PetalID::kStinger, PetalID::kWeb, PetalID::kFaster, PetalID::kTriweb, PetalID::kHomingMissile
        },
        .attributes = { 
            .poison_damage = {
                .damage = 5.0,
                .time = 3.0
            }
        }
    },
    {
        .name = "Ant Hole",
        .description = "Ants go in, and come out. Can't explain that.",
        .rarity = RarityID::kRare,
        .health = {500.0},
        .damage = 10.0,
        .radius = {45.0},
        .xp = 25,
        .drops = {
            PetalID::kIris, PetalID::kWing, PetalID::kAntEgg, PetalID::kTriplet, PetalID::kSoil
        },
        .attributes = {
            .stationary = 1,
            .hole = 1
        }
    },
    {
        .name = "Queen Ant",
        .description = "You must have done something really bad if she's chasing you.",
        .rarity = RarityID::kRare,
        .health = {350.0},
        .damage = 10.0,
        .radius = {40.0},
        .xp = 15,
        .drops = {
            PetalID::kTwin, PetalID::kIris, PetalID::kWing, PetalID::kAntEgg, PetalID::kTringer
        },
        .attributes = {
            .aggro_radius = 750
        }
    },
    {
        .name = "Ladybug",
        .description = "This one is shiny... I wonder what it could mean...",
        .rarity = RarityID::kEpic,
        .health = {25.0},
        .damage = 10.0,
        .radius = {30.0},
        .xp = 30,
        .drops = {
            PetalID::kDahlia, PetalID::kWing, PetalID::kBubble, PetalID::kYggdrasil
        },
        .attributes = {}
    },
    {
        .name = "Square",
        .description = "???",
        .rarity = RarityID::kUnique,
        .health = {20.0},
        .damage = 10.0,
        .radius = {40.0},
        .xp = 1,
        .drops = {
            PetalID::kSquare
        },
        .attributes = {
            .stationary = 1
        }
    },
    {
        .name = "Digger",
        .description = "Friend or foe? You'll never know...",
        .rarity = RarityID::kEpic,
        .health = {1000.0},
        .damage = 25.0,
        .radius = {40.0},
        .xp = 0,
        .drops = {
            PetalID::kCutter, PetalID::kUranium
        },
        .attributes = {}
    },
    {
        .name = "Fire Ant",
        .description = "This ant is on fireeeeeeeeeeeeee.",
        .rarity = RarityID::kUnusual,
        .health = {40.0},
        .damage = 20.0,
        .radius = {19.0},
        .xp = 4,
        .drops = {
            PetalID::kYucca, PetalID::kWing, PetalID::kLotus, PetalID::kBone
        }, 
        .attributes = {}
    },
    {
        .name = "Ant Burrow",
        .description = "What could be in here?",
        .rarity = RarityID::kRare,
        .health = {0.0},
        .damage = 20.0,
        .radius = {25.0},
        .xp = 20,
        .drops = {
            PetalID::kSalt, PetalID::kAntEgg, PetalID::kOldLightning, PetalID::kMagnet
        },
        .attributes = {
            .stationary = 1,
            .hole = 1
        }
    },
    {
        .name = "Mountain",
        .description = "A boulder, but 5 times bigger. It also doesn't do much.",
        .rarity = RarityID::kEpic,
        .health = {2000.0, 3000.0},
        .damage = 10.0,
        .radius = {400.0, 500.0},
        .xp = 1000,
        .drops = {},
        // always 3 Rocks and a Heaviest, and now and then a Sponge or a Mythic Sponge
        .fixed_drops = {
            { PetalID::kRock, 1, 3 }, { PetalID::kHeaviest, 1, 1 },
            { PetalID::kSponge, 0.10 }, { PetalID::kMythicSponge, 0.03 }
        },
        .attributes = {
            .stationary = 1
        }
    },
    {
        .name = "Bumblebee",
        .description = "Very fast and armored. Leave it alone and it leaves you alone.",
        .rarity = RarityID::kRare,
        .health = {50.0},
        .damage = 3.0,
        .radius = {28.0},
        .xp = 15,
        .drops = {},
        .attributes = {
            .armor = 10
        }
    },
    {
        .name = "Tank",
        .description = "It hunts like a hornet and never misses a shot. The shells explode.",
        .rarity = RarityID::kLegendary,
        .health = {1000.0},
        .damage = 50.0,
        .radius = {42.0},
        .xp = 100,
        .drops = {},
        .attributes = {
            .aggro_radius = 900,
            .armor = 20
        }
    },
}};

std::array<StaticArray<float, MAX_DROPS_PER_MOB>, MobID::kNumMobs> const MOB_DROP_CHANCES = [](){
    std::array<StaticArray<float, MAX_DROPS_PER_MOB>, MobID::kNumMobs> ret;
    double const RARITY_MULT[RarityID::kNumRarities] = {5000,1500,250,10,1,0.25,1};
    double MOB_SPAWN_RATES[MobID::kNumMobs] = {0};
    double PETAL_AGGREGATE_DROPS[PetalID::kNumPetals] = {0};
    for (struct ZoneDefinition const &zone : MAP_DATA) {
        double total = 0;
        for (SpawnChance const &s : zone.spawns) total += s.chance;
        for (SpawnChance const &s : zone.spawns) {
            double base_chance = (s.chance * zone.drop_multiplier / total);
            MOB_SPAWN_RATES[s.id] += base_chance;
            if (s.id == MobID::kAntHole) {
                MOB_SPAWN_RATES[MobID::kDigger] += DIGGER_SPAWN_CHANCE * base_chance;
                for (auto const &spawn_wave : ANTHOLE_SPAWNS)
                    for (MobID::T spawn : spawn_wave)
                        MOB_SPAWN_RATES[spawn] += base_chance;
            }
            if (s.id == MobID::kAntBurrow) {
                MOB_SPAWN_RATES[MobID::kDigger] += DIGGER_SPAWN_CHANCE * base_chance;
                MOB_SPAWN_RATES[MobID::kFireAnt] += FIRE_ANT_COUNT * base_chance;
            }
        }
    }

    for (MobID::T id = 0; id < MobID::kNumMobs; ++id)
        for (PetalID::T const drop_id : MOB_DATA[id].drops) PETAL_AGGREGATE_DROPS[drop_id]++;

    double const BASE_NUM = MOB_SPAWN_RATES[MobID::kSquare];
    if (BASE_NUM <= 0) assert(!"Square mob must spawn in at least one zone");

    for (MobID::T id = 0; id < MobID::kNumMobs; ++id) {
        for (PetalID::T const drop_id : MOB_DATA[id].drops) {
            float chance = fclamp((BASE_NUM * RARITY_MULT[PETAL_DATA[drop_id].rarity]) / (PETAL_AGGREGATE_DROPS[drop_id] * MOB_SPAWN_RATES[id] * MOB_DATA[id].attributes.segments), 0, 1);
            ret[id].push(chance);
        }
    }
    return ret;
}();

// The default chance per boss kill of a petal in a boss' loot table, by the boss' rarity
// (Legendary, Mythic) and the petal's rarity (Common ... Mythic, Unique)
static float const BOSS_RARITY_CHANCES[2][RarityID::kNumRarities] = {
    /* Legendary boss */ { 1, 1, 0.50, 0.20, 0.05, 0.01, 1 },
    /* Mythic boss    */ { 1, 1, 1.00, 0.50, 0.15, 0.04, 1 },
};

// Final: Rock, Hornet, Spider (the only bosses that come by themselves). The others are
// still placeholders (the mob's own drops at the default chances), only the dev menu makes them. A drop is { PetalID, chance } or { PetalID } for the
// default chance above. The chance is per boss kill (a segmented boss splits it over its segments).
std::array<struct BossData, MobID::kNumMobs> const BOSS_DATA = {{
    /* Baby Ant */ { RarityID::kLegendary,
        "Charges in a straight line at its target and calls in three more of itself.",
        { {PetalID::kLight}, {PetalID::kLeaf}, {PetalID::kTwin}, {PetalID::kRice}, {PetalID::kTriplet} } },
    /* Worker Ant */ { RarityID::kLegendary,
        "Charges in a straight line at its target and calls in three more of itself.",
        { {PetalID::kLight}, {PetalID::kLeaf}, {PetalID::kTwin}, {PetalID::kCorn}, {PetalID::kBone} } },
    /* Soldier Ant */ { RarityID::kLegendary,
        "Charges in a straight line at its target and calls in three more of itself.",
        { {PetalID::kTwin}, {PetalID::kIris}, {PetalID::kWing}, {PetalID::kFaster}, {PetalID::kTriplet} } },
    /* Bee */ { RarityID::kLegendary,
        "Charges at its target every few seconds.",
        { {PetalID::kLight}, {PetalID::kStinger}, {PetalID::kTwin}, {PetalID::kWing}, {PetalID::kPinger}, {PetalID::kHoney} } },
    /* Ladybug */ { RarityID::kLegendary,
        "Calls in spiders to fight for it.",
        { {PetalID::kLight}, {PetalID::kRose}, {PetalID::kTwin}, {PetalID::kBubble} } },
    /* Beetle */ { RarityID::kLegendary,
        "Runs to where you are going, not where you are.",
        { {PetalID::kIris}, {PetalID::kSalt}, {PetalID::kWing}, {PetalID::kTriplet}, {PetalID::kMassiveBeetleEgg} } },
    /* Massive Ladybug */ { RarityID::kLegendary,
        "Calls in spiders to fight for it.",
        { {PetalID::kRose}, {PetalID::kDahlia}, {PetalID::kBubble}, {PetalID::kAzalea}, {PetalID::kButterfly}, {PetalID::kObserver} } },
    /* Massive Beetle */ { RarityID::kLegendary,
        "Runs to where you are going, not where you are.",
        { {PetalID::kIris}, {PetalID::kWing}, {PetalID::kBlueIris}, {PetalID::kTriplet}, {PetalID::kBeetleEgg}, {PetalID::kThirdEye} } },
    /* Dark Ladybug */ { RarityID::kLegendary,
        "Calls in spiders to fight for it.",
        { {PetalID::kDahlia}, {PetalID::kWing}, {PetalID::kYinYang}, {PetalID::kAzalea}, {PetalID::kTriplet} } },
    /* Hornet */ { RarityID::kLegendary,
        "Keeps its distance and fires a big missile at its target, and now and then a ring of big missiles all around. Lunges at its target with its stinger now and then.",
        { {PetalID::kHomingMissile}, {PetalID::kGuidedMissile}, {PetalID::kAntennae}, {PetalID::kObserver}, {PetalID::kLegendaryDandelion}, {PetalID::kMissile, 1} },
        BOSS_HORNET_HEALTH_MULTIPLIER, RarityID::kEpic },
    /* Cactus */ { RarityID::kLegendary,
        "Slowly swells up and shrinks back.",
        { {PetalID::kStinger}, {PetalID::kYucca}, {PetalID::kCactus}, {PetalID::kPoisonCactus}, {PetalID::kTricac} } },
    /* Rock */ { RarityID::kLegendary,
        "No ability.",
        { {PetalID::kRock}, {PetalID::kHeaviest}, {PetalID::kMythicSponge}, {PetalID::kSponge} } },
    /* (the Boulder is not a boss) */ { RarityID::kLegendary,
        "",
        {} },
    /* Centipede */ { RarityID::kLegendary,
        "Charges at its target every few seconds.",
        { {PetalID::kLight}, {PetalID::kTwin}, {PetalID::kLeaf}, {PetalID::kPeas}, {PetalID::kTriplet}, {PetalID::kGoldenLeaf} } },
    /* Evil Centipede */ { RarityID::kLegendary,
        "Charges at its target every few seconds.",
        { {PetalID::kIris}, {PetalID::kPoisonPeas}, {PetalID::kBlueIris}, {PetalID::kTriplet}, {PetalID::kLightning} } },
    /* Desert Centipede */ { RarityID::kLegendary,
        "Charges at its target every few seconds.",
        { {PetalID::kSand}, {PetalID::kFaster}, {PetalID::kSalt}, {PetalID::kStick}, {PetalID::kPowder} } },
    /* Sandstorm */ { RarityID::kLegendary,
        "Summons more sandstorms.",
        { {PetalID::kSand}, {PetalID::kFaster}, {PetalID::kStick}, {PetalID::kLargeWeb} } },
    /* Scorpion */ { RarityID::kLegendary,
        "Fires three missiles at its target and charges now and then.",
        { {PetalID::kIris}, {PetalID::kPincer}, {PetalID::kTriplet}, {PetalID::kLotus}, {PetalID::kGuidedMissile} } },
    /* Spider */ { RarityID::kLegendary,
        "Throws webs that land around its target, stops to lay a ring of webs around itself and charges now and then. It turns slowly when it is fast.",
        { {PetalID::kLegendaryIris}, {PetalID::kTriweb}, {PetalID::kFastest}, {PetalID::kLargeWeb}, {PetalID::kTriplet}, {PetalID::kFaster} },
        BOSS_SPIDER_HEALTH_MULTIPLIER, RarityID::kEpic, BOSS_SPIDER_SPEED_MULTIPLIER },
    /* Ant Hole */ { RarityID::kLegendary,
        "Lets out boss ants, and a boss Digger when it breaks.",
        { {PetalID::kIris}, {PetalID::kWing}, {PetalID::kAntEgg}, {PetalID::kTriplet}, {PetalID::kSoil} } },
    /* Queen Ant */ { RarityID::kLegendary,
        "Makes soldier ants and calls in another queen.",
        { {PetalID::kTwin}, {PetalID::kIris}, {PetalID::kWing}, {PetalID::kAntEgg}, {PetalID::kTringer} } },
    /* Shiny Ladybug */ { RarityID::kLegendary,
        "Comes back to life like a Yggdrasil, with half the health each time.",
        { {PetalID::kDahlia}, {PetalID::kWing}, {PetalID::kBubble}, {PetalID::kYggdrasil} },
        BOSS_SHINY_HEALTH_MULTIPLIER },
    /* Square */ { RarityID::kLegendary,
        "No ability.",
        { {PetalID::kSquare} } },
    /* Digger */ { RarityID::kLegendary,
        "Fights everything around it and hurts all mobs and flowers near it every second.",
        { {PetalID::kCutter}, {PetalID::kUranium} } },
    /* Fire Ant */ { RarityID::kLegendary,
        "Sends 5% of the damage it takes back.",
        { {PetalID::kYucca}, {PetalID::kWing}, {PetalID::kLotus}, {PetalID::kBone} } },
    /* Ant Burrow */ { RarityID::kLegendary,
        "Lets out boss fire ants, and a boss Digger when it breaks.",
        { {PetalID::kSalt}, {PetalID::kAntEgg}, {PetalID::kOldLightning}, {PetalID::kMagnet} } },
    /* (the Mountain is not a boss) */ { RarityID::kLegendary,
        "",
        {} },
    /* Bumblebee */ { RarityID::kLegendary,
        "No ability.",
        { {PetalID::kStinger}, {PetalID::kWing}, {PetalID::kHoney} } },
    /* Tank */ { RarityID::kLegendary,
        "No ability.",
        { {PetalID::kMissile}, {PetalID::kGuidedMissile}, {PetalID::kHomingMissile} } },
}};

std::string boss_name(MobID::T mob_id) {
    return std::string{"Boss "} + MOB_DATA[mob_id].name;
}

float boss_drop_chance(MobID::T mob_id, uint32_t i) {
    BossData const &data = BOSS_DATA[mob_id];
    BossDrop const &drop = data.drops[i];
    float chance = drop.chance;
    if (chance < 0) {
        uint32_t row = data.rarity >= RarityID::kMythic ? 1 : 0;
        chance = BOSS_RARITY_CHANCES[row][PETAL_DATA[drop.id].rarity];
    }
    return fclamp(chance, 0, 1);
}

uint32_t score_to_pass_level(uint32_t level) {
    return (uint32_t)(pow(1.06, level - 1) * level) + 3;
}

uint32_t score_to_level(uint32_t score) {
    uint32_t level = 1;
    while (level < MAX_LEVEL) {
        uint32_t level_score = score_to_pass_level(level);
        if (score < level_score) break;
        score -= level_score;
        ++level;
    }
    return level;
}

uint32_t level_to_score(uint32_t level) {
    uint32_t score = 0;
    for (uint32_t i = 1; i < level; ++i)
        score += score_to_pass_level(i);
    return score;
}

uint32_t loadout_slots_at_level(uint32_t level) {
    if (level > MAX_LEVEL) level = MAX_LEVEL;
    uint32_t ret = 5 + level / LEVELS_PER_EXTRA_SLOT;
    if (level == MAX_LEVEL) ++ret;
    if (ret > MAX_SLOT_COUNT) return MAX_SLOT_COUNT;
    return ret;
}

float hp_at_level(uint32_t level) {
    if (level > MAX_LEVEL) level = MAX_LEVEL;
    return BASE_HEALTH + level;
}

std::string_view name_or_unnamed(std::string const &name) {
    if (name.size() == 0) return "Unnamed";
    return name;
}
