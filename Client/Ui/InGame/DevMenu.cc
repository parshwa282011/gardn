#include <Client/Ui/InGame/DevMenu.hh>

#include <Client/Assets/Assets.hh>
#include <Client/DOM.hh>
#include <Client/Game.hh>
#include <Client/Input.hh>
#include <Client/StaticData.hh>
#include <Client/Ui/Button.hh>
#include <Client/Ui/Container.hh>
#include <Client/Ui/DynamicText.hh>
#include <Client/Ui/Extern.hh>
#include <Client/Ui/ScrollContainer.hh>
#include <Client/Ui/StaticText.hh>
#include <Client/Ui/TextInput.hh>
#include <Client/Render/Renderer.hh>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace Ui;

static Element *menu_root = nullptr;

// ---- who may use what (the server decides again: this only shows what works)
static Entity const *my_camera() {
    if (!Game::simulation_ready || !Game::simulation.ent_exists(Game::camera_id)) return nullptr;
    return &Game::simulation.get_ent(Game::camera_id);
}
static bool in_sandbox() { return Game::simulation.arena_info.gamemode == Gamemode::kSandbox; }
// the playground tools: the sandbox, or a developer with the dev skin on
static bool tools_open() { return Game::dev_tools_open(); }
static bool skin_on() { return Game::dev_skin_on(); }
// the tab that is open (a tab that is not there now counts as the first)
static bool real_dev() { return Game::dev_real(); }
static uint8_t tab_now() {
    uint8_t tab = Game::dev_tab;
    // the Players tab: for developer accounts only, not for a temporary developer
    if (tab == 5) return real_dev() ? 5 : 0;
    if (tab == 2 && !in_sandbox()) return 0;
    if (tab >= 3 && !skin_on()) return 0;
    return tab;
}
// the tools that go with the first tabs (the Drops and Restore tabs are short)
static bool main_tools() { return tools_open() && tab_now() < 3; }
// "my drops" is on unless the player turned it off; "chosen" remembers if the pick was on
// before it was turned off
static bool chosen_pref = false;
static bool drops_on() {
    Entity const *camera = my_camera();
    if (camera == nullptr) return true;
    uint8_t mode = camera->get_dev_drop_mode();
    if (mode == DevDrop::kChosen) chosen_pref = true;
    else if (mode == DevDrop::kNormal) chosen_pref = false;
    return mode != DevDrop::kNone;
}
static bool drops_chosen() { return drops_on() && chosen_pref; }
static uint8_t drop_petal() {
    Entity const *camera = my_camera();
    if (camera == nullptr || camera->get_dev_drop_petal() == PetalID::kNone) return PetalID::kBasic;
    return camera->get_dev_drop_petal();
}
static uint8_t drop_count() {
    Entity const *camera = my_camera();
    if (camera == nullptr) return 1;
    return std::min<uint8_t>(std::max<uint8_t>(camera->get_dev_drop_count(), 1), MAX_DEV_DROP_COUNT);
}
static void send_drops(bool on, bool chosen, uint8_t petal, uint8_t count) {
    Game::send_dev_drops(!on ? DevDrop::kNone : (chosen ? DevDrop::kChosen : DevDrop::kNormal), petal, count);
}

// whether the name has the search text in it, ignoring the case
static bool matches_filter(char const *name, std::string const &filter) {
    if (filter.empty()) return true;
    std::string lname, lfilter;
    for (char const *c = name; *c != 0; ++c)
        lname.push_back((char) std::tolower((unsigned char) *c));
    for (char c : filter)
        lfilter.push_back((char) std::tolower((unsigned char) c));
    return lname.find(lfilter) != std::string::npos;
}

// a number typed in a field, ok = 0 when it is not one
static uint32_t parse_number(std::string const &text, uint8_t *ok) {
    *ok = 0;
    if (text.empty() || text.size() > 10) return 0;
    for (char c : text)
        if (c < '0' || c > '9') return 0;
    *ok = 1;
    return (uint32_t) std::strtoul(text.c_str(), nullptr, 10);
}

static void draw_row_background(Element &row, Renderer &ctx) {
    row.Element::on_render(ctx);
    if (row.focus_state == kMouseHover || row.focus_state == kMouseDown) {
        ctx.set_fill(0xa05a9fdb);
        ctx.begin_path();
        ctx.round_rect(-row.width / 2, -row.height / 2, row.width, row.height, row.style.round_radius);
        ctx.fill();
    }
}

DevPetalRow::DevPetalRow(PetalID::T petal_id, bool pick_drop) :
    Element(206, 30, { .fill = 0x605a9fdb, .round_radius = 3, .no_animation = 1 }), id(petal_id), pick(pick_drop)
{
    style.should_render = [petal_id](){
        return matches_filter(PETAL_DATA[petal_id].name, Game::dev_search_text);
    };
}

void DevPetalRow::on_render(Renderer &ctx) {
    draw_row_background(*this, ctx);
    if (pick && drop_petal() == id) {
        // the petal that is picked as the drop
        ctx.set_stroke(0xffffe763);
        ctx.set_line_width(2);
        ctx.begin_path();
        ctx.round_rect(-width / 2 + 1, -height / 2 + 1, width - 2, height - 2, style.round_radius);
        ctx.stroke();
    }
    {
        RenderContext c(&ctx);
        ctx.translate(-width / 2 + height / 2 + 4, 0);
        ctx.scale((height - 8) / 60);
        draw_loadout_background(ctx, id);
    }
    {
        RenderContext c(&ctx);
        char const *name = PETAL_DATA[id].name;
        ctx.translate(-width / 2 + height + 10 + Renderer::get_ascii_text_size(name) * 13 / 2, 0);
        ctx.draw_text(name, { .fill = RARITY_COLORS[PETAL_DATA[id].rarity], .size = 13, .stroke_scale = 0.12 });
    }
}

void DevPetalRow::on_event(uint8_t event) {
    if (event != kClick) return;
    if (pick) send_drops(true, true, id, drop_count());
    else Game::send_dev_give_petal(id);
}

DevMobRow::DevMobRow(MobID::T mob_id) :
    Element(206, 30, { .fill = 0x605a9fdb, .round_radius = 3, .no_animation = 1 }), id(mob_id)
{
    style.should_render = [mob_id](){
        // the unique mobs drop unique petals: only a developer with the skin on summons them
        if (MOB_DATA[mob_id].rarity == RarityID::kUnique && !skin_on()) return false;
        return matches_filter(MOB_DATA[mob_id].name, Game::dev_search_text);
    };
}

void DevMobRow::on_render(Renderer &ctx) {
    draw_row_background(*this, ctx);
    {
        // the mob as the mob gallery draws it, small, in the colour of its rarity
        RenderContext c(&ctx);
        float box = height - 6;
        ctx.translate(-width / 2 + height / 2 + 2, 0);
        ctx.set_fill(0x40000000);
        ctx.begin_path();
        ctx.round_rect(-box / 2, -box / 2, box, box, 3);
        ctx.fill();
        ctx.clip();
        MobData const &data = MOB_DATA[id];
        float radius = (data.radius.upper + data.radius.lower) / 2;
        if (id != MobID::kDigger) ctx.rotate(-3 * M_PI / 4);
        if (id == MobID::kBeetle || id == MobID::kMassiveBeetle) ctx.translate(-5, 0);
        // the whole body fits in the box (a mob with segments shows its head)
        ctx.scale(box * 0.42f / radius);
        draw_static_mob(id, ctx, { .radius = radius, .flower_attrs = { .color = ColorID::kGray } });
    }
    RenderContext c(&ctx);
    char const *name = MOB_DATA[id].name;
    ctx.translate(-width / 2 + height + 10 + Renderer::get_ascii_text_size(name) * 13 / 2, 0);
    ctx.draw_text(name, { .fill = RARITY_COLORS[MOB_DATA[id].rarity], .size = 13, .stroke_scale = 0.12 });
}

void DevMobRow::on_event(uint8_t event) {
    if (event == kClick) Game::send_dev_spawn_mob(id, Game::dev_boss_spawn != 0);
}

// the list of the tab: sorted by rarity, then by name. Unique petals are left out (there is
// only one of each for all the games); the unique mobs are rows only a developer sees
// (pick: the list that chooses the petal of the drops, in the Drops tab)
static Element *make_list(int kind) { // 0 petals, 1 mobs, 2 petals to pick as the drop
    // (the rows go in the constructor: it is what lines them up from the top)
    std::vector<Element *> rows;
    if (kind != 1) {
        std::vector<PetalID::T> ids;
        for (PetalID::T i = PetalID::kBasic; i < PetalID::kNumPetals; ++i)
            if (PETAL_DATA[i].rarity != RarityID::kUnique && (i != PetalID::kDevStabOSC || DEV_STAB_OSC_ENABLED)) ids.push_back(i);
        std::sort(ids.begin(), ids.end(), [](PetalID::T a, PetalID::T b){
            if (PETAL_DATA[a].rarity != PETAL_DATA[b].rarity) return PETAL_DATA[a].rarity < PETAL_DATA[b].rarity;
            return strcmp(PETAL_DATA[a].name, PETAL_DATA[b].name) < 0;
        });
        for (PetalID::T id : ids) rows.push_back(new Ui::DevPetalRow(id, kind == 2));
    } else {
        std::vector<MobID::T> ids;
        for (MobID::T i = 0; i < MobID::kNumMobs; ++i) ids.push_back(i);
        std::sort(ids.begin(), ids.end(), [](MobID::T a, MobID::T b){
            if (MOB_DATA[a].rarity != MOB_DATA[b].rarity) return MOB_DATA[a].rarity < MOB_DATA[b].rarity;
            return strcmp(MOB_DATA[a].name, MOB_DATA[b].name) < 0;
        });
        for (MobID::T id : ids) rows.push_back(new Ui::DevMobRow(id));
    }
    Element *list = new Ui::VContainer(rows, 2, 2, {});
    Element *scroll = new Ui::ScrollContainer(list, kind == 2 ? 130 : 210);
    scroll->style.should_render = [kind](){
        if (!tools_open()) return false;
        if (kind == 2) return tab_now() == 3 && drops_chosen();
        return tab_now() == kind;
    };
    return scroll;
}

// the tab buttons: the sandbox tools first, the ones only a developer with the skin on has second
static Element *make_tab_buttons() {
    // (the button of the open tab is the dark one: the darken function cannot know its tab, so the
    // buttons are made one by one)
    return new Ui::VContainer({
        new Ui::HContainer({
            new Ui::Button(66, 28,
                new Ui::StaticText(14, "Petals"),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::dev_tab = 0; },
                [](){ return tab_now() == 0; },
                { .fill = 0xff5a9fdb, .line_width = 3, .round_radius = 3 }
            ),
            new Ui::Button(66, 28,
                new Ui::StaticText(14, "Mobs"),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::dev_tab = 1; },
                [](){ return tab_now() == 1; },
                { .fill = 0xff5a9fdb, .line_width = 3, .round_radius = 3 }
            ),
            new Ui::Button(66, 28,
                new Ui::StaticText(14, "Squads"),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::dev_tab = 2; },
                [](){ return tab_now() == 2; },
                { .fill = 0xff9d7bf0, .line_width = 3, .round_radius = 3, .should_render = in_sandbox }
            )
        }, 0, 4, { .should_render = tools_open }),
        new Ui::HContainer({
            new Ui::Button(101, 28,
                new Ui::StaticText(14, "Drops"),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::dev_tab = 3; },
                [](){ return tab_now() == 3; },
                { .fill = 0xffd1a43a, .line_width = 3, .round_radius = 3 }
            ),
            new Ui::Button(101, 28,
                new Ui::StaticText(14, "Restore"),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::dev_tab = 4; },
                [](){ return tab_now() == 4; },
                { .fill = 0xffd1a43a, .line_width = 3, .round_radius = 3 }
            )
        }, 0, 4, { .should_render = skin_on }),
        // (a real developer gives temporary developer tools to the players of the arena here)
        new Ui::Button(206, 28,
            new Ui::StaticText(14, "Players"),
            [](Element *, uint8_t e){ if (e == Ui::kClick) { Game::dev_tab = 5; Game::dev_players_asked = 0; } },
            [](){ return tab_now() == 5; },
            { .fill = 0xff3aa99f, .line_width = 3, .round_radius = 3, .should_render = real_dev }
        )
    }, 0, 4, {});
}

// ---- the Players tab: who is in the arena, and a button to give or take back temporary developer
// tools (the server only lets real developers, and keeps it in its memory until the player leaves)
#define DEV_PLAYER_ROWS 10
static bool player_row_there(int i) { return i < (int) Game::dev_players.size(); }
static Element *make_players_panel() {
    std::vector<Element *> rows;
    for (int i = 0; i < DEV_PLAYER_ROWS; ++i) {
        rows.push_back(new Ui::HContainer({
            new Ui::DynamicText(13, [i](){
                if (!player_row_there(i)) return std::string{};
                Game::DevPlayer const &p = Game::dev_players[i];
                std::string name = p.name.substr(0, 14);
                if (p.flags & 1) name += " (you)";
                else if (p.flags & 2) name += " [dev]";
                else if (p.flags & 4) name += " [temp]";
                return name;
            }, { .fill = 0xffffffff, .h_justify = Style::Left }),
            new Ui::Button(82, 24,
                new Ui::DynamicText(12, [i](){
                    return std::string{player_row_there(i) && (Game::dev_players[i].flags & 4) ? "Take back" : "Give dev"};
                }),
                [i](Element *, uint8_t e){
                    if (e != Ui::kClick || !player_row_there(i)) return;
                    Game::DevPlayer const &p = Game::dev_players[i];
                    Game::send_dev_set_temp_dev(p.id, !(p.flags & 4));
                },
                nullptr,
                { .fill = 0xff3aa99f, .line_width = 3, .round_radius = 3,
                  // not for yourself, nor for a developer for real
                  .should_render = [i](){ return player_row_there(i) && !(Game::dev_players[i].flags & 3); } }
            )
        }, 6, 4, { .should_render = [i](){ return player_row_there(i); } }));
    }
    return new Ui::VContainer({
        new Ui::StaticText(13, "Give temporary developer tools:"),
        new Ui::StaticText(11, "only on this server, gone when they leave"),
        new Ui::VContainer(rows, 2, 3, {}),
        new Ui::DynamicText(11, [](){
            return std::string{Game::dev_players.empty() ? "(asking the server...)" : ""};
        })
    }, 0, 4, { .should_render = [](){ return real_dev() && tab_now() == 5; } });
}

// the squad the player is in, as the camera says it (empty: the normal group)
static std::string my_squad_code() {
    if (!Game::simulation.ent_exists(Game::camera_id)) return "";
    return Game::simulation.get_ent(Game::camera_id).get_squad_code();
}

// The squads tab: join a squad with its code, make one, or be with the normal players
// (the FFA group). There can be 2 squads at the same time, each with its own color.
static Element *make_squad_panel() {
    Element *panel = new Ui::VContainer({
        new Ui::StaticText(14, "Join a squad or play with the"),
        new Ui::StaticText(14, "normal players (FFA group)"),
        new Ui::DynamicText(15, [](){
            std::string code = my_squad_code();
            return code.empty() ? std::string{"You are: normal player"} : "You are: squad " + code;
        }, { .fill = 0xffffe763 }),
        new Ui::DynamicText(12, [](){
            std::string code = my_squad_code();
            return code.empty() ? std::string{""} : std::string{"Give this code to friends so they can join"};
        }),
        new Ui::Button(206, 28,
            new Ui::StaticText(14, "Create a squad"),
            [](Element *, uint8_t e){ if (e == Ui::kClick) Game::send_dev_squad_create(); },
            nullptr,
            { .fill = 0xff1dd129, .line_width = 3, .round_radius = 3 }
        ),
        new Ui::HContainer({
            new Ui::TextInput(Game::dev_squad_text, 118, 25, SQUAD_CODE_LENGTH, {}),
            new Ui::Button(80, 25,
                new Ui::StaticText(13, "Join"),
                [](Element *, uint8_t e){
                    if (e != Ui::kClick) return;
                    if (!Game::dev_squad_text.empty()) Game::send_dev_squad_join(Game::dev_squad_text);
                },
                nullptr,
                { .fill = 0xff5a9fdb, .line_width = 3, .round_radius = 3 }
            )
        }, 0, 8, {}),
        new Ui::Button(206, 28,
            new Ui::StaticText(14, "Leave: normal players"),
            [](Element *, uint8_t e){ if (e == Ui::kClick) Game::send_dev_squad_leave(); },
            nullptr,
            { .fill = 0xffec6869, .line_width = 3, .round_radius = 3 }
        ),
        new Ui::StaticText(11, "At most 2 squads at the same time")
    }, 0, 8, {
        .should_render = [](){ return tools_open() && tab_now() == 2; }
    });
    return panel;
}

// The Drops tab (developers with the skin on): what the flower drops when it dies. The petals
// it had (as for everybody), nothing (the petals stay with the player), or a petal that is picked
// here, one to three of it. With the drops off, nobody gets anything from the death: no petals, no
// score for the killer, no kill for the leaderboards. A flower that just leaves the sandbox drops nothing either way.
static Element *make_drops_panel() {
    Element *panel = new Ui::VContainer({
        new Ui::Button(206, 28,
            new Ui::DynamicText(14, [](){ return std::string{drops_on() ? "My drops: ON" : "My drops: OFF (nothing is given)"}; }),
            [](Element *, uint8_t e){
                if (e != Ui::kClick) return;
                send_drops(!drops_on(), chosen_pref, drop_petal(), drop_count());
            },
            [](){ return drops_on(); },
            { .fill = 0xff1dd129, .line_width = 3, .round_radius = 3 }
        ),
        new Ui::Button(206, 28,
            new Ui::DynamicText(14, [](){ return std::string{drops_chosen() ? "I drop: a petal I choose" : "I drop: the petals I have"}; }),
            [](Element *, uint8_t e){
                if (e != Ui::kClick) return;
                send_drops(true, !drops_chosen(), drop_petal(), drop_count());
            },
            [](){ return drops_chosen(); },
            { .fill = 0xffd1a43a, .line_width = 3, .round_radius = 3, .should_render = drops_on }
        ),
        new Ui::HContainer({
            new Ui::DynamicText(14, [](){
                return std::string{"Drops: "} + PETAL_DATA[drop_petal()].name;
            }, { .fill = 0xffffe763 }),
            new Ui::Button(80, 25,
                new Ui::DynamicText(13, [](){ return "Amount: " + std::to_string(drop_count()); }),
                [](Element *, uint8_t e){
                    if (e != Ui::kClick) return;
                    send_drops(true, true, drop_petal(), drop_count() % MAX_DEV_DROP_COUNT + 1);
                },
                nullptr,
                { .fill = 0xff5a9fdb, .line_width = 3, .round_radius = 3 }
            )
        }, 0, 8, { .should_render = drops_chosen }),
        new Ui::StaticText(11, "Click a petal below to choose it", { .fill = 0xffffffff, .should_render = drops_chosen }),
        new Ui::StaticText(11, "(unique petals cannot be chosen)", { .fill = 0xffffffff, .should_render = drops_chosen })
    }, 0, 6, {
        .should_render = [](){ return skin_on() && tab_now() == 3; }
    });
    return panel;
}

static bool restore_fields_ok() {
    return Game::dev_restore_uuid.size() == MAX_UUID_LENGTH;
}

// The Restore tab (developers with the skin on): give an account a progress save. It shows on the
// title screen of that account (or at once when it is yours) and is taken from there like any other
static Element *make_restore_panel() {
    Element *panel = new Ui::VContainer({
        new Ui::StaticText(14, "Give an account a save"),
        new Ui::StaticText(11, "Account uuid (36 characters)"),
        new Ui::TextInput(Game::dev_restore_uuid, 206, 25, MAX_UUID_LENGTH, { .line_width = 3, .round_radius = 3 }),
        new Ui::StaticText(11, "Petal ids, with commas (up to 24)"),
        new Ui::TextInput(Game::dev_restore_ids, 206, 25, 120, { .line_width = 3, .round_radius = 3 }),
        new Ui::StaticText(11, "Level (empty: from the petals)"),
        new Ui::TextInput(Game::dev_restore_level, 206, 25, 3, { .line_width = 3, .round_radius = 3 }),
        new Ui::Button(206, 28,
            new Ui::StaticText(14, "Restore"),
            [](Element *, uint8_t e){
                if (e != Ui::kClick) return;
                if (!restore_fields_ok()) {
                    Game::show_notice("Fill in the account uuid (36 characters)");
                    return;
                }
                uint8_t ok = 0;
                uint32_t level = parse_number(Game::dev_restore_level, &ok);
                if (!ok || level > MAX_LEVEL) level = 0;
                Game::send_dev_restore(Game::dev_restore_uuid, Game::dev_restore_ids, (uint8_t) level);
            },
            nullptr,
            { .fill = 0xff1dd129, .line_width = 3, .round_radius = 3 }
        )
    }, 0, 6, {
        .should_render = [](){ return skin_on() && tab_now() == 4; }
    });
    return panel;
}

static Element *make_number_row(std::string &text, uint32_t max_len, char const *label, void (*send)(uint32_t), uint32_t cap) {
    return new Ui::HContainer({
        new Ui::TextInput(text, 118, 25, max_len, {}),
        new Ui::Button(80, 25,
            new Ui::StaticText(13, label),
            [&text, send, cap](Element *, uint8_t e){
                if (e != Ui::kClick) return;
                uint8_t ok = 0;
                uint32_t value = parse_number(text, &ok);
                if (ok) send(std::min(std::max<uint32_t>(value, 1), cap));
            },
            nullptr,
            { .fill = 0xff1dd129, .line_width = 3, .round_radius = 3 }
        )
    }, 0, 8, { .should_render = main_tools });
}

// the search box of the lists
static bool search_visible() {
    if (!tools_open()) return false;
    uint8_t tab = tab_now();
    return tab == 0 || tab == 1 || (tab == 3 && drops_chosen());
}

Element *Ui::make_dev_menu() {
    Element *elt = new Ui::VContainer({
        new Ui::StaticText(22, "Developer Menu"),
        // developers: the dev skin decides what the menu can do
        new Ui::Button(206, 28,
            new Ui::DynamicText(14, [](){ return std::string{skin_on() ? "Dev skin: ON" : "Dev skin: OFF"}; }),
            [](Element *, uint8_t e){ if (e == Ui::kClick) Game::send_dev_toggle_skin(); },
            [](){ return skin_on(); },
            { .fill = 0xff9d7bf0, .line_width = 3, .round_radius = 3, .should_render = [](){ return Game::dev_account(); } }
        ),
        new Ui::DynamicText(11, [](){
            if (skin_on()) return std::string{"Skin on: every dev tool works"};
            return std::string{in_sandbox() ? "Skin off: only the sandbox tools" : "Skin off: you play like a normal player"};
        }, { .fill = 0xffffffff, .should_render = [](){ return Game::dev_account(); } }),
        new Ui::StaticText(12, "Turn the dev skin on to use the dev tools", {
            .fill = 0xffffe763,
            .should_render = [](){ return Game::dev_account() && !tools_open(); }
        }),
        make_tab_buttons(),
        // (the Drops tab: its switches come before the search box and the list it shares with the other tabs)
        make_drops_panel(),
        make_number_row(Game::dev_level_text, 3, "Set level", Game::send_dev_set_level, MAX_LEVEL),
        make_number_row(Game::dev_score_text, 10, "Set score", Game::send_dev_set_score, 0xffffffff),
        new Ui::TextInput(Game::dev_search_text, 206, 25, 20, {
            .line_width = 3, .round_radius = 3,
            .should_render = search_visible
        }),
        new Ui::Button(206, 28,
            new Ui::DynamicText(14, [](){ return std::string{Game::dev_boss_spawn ? "Spawn as BOSS: on" : "Spawn as BOSS: off"}; }),
            [](Element *, uint8_t e){ if (e == Ui::kClick) Game::dev_boss_spawn = !Game::dev_boss_spawn; },
            [](){ return Game::dev_boss_spawn != 0; },
            { .fill = 0xffd14a3a, .line_width = 3, .round_radius = 3,
              .should_render = [](){ return tools_open() && tab_now() == 1; } }
        ),
        make_list(0),
        make_list(1),
        make_list(2),
        make_squad_panel(),
        make_restore_panel(),
        make_players_panel(),
        new Ui::Button(206, 28,
            new Ui::StaticText(14, "Reload all petals"),
            [](Element *, uint8_t e){ if (e == Ui::kClick) Game::send_dev_reload_petals(); },
            nullptr,
            { .fill = 0xff1dd129, .line_width = 3, .round_radius = 3, .should_render = main_tools }
        ),
        new Ui::HContainer({
            new Ui::Button(100, 28,
                new Ui::StaticText(13, "Clear mobs"),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::send_dev_clear_mobs(); },
                nullptr,
                { .fill = 0xff5a9fdb, .line_width = 3, .round_radius = 3 }
            ),
            new Ui::Button(100, 28,
                new Ui::DynamicText(13, [](){
                    if (Game::simulation.ent_exists(Game::camera_id) && Game::simulation.get_ent(Game::camera_id).get_dev_invincible())
                        return std::string{"Invincible: ON"};
                    return std::string{"Invincible: OFF"};
                }),
                [](Element *, uint8_t e){ if (e == Ui::kClick) Game::send_dev_toggle_invincible(); },
                [](){
                    return Game::simulation.ent_exists(Game::camera_id) && Game::simulation.get_ent(Game::camera_id).get_dev_invincible() != 0;
                },
                { .fill = 0xffec6869, .line_width = 3, .round_radius = 3 }
            )
        }, 0, 6, { .should_render = main_tools }),
        new Ui::DynamicText(11, [](){
            if (!tools_open()) return std::string{"\\ or ESC closes"};
            return std::string{in_sandbox() ? "Sandbox only, nothing is saved - \\ or ESC closes" : "Using these: no saves or leaderboard - \\ closes"};
        }),
        new Ui::StaticText(11, "You can still move and use keybinds unless typing")
    }, 12, 8, {
        .fill = 0xd0222222,
        .line_width = 6,
        .round_radius = 5,
        .animate = [](Element *elt, Renderer &ctx){ ctx.scale((float) elt->animation); },
        .should_render = [](){
            return Game::show_dev_menu && Game::socket.ready && Game::simulation_ready
                && Game::simulation.ent_exists(Game::camera_id);
        }
    });
    elt->style.h_justify = Ui::Style::Left;
    elt->style.v_justify = Ui::Style::Middle;
    elt->x = 20;
    menu_root = elt;
    return elt;
}

// Top left, under the voice chat button: the menu for a developer account (the \ key does the
// same). It says if the dev skin is on, because that is what the menu's tools hang on.
Element *Ui::make_dev_button() {
    Element *elt = new Ui::HContainer({
        new Ui::Button(44, 44,
            new Ui::StaticText(14, "DEV"),
            [](Element *, uint8_t e){
                if (e != Ui::kClick) return;
                Game::show_dev_menu = !Game::show_dev_menu;
                if (!Game::show_dev_menu) DOM::blur();
            },
            [](){ return Game::show_dev_menu != 0; },
            { .fill = 0xff9d7bf0, .line_width = 5, .round_radius = 5 }
        ),
        new Ui::DynamicText(15, [](){
            return std::string{Game::dev_skin_on() ? "Developer menu: skin on (\\)" : "Developer menu: skin off (\\)"};
        }, { .fill = 0xffffffff, .h_justify = Style::Left })
    }, 10, 10, {
        .should_render = [](){ return Game::alive() && Game::dev_account(); },
        .h_justify = Style::Left,
        .v_justify = Style::Top,
        .no_animation = 1
    });
    elt->y = 164; // under the voice chat button
    return elt;
}

bool Ui::dev_menu_contains_mouse() {
    if (menu_root == nullptr || !menu_root->visible) return false;
    return std::abs(Input::mouse_x - menu_root->screen_x) < menu_root->width * Ui::scale / 2
        && std::abs(Input::mouse_y - menu_root->screen_y) < menu_root->height * Ui::scale / 2;
}
