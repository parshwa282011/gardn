#include <Client/Ui/TitleScreen/TitleScreen.hh>

#include <Client/Ui/Button.hh>
#include <Client/Ui/Container.hh>
#include <Client/Ui/StaticText.hh>
#include <Client/Ui/Extern.hh>

#include <Client/Assets/Assets.hh>
#include <Client/Game.hh>
#include <Client/StaticData.hh>

#include <algorithm>
#include <cstring>

using namespace Ui;

GalleryMob::GalleryMob(MobID::T id, float w, bool boss) : 
    Element(w,w,{ .fill = boss ? 0xffc9574f : 0xff5a9fdb, .stroke_hsv=1, .line_width=3, .round_radius=6, .v_justify=Style::Top }), id(id), boss(boss) {}

void GalleryMob::on_render(Renderer &ctx) {
    Element::on_render(ctx);
    {
        RenderContext context(&ctx);
        ctx.begin_path();
        ctx.round_rect(-width / 2, -height / 2, width, height, style.round_radius);
        ctx.clip();
        struct MobData const &data = MOB_DATA[id];
        if (id != MobID::kDigger)
            ctx.rotate(-3*M_PI/4);
        if (id == MobID::kBeetle || id == MobID::kMassiveBeetle)
            ctx.translate(-5,0);
        float radius = (data.radius.upper + data.radius.lower) / 2;
        if (radius > width * 0.5) ctx.scale(0.5 * width / radius);
        ctx.scale(0.5);
        draw_static_mob(id, ctx, { .radius = radius, .flower_attrs = { .color = ColorID::kGray } });
        if (data.attributes.segments > 1) {
            ctx.translate(-2 * radius, 0);
            draw_static_mob(id, ctx, { .radius = radius, .flags = 1<<MobRenderFlags::kBodySegment, .flower_attrs = { .color = ColorID::kGray } });
        }
    }
    if (boss ? Game::tracked_bosses[id] : Game::tracked_mobs[id]) {
        // the dot the observer shows for this mob (or its boss) on the minimap
        ctx.set_fill(mob_track_color(id));
        ctx.set_stroke(boss ? 0xffff3333 : 0xff222222);
        ctx.set_line_width(boss ? 3.5 : 2.5);
        ctx.begin_path();
        ctx.arc(width / 2 - 10, -height / 2 + 10, 7);
        ctx.fill();
        ctx.stroke();
    }
}

void GalleryMob::on_event(uint8_t event) {
    if (event != kClick || !Game::track_select) return;
    if (boss) {
        if (Game::seen_bosses[id]) Game::tracked_bosses[id] ^= 1;
    } else if (Game::seen_mobs[id])
        Game::tracked_mobs[id] ^= 1;
}

static Element *make_drop_row(std::vector<PetalID::T> const &ids, std::vector<float> const &chances, std::vector<uint32_t> const &counts) {
    Element *elt = new Ui::HContainer({}, 0, 6, { .h_justify = Style::Left });
    std::vector<uint32_t> order;
    for (uint32_t i = 0; i < ids.size(); ++i)
        order.push_back(i);
    std::stable_sort(order.begin(), order.end(), [&](uint32_t a, uint32_t b) {
        return chances[a] > chances[b];
    });
    for (uint32_t j : order) {
        elt->add_child(new Ui::VContainer({
            new GalleryPetal(ids[j], 45),
            new StaticText(12, format_pct(chances[j] * 100) + (counts[j] > 1 ? " x" + std::to_string(counts[j]) : std::string{}))
        }, 0, 5, { .h_justify = Style::Left }));
    }
    return elt;
}

// the drops of the mob, or of its boss version (from its own loot table, chances per boss)
static Element *make_mob_drops(MobID::T id, bool boss) {
    std::vector<PetalID::T> ids;
    std::vector<float> chances;
    std::vector<uint32_t> counts;
    if (boss) {
        BossData const &data = BOSS_DATA[id];
        for (uint32_t i = 0; i < data.drops.size(); ++i) {
            ids.push_back(data.drops[i].id);
            chances.push_back(boss_drop_chance(id, i));
            counts.push_back(1);
        }
    } else {
        struct MobData const &data = MOB_DATA[id];
        for (uint32_t i = 0; i < data.drops.size(); ++i) {
            ids.push_back(data.drops[i]);
            chances.push_back(MOB_DROP_CHANCES[id][i]);
            counts.push_back(1);
        }
        for (struct FixedDrop const &drop : data.fixed_drops) {
            ids.push_back(drop.id);
            chances.push_back(drop.chance);
            counts.push_back(drop.count);
        }
    }
    return make_drop_row(ids, chances, counts);
}

static std::string _scaled_range(RangeValue const &v, float mult) {
    return RangeValue(v.lower * mult, v.upper * mult).to_string();
}

static Element *make_mob_stat_container(MobID::T id, bool boss) {
    std::vector<Ui::Element *> stats;
    struct MobData const &mob_data = MOB_DATA[id];
    struct MobAttributes const &attrs = mob_data.attributes;
    // (the multipliers of make_boss in Server/Spawn.cc)
    float const health_mult = boss ? BOSS_DATA[id].health_multiplier : 1;
    float const damage_mult = boss ? BOSS_DAMAGE_MULTIPLIER : 1;
    float const xp_mult = boss ? BOSS_SCORE_MULTIPLIER : 1;
    if (mob_data.health.lower > 0) {
        stats.push_back(new Ui::HContainer({
            new Ui::StaticText(12, "Health: ", { .fill = 0xff77ff77 }),
            new Ui::StaticText(12, _scaled_range(mob_data.health, health_mult))
        }, 0, 0, { .h_justify = Style::Left }));
    }
    if (mob_data.damage > 0) {
        stats.push_back(new Ui::HContainer({
            new Ui::StaticText(12, "Damage: ", { .fill = 0xffff7777 }),
            new Ui::StaticText(12, format_number(mob_data.damage * damage_mult))
        }, 0, 0, { .h_justify = Style::Left }));
    }
    if (attrs.poison_damage.damage > 0) {
        stats.push_back(new Ui::HContainer({
            new Ui::StaticText(12, "Poison: ", { .fill = 0xffce76db }),
            new Ui::StaticText(12, format_number(attrs.poison_damage.damage * attrs.poison_damage.time) + " (" + format_number(attrs.poison_damage.damage) + "/s)")
        }, 0, 0, { .h_justify = Style::Left }));
    }
    if (mob_data.xp > 0) {
        stats.push_back(new Ui::HContainer({
            new Ui::StaticText(12, "XP: ", { .fill = 0xff7777ff }),
            new Ui::StaticText(12, format_score(mob_data.xp * xp_mult))
        }, 0, 0, { .h_justify = Style::Left }));
    }
    if (boss) {
        stats.push_back(new Ui::StaticText(12, "Leaves you alone until you hit it", { .fill = 0xffcccccc, .h_justify = Style::Left }));
        stats.push_back(new Ui::HContainer({
            new Ui::StaticText(12, "Size: ", { .fill = 0xffffd363 }),
            new Ui::StaticText(12, format_number(BOSS_SIZE_MULTIPLIER) + "x")
        }, 0, 0, { .h_justify = Style::Left }));
    }
    return new Ui::VContainer(stats, 0, 2, { .h_justify = Style::Left });
}

static Element *make_mob_info(MobID::T id, bool boss) {
    struct MobData const &mob_data = MOB_DATA[id];
    uint8_t const rarity = boss ? BOSS_DATA[id].rarity : mob_data.rarity;
    std::string const name = boss ? boss_name(id) : std::string{mob_data.name};
    std::string const description = boss ? BOSS_DATA[id].ability : mob_data.description;
    return new Ui::VContainer({
        new Ui::Element(300,0),
        new Ui::HFlexContainer(
            new Ui::VContainer({
                new Ui::StaticText(18, name, { .fill = boss ? 0xffff5555 : 0xffffffff, .h_justify = Style::Left }),
                new Ui::StaticText(14, RARITY_NAMES[rarity], { .fill = RARITY_COLORS[rarity], .h_justify = Style::Left }),
                new Ui::Element(0,2),
                new Ui::StaticParagraph(220, 14, description, { .h_justify = Style::Left })
            }, 0, 5),
            new GalleryMob(id, 60, boss),
            10, 10
        ),
        new Ui::Element(0,10),
        make_mob_stat_container(id, boss),
        new Ui::Element(0,10),
        make_mob_drops(id, boss)
    }, 10, 0, { .fill = 0x33000000, .stroke_hsv = 1, .line_width = 3, .round_radius = 6, .v_justify = Style::Top, .no_animation = 1 });
}

// the card of a mob, or of its boss: a "?" until the player saw one die
static Element *make_mob_card(MobID::T id, bool boss) {
    Element *chooser = new Ui::Choose(
        new Ui::VContainer({
            new Ui::Element(300,5),
            new Ui::StaticText(16, "?"),
            new Ui::Element(300,5)
        }, 10, 0, { .fill = 0x33000000, .stroke_hsv = 1, .line_width = 3, .round_radius = 6, .v_justify = Style::Top, .no_animation = 1 }),
        make_mob_info(id, boss),
        [=](){ return boss ? Game::seen_bosses[id] : Game::seen_mobs[id]; }
    );
    chooser->style.v_justify = Style::Top;
    chooser->style.no_animation = 1;
    return chooser;
}

static Element *make_scroll() {
    Element *elt = new Ui::VContainer({}, 0, 10, {});
    MobID::T id_list[MobID::kNumMobs];
    for (MobID::T i = 0; i < MobID::kNumMobs; ++i)
        id_list[i] = i;
    std::sort(id_list, id_list + MobID::kNumMobs, [](MobID::T a, MobID::T b) {
        if (MOB_DATA[a].rarity < MOB_DATA[b].rarity) return true;
        if (MOB_DATA[b].rarity < MOB_DATA[a].rarity) return false;
        return strcmp(MOB_DATA[a].name, MOB_DATA[b].name) <= 0;
    });

    for (MobID::T i = 0; i < MobID::kNumMobs; ++i) 
        elt->add_child(make_mob_card(id_list[i], false));

    // the bosses (only MobID::gallery_boss) have rows of their own below the mobs, by boss rarity
    std::vector<MobID::T> bosses;
    for (MobID::T i = 0; i < MobID::kNumMobs; ++i)
        if (MobID::gallery_boss(i)) bosses.push_back(i);
    std::stable_sort(bosses.begin(), bosses.end(), [](MobID::T a, MobID::T b) {
        return BOSS_DATA[a].rarity < BOSS_DATA[b].rarity;
    });
    elt->add_child(new Ui::StaticText(20, "Bosses", { .fill = 0xffff5555, .v_justify = Style::Top }));
    for (MobID::T id : bosses)
        elt->add_child(make_mob_card(id, true));

    return new Ui::ScrollContainer(elt, 300);
}

Element *Ui::make_mob_gallery() {
    Element *elt = new Ui::VContainer({
        new Ui::StaticText(25, "Mob Gallery"),
        new Ui::HContainer({
            new Ui::ToggleButton(24, &Game::track_select),
            new Ui::StaticText(14, "Select mobs for the observer (click them)")
        }, 0, 10, { .h_justify = Style::Left }),
        make_scroll()
    }, 15, 10, { 
        .fill = 0xff5a9fdb,
        .line_width = 7,
        .round_radius = 3,
        .animate = [](Element *elt, Renderer &ctx){
            ctx.translate(0, (1 - elt->animation) * 2 * elt->height);
        },
        .should_render = [](){
            return Ui::panel_open == Panel::kMobs && Game::should_render_title_ui();
        },
        .h_justify = Style::Left,
        .v_justify = Style::Bottom
    });
    Ui::Panel::mob_gallery = elt;
    return elt;
}