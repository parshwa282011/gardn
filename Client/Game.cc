#include <Client/Game.hh>

#include <Client/Debug.hh>
#include <Client/DOM.hh>
#include <Client/Input.hh>
#include <Client/Particle.hh>
#include <Client/Setup.hh>
#include <Client/Storage.hh>

#include <Shared/Config.hh>

#include <algorithm>
#include <cmath>
#include <emscripten.h>
#include <format>

static double g_last_time = 0;
float const MAX_TRANSITION_CIRCLE = 2500;

static int _c = setup_canvas();
static int _i = setup_inputs();

namespace Game {
    Simulation simulation;
    Renderer renderer;
    Renderer game_ui_renderer;
    Socket socket;
    Ui::Window title_ui_window;
    Ui::Window game_ui_window;
    Ui::Window other_ui_window;
    EntityID camera_id;
    EntityID player_id;
    std::string nickname;
    std::string dev_password;
    uint8_t dev_wanted = 0; // read in Storage::retrieve
    std::string disconnect_message;
    uint8_t has_login = 0;
    uint8_t is_guest = 0;
    std::string notice;
    std::vector<std::string> high_scores;
    double notice_until = 0;
    std::array<uint8_t, PetalID::kNumPetals> seen_petals;
    std::array<uint8_t, MobID::kNumMobs> seen_mobs;
    std::array<uint8_t, MobID::kNumMobs> seen_bosses;
    std::array<PetalID::T, 2 * MAX_SLOT_COUNT> cached_loadout = {PetalID::kNone};

    double timestamp = 0;
    double scale = 1;

    double score = 0;
    float overlevel_timer = 0;
    float saving_timer = 0;
    float slot_indicator_opacity = 0;
    float transition_circle = 0;

    uint32_t respawn_level = 1;


    uint8_t loadout_count = 5;
    uint8_t simulation_ready = 0;
    uint8_t on_game_screen = 0;
    uint8_t show_debug = 0;
    uint8_t auto_delete = 0;
    uint8_t hide_drops_below = 0;
    std::array<uint8_t, PetalID::kNumPetals> auto_delete_petals = {};
    uint8_t auto_delete_select = 0;
    uint8_t show_auto_delete_menu = 0;
    uint8_t hold_attack = 0;
    uint8_t hold_defense = 0;
    std::array<uint8_t, MobID::kNumMobs> tracked_mobs = {};
    std::array<uint8_t, MobID::kNumMobs> tracked_bosses = {};
    uint32_t boss_alert_seen = UINT32_MAX;
    std::string boss_alert;
    double boss_alert_until = 0;
    uint8_t track_select = 0;
    float zoom = 1;
    uint8_t gamemode = 0;

    uint8_t show_chat = 0;
    std::string chat_text;

    uint8_t show_dev_menu = 0;
    uint8_t dev_tab = 0;
    std::vector<DevPlayer> dev_players;
    double dev_players_asked = 0;
    uint8_t dev_boss_spawn = 0;
    std::string dev_level_text;
    std::string dev_score_text;
    std::string dev_search_text;
    std::string dev_squad_text;
    std::string dev_restore_uuid;
    std::string dev_restore_ids;
    std::string dev_restore_level;
    uint8_t voice_wanted = 0;

    uint64_t recovery_id = 0;
    uint8_t is_outdated = 0;

    uint32_t changelog_entries = 0;
    uint32_t seen_changelog = 0;

    uint8_t can_restore = 0;
    std::vector<struct PlayerProgress> progress_saves;
}

using namespace Game;

void Game::init() {
    Input::is_mobile = check_mobile();
    DOM::voice_init();
    DOM::cache_client();
    Storage::retrieve();
    reset();
    title_ui_window.add_child(
        [](){ 
            Ui::Element *elt = new Ui::StaticText(60, "Parshwaznia");
            elt->x = 0;
            elt->y = -270;
            if (Input::is_mobile) {
                elt->style.v_justify = Ui::Style::Top;
                elt->y = 30;
            }
            return elt;
        }()
    );
    title_ui_window.add_child(
        Ui::make_title_input_box()
    );
    title_ui_window.add_child(
        Ui::make_title_info_box()
    );
    title_ui_window.add_child(
        Ui::make_panel_buttons()
    );
    title_ui_window.add_child(
        Ui::make_settings_panel()
    );
    title_ui_window.add_child(
        Ui::make_petal_gallery()
    );
    title_ui_window.add_child(
        Ui::make_mob_gallery()
    );
    title_ui_window.add_child(
        Ui::make_progress_saves()
    );
    title_ui_window.add_child(
        Ui::make_changelog()
    );
    title_ui_window.add_child(
        Ui::make_link_buttons()
    );
    title_ui_window.add_child(
        Ui::make_high_scores()
    );
    game_ui_window.add_child(
        Ui::make_death_main_screen()
    );
    game_ui_window.add_child(
        Ui::make_level_bar()
    );
    game_ui_window.add_child(
        Ui::make_minimap()
    );
    game_ui_window.add_child(
        Ui::make_sandbox_exit()
    );
    game_ui_window.add_child(
        Ui::make_loadout_backgrounds()
    );
    game_ui_window.add_child(
        Ui::make_mobile_joystick()
    );
    for (uint8_t i = 0; i < MAX_SLOT_COUNT * 2; ++i) game_ui_window.add_child(new Ui::UiLoadoutPetal(i));
    game_ui_window.add_child(
        Ui::make_leaderboard()
    );
    game_ui_window.add_child(
        Ui::make_color_legend()
    );
    game_ui_window.add_child(
        Ui::make_overlevel_indicator()
    );
    game_ui_window.add_child(
        Ui::make_saving_indicator()
    );
    game_ui_window.add_child(
        Ui::make_auto_delete_indicator()
    );
    game_ui_window.add_child(
        Ui::make_voice_button()
    );
    game_ui_window.add_child(
        Ui::make_dev_button()
    );
    game_ui_window.add_child(
        Ui::make_stat_screen()
    );
    game_ui_window.add_child(
        Ui::make_mobile_attack_button()
    );
    game_ui_window.add_child(
        Ui::make_mobile_defend_button()
    );
    game_ui_window.add_child(
        Ui::make_mobile_swap_all_button()
    );
    game_ui_window.add_child(
        Ui::make_mobile_chat_button()
    );
    game_ui_window.add_child(
        Ui::make_mobile_fullscreen_button()
    );
    game_ui_window.add_child(
        Ui::make_mobile_save_progress_button()
    );
    game_ui_window.add_child(
        Ui::make_chat_input()
    );
    game_ui_window.add_child(
        Ui::make_dev_menu()
    );
    game_ui_window.add_child(
        Ui::make_auto_delete_menu()
    );
    game_ui_window.add_child(
        new Ui::HContainer({
            new Ui::StaticText(20, "Parshwaznia")
        }, 20, 0, { .h_justify = Ui::Style::Left, .v_justify = Ui::Style::Top })
    );
    Ui::make_petal_tooltips();
    other_ui_window.add_child(
        Ui::make_debug_stats()
    );
    // the announcement of a boss that came by itself
    other_ui_window.add_child(
        [](){
            Ui::Element *elt = new Ui::HContainer({
                new Ui::DynamicText(22, [](){ return Game::boss_alert; }, { .fill = 0xffff5555 })
            }, 10, 5, {
                .fill = 0x80000000,
                .round_radius = 6,
                .should_render = [](){ return Game::on_game_screen && Game::timestamp < Game::boss_alert_until; },
                .v_justify = Ui::Style::Top
            });
            elt->y = 130;
            return elt;
        }()
    );
    // why something did not work, e.g. saving without a login
    other_ui_window.add_child(
        [](){
            Ui::Element *elt = new Ui::HContainer({
                new Ui::DynamicText(16, [](){ return Game::notice; })
            }, 5, 5, {
                .fill = 0x80000000,
                .round_radius = 5,
                .should_render = [](){ return Game::timestamp < Game::notice_until; },
                .v_justify = Ui::Style::Top
            });
            elt->y = 90;
            return elt;
        }()
    );
    other_ui_window.add_child(
        [](){ 
            Ui::Element *elt = new Ui::HContainer({
                new Ui::DynamicText(16, [](){ return Game::disconnect_message; })
            }, 5, 5, { 
                .fill = 0x40000000,
                .round_radius = 5,
                .should_render = [](){
                    return !Game::socket.ready && Game::disconnect_message != "";
                },
                .v_justify = Ui::Style::Top
            });
            elt->y = 50;
            if (Input::is_mobile)
                elt->y = 115;
            return elt;
        }()
    );
    other_ui_window.style.no_polling = 1;
    // under /gardn/ on any host the game connects to that same host: a staging
    // site or localhost works without another build. WS_URL is the fallback
    char url[256] = {0};
    EM_ASM({
        // a page hosted apart from the server (GitHub Pages) is told where it is
        const base = window["gardnWs"] ? String(window["gardnWs"])
            : (window.location.pathname.indexOf("/gardn") === 0)
            ? (window.location.protocol === "https:" ? "wss://" : "ws://") + window.location.host + "/gardn/"
            : "";
        const bytes = new TextEncoder().encode(base);
        if (bytes.length < $1) {
            HEAPU8.set(bytes, $0);
            HEAPU8[$0 + bytes.length] = 0;
        }
    }, url, sizeof url);
    socket.connect(std::format("{}?v={}", url[0] ? std::string(url) : std::string(WS_URL), VERSION_HASH));
}

void Game::show_notice(std::string const &text, double ms) {
    notice = text;
    notice_until = timestamp + ms;
}

void Game::reset() {
    simulation_ready = 0;
    on_game_screen = 0;
    score = 0;
    overlevel_timer = 0;
    saving_timer = 0;
    can_restore = 0;
    slot_indicator_opacity = 0;
    transition_circle = 0;
    respawn_level = 1;
    loadout_count = 5;
    show_dev_menu = 0;
    dev_players.clear();
    show_auto_delete_menu = 0;
    // (the count the next server sends is where its announcements start)
    boss_alert_seen = UINT32_MAX;
    camera_id = player_id = NULL_ENTITY;
    for (uint32_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
        cached_loadout[i] = PetalID::kNone;
    simulation.reset();
}

bool Game::dev_account() {
    return simulation_ready && simulation.ent_exists(camera_id) && simulation.get_ent(camera_id).get_dev_account() != 0;
}

bool Game::dev_real() {
    return simulation_ready && simulation.ent_exists(camera_id) && simulation.get_ent(camera_id).get_dev_account() == 1;
}

void Game::set_dev_wanted(uint8_t on) {
    dev_wanted = on ? 1 : 0;
    EM_ASM({ try { window.localStorage["gardn_dev_mode"] = $0 ? "1" : "0"; } catch (e) {} }, dev_wanted);
}

// a developer account with the dev skin on: the camera has the skin of its player
bool Game::dev_skin_on() {
    return dev_account() && simulation.get_ent(camera_id).get_dev() != 0;
}

// the playground tools work in the sandbox, and in every game mode for a developer with the skin on
bool Game::dev_tools_open() {
    if (!simulation_ready || !simulation.ent_exists(camera_id)) return false;
    return simulation.arena_info.gamemode == Gamemode::kSandbox || dev_skin_on();
}

uint8_t Game::alive() {
    return socket.ready && simulation_ready
    && simulation.ent_exists(camera_id)
    && simulation.ent_exists(simulation.get_ent(camera_id).get_player());
}

uint8_t Game::in_game() {
    return simulation_ready && on_game_screen
    && simulation.ent_exists(camera_id);
}

uint8_t Game::should_render_title_ui() {
    return transition_circle < MAX_TRANSITION_CIRCLE;
}

uint8_t Game::should_render_game_ui() {
    return transition_circle > 0 && simulation_ready && simulation.ent_exists(camera_id);
}

void Game::poll_ui_event(Ui::ScreenEvent const &event) {
    Ui::focused = nullptr;
    if (Game::should_render_title_ui())
        title_ui_window.poll_events(event);
    if (Game::should_render_game_ui())
        game_ui_window.poll_events(event);
    other_ui_window.poll_events(event);
    if (Ui::focused != nullptr)
        Ui::focused->focused = 1;
}

void Game::tick(double time) {
    double tick_start = Debug::get_timestamp();
    Game::timestamp = time;
    Ui::dt = time - g_last_time;
    Ui::lerp_amount = 1 - pow(1 - 0.2, Ui::dt * 60 / 1000);
    g_last_time = time;
    simulation.tick();
    
    renderer.reset();
    if (icon_sheet_mode()) {
        render_icon_sheet();
        return;
    }
    game_ui_renderer.set_dimensions(renderer.width, renderer.height);
    game_ui_renderer.reset();

    Ui::window_width = renderer.width;
    Ui::window_height = renderer.height;
    Ui::focused = nullptr;
    double a = Ui::window_width / 1920;
    double b = Ui::window_height / 1080;
    Game::scale = Ui::scale = std::max(a, b);
    // phones: the interface is bigger (a lot bigger in the apps: easier to read and to hit); the world keeps its size
    if (Input::is_mobile) Ui::scale *= DOM::in_app() ? 1.7 : 1.33;
    // the interface stays clear of the island / notch / corners, the world is drawn edge to edge
    Ui::safe_x = DOM::safe_inset(0);
    Ui::safe_y = DOM::safe_inset(1);
    if (alive()) {
        on_game_screen = 1;
        player_id = simulation.get_ent(camera_id).get_player();
        Entity const &player = simulation.get_ent(player_id);
        Game::loadout_count = player.get_loadout_count();
        for (uint32_t i = 0; i < MAX_SLOT_COUNT + Game::loadout_count; ++i) {
            cached_loadout[i] = player.get_loadout_ids(i);
            Game::seen_petals[cached_loadout[i]] = 1;
        }
        score = player.get_score();
        overlevel_timer = player.get_overlevel_timer();
        saving_timer = player.get_saving_timer();
        nickname = player.get_name();
    } else {
        player_id = NULL_ENTITY;
        overlevel_timer = 0;
        saving_timer = 0;
    }

    if (simulation_ready) {
        DEBUG_ONLY(assert(simulation.ent_exists(camera_id));)
        Entity &camera = simulation.get_ent(camera_id);
        gamemode = simulation.arena_info.gamemode;
        recovery_id = camera.get_recovery_id();
        // a boss came by itself somewhere in the world: say which (not where)
        uint32_t const alert_count = simulation.arena_info.boss_alert_count;
        if (boss_alert_seen == UINT32_MAX) boss_alert_seen = alert_count;
        else if (alert_count != boss_alert_seen) {
            boss_alert_seen = alert_count;
            MobID::T const mob_id = simulation.arena_info.boss_alert_mob;
            if (mob_id < MobID::kNumMobs) {
                boss_alert = std::format("A {} has appeared!", boss_name(mob_id));
                boss_alert_until = timestamp + 8000;
            }
        }
        // the answer of the server to a squad request (the dev menu), shown as a notice
        static uint8_t seen_squad_result = 0;
        if (camera.get_squad_result() != seen_squad_result) {
            seen_squad_result = camera.get_squad_result();
            switch (seen_squad_result & 7) {
                case SquadResult::kCreated:
                    show_notice("Squad created. Code: " + camera.get_squad_code() + " (give it to your friends)");
                    break;
                case SquadResult::kJoined:
                    show_notice("You joined the squad " + camera.get_squad_code());
                    break;
                case SquadResult::kLeft:
                    show_notice("You are with the normal players now (FFA)");
                    break;
                case SquadResult::kNoSuchSquad:
                    show_notice("No squad has that code");
                    break;
                case SquadResult::kSquadsFull:
                    show_notice("Both squads exist already: join one with its code, or stay with the normal players");
                    break;
                default:
                    break;
            }
        }
        // what the server says about a developer command (restore, too many mobs)
        static uint8_t seen_dev_result = 0;
        if (camera.get_dev_result() != seen_dev_result) {
            seen_dev_result = camera.get_dev_result();
            switch (seen_dev_result & 15) {
                case DevResult::kRestored:
                    show_notice("Restored: the account has the save now");
                    break;
                case DevResult::kBadUuid:
                    show_notice("That is not an account uuid (36 characters)");
                    break;
                case DevResult::kBadPetals:
                    show_notice("The petal ids are numbers with commas, up to 24");
                    break;
                case DevResult::kMobLimit:
                    show_notice("Too many mobs in the world: clear some first");
                    break;
                case DevResult::kSummonUsage:
                    show_notice("Usage: /summon boss <mob id or name>  (or /summon <mob> for a normal one)");
                    break;
                case DevResult::kSummonDenied:
                    show_notice("Only developers can summon that mob");
                    break;
                case DevResult::kBossLimit:
                    show_notice(std::format("You already have {} bosses alive: kill one or use Clear mobs", SANDBOX_PLAYER_BOSS_LIMIT));
                    break;
                default:
                    break;
            }
        }
        // a guest is told after every save that it is gone when the tab closes
        static uint8_t guest_save_told = 0;
        if (!simulation.ent_alive(player_id)) {
            if (camera.get_saving_progress()) {
                on_game_screen = 0;
                if (is_guest && !guest_save_told) {
                    guest_save_told = 1;
                    show_notice("Saved for this tab only: you must log in to keep your saves", 10000);
                }
            }

            can_restore = camera.get_respawn_level() < 45;
            for (uint8_t i = 0; i < loadout_slots_at_level(camera.get_respawn_level()) + MAX_SLOT_COUNT; ++i) {
                if (PETAL_DATA[camera.get_inventory(i)].rarity >= RarityID::kLegendary) {
                    can_restore = 0;
                    break;
                }
            }

            progress_saves.clear();
            simulation.for_each<kProgress>([](Simulation *sim, Entity &ent){
                std::array<PetalID::T, 2 * MAX_SLOT_COUNT> loadout;
                for (uint8_t i = 0; i < 2 * MAX_SLOT_COUNT; ++i)
                    loadout[i] = ent.get_saved_loadout(i);
                progress_saves.push_back({ .restore_id = ent.get_restore_id(), .score = ent.get_score(), .loadout = loadout });
            });

            std::sort(progress_saves.begin(), progress_saves.end(), [](PlayerProgress &a, PlayerProgress &b){
                if (a.score != b.score)
                    return a.score > b.score;
                return a.restore_id > b.restore_id;
            });
        } else guest_save_told = 0;
    }

    // The developer menu does not take the keyboard away: the flower still moves and the
    // keybinds still work, except while the player is typing in one of its text boxes
    bool const dev_typing = show_dev_menu && DOM::text_input_focused();

    //event poll
    if (Input::is_mobile) {
        for (auto &x : Input::touches) {
            Input::Touch const &touch = x.second;
            if (touch.saturated) continue;
            Game::poll_ui_event({ .id = touch.id, .x = touch.x, .y = touch.y, .press = 1 });
        }
    }
    else {
        Game::poll_ui_event({ .id = 0, .x = Input::mouse_x, .y = Input::mouse_y, .press = 0 });
    }

    if (in_game())
        transition_circle = fclamp(transition_circle * powf(1.05, Ui::dt * 60 / 1000) + Ui::dt / 5, 0, MAX_TRANSITION_CIRCLE);
    else 
        transition_circle = fclamp(transition_circle / powf(1.05, Ui::dt * 60 / 1000) - Ui::dt / 5, 0, MAX_TRANSITION_CIRCLE);

    if (should_render_title_ui()) {
        // the high scores of the main menu: asked now and then, read often
        static double next_scores_fetch = 0, next_scores_read = 0;
        if (timestamp >= next_scores_fetch) {
            DOM::fetch_high_scores();
            next_scores_fetch = timestamp + 60000;
        }
        if (timestamp >= next_scores_read) {
            std::string all = DOM::retrieve_high_scores();
            high_scores.clear();
            for (size_t at = 0; at < all.size();) {
                size_t end = all.find('\n', at);
                if (end == std::string::npos) end = all.size();
                if (end > at) high_scores.push_back(all.substr(at, end - at));
                at = end + 1;
            }
            next_scores_read = timestamp + 1000;
        }
        render_title_screen();
        Particle::tick_title(renderer, Ui::dt);
        title_ui_window.render(renderer);
    } else {
        Ui::panel_open = Ui::Panel::kNone;
        title_ui_window.on_render_skip(renderer);
    }

    if (should_render_game_ui()) {
        RenderContext c(&renderer);
        if (should_render_title_ui()) {
            renderer.set_stroke(0xff222222);
            renderer.set_line_width(Ui::scale * 10);
            renderer.begin_path();
            renderer.arc(renderer.width / 2, renderer.height / 2, transition_circle);
            renderer.stroke();
            renderer.clip();
        }
        render_game();
        if (!Game::alive() && !simulation.get_ent(camera_id).get_saving_progress()) {
            RenderContext c(&renderer);
            renderer.reset_transform();
            renderer.set_fill(0x20000000);
            renderer.fill_rect(0,0,renderer.width,renderer.height);
        }
        game_ui_window.render(game_ui_renderer);
        renderer.set_global_alpha(0.85);
        renderer.translate(renderer.width/2,renderer.height/2);
        renderer.draw_image(game_ui_renderer);
        if (!Game::show_chat && !dev_typing) {
            //process keybind petal switches
            if (Input::keys_held_this_tick.contains('X'))
                Game::swap_all_petals();
            else if (Input::keys_held_this_tick.contains('G'))
                Game::save_progress();
            else if (Input::keys_held_this_tick.contains('E')) 
                Ui::forward_secondary_select();
            else if (Input::keys_held_this_tick.contains('Q')) 
                Ui::backward_secondary_select();
            else if (Ui::UiLoadout::selected_with_keys == MAX_SLOT_COUNT) {
                for (uint8_t i = 0; i < Game::loadout_count; ++i) {
                    if (Input::keys_held_this_tick.contains(SLOT_KEYBINDS[i])) {
                        Ui::forward_secondary_select();
                        break;
                    }
                }
            }
        }
        if (Ui::UiLoadout::selected_with_keys < MAX_SLOT_COUNT &&
            Game::cached_loadout[Game::loadout_count + Ui::UiLoadout::selected_with_keys] == PetalID::kNone)
            Ui::UiLoadout::selected_with_keys = MAX_SLOT_COUNT;
        if (!Game::show_chat && !dev_typing && Ui::UiLoadout::selected_with_keys < MAX_SLOT_COUNT) {
            if (Input::keys_held_this_tick.contains('T')) {
                Ui::ui_delete_petal(Ui::UiLoadout::selected_with_keys + Game::loadout_count);
                Ui::forward_secondary_select();
            } else {
                for (uint8_t i = 0; i < Game::loadout_count; ++i) {
                    if (Input::keys_held_this_tick.contains(SLOT_KEYBINDS[i])) {
                        Ui::ui_swap_petals(i, Ui::UiLoadout::selected_with_keys + Game::loadout_count);
                        if (Game::cached_loadout[Game::loadout_count + Ui::UiLoadout::selected_with_keys] == PetalID::kNone)
                            Ui::forward_secondary_select();
                        break;
                    }
                }
            }
        }
    } else {
        Ui::UiLoadout::selected_with_keys = MAX_SLOT_COUNT;
        game_ui_window.on_render_skip(game_ui_renderer);
    }
        
    if (Game::timestamp - Ui::UiLoadout::last_key_select > 5000)
        Ui::UiLoadout::selected_with_keys = MAX_SLOT_COUNT;
    slot_indicator_opacity = lerp(slot_indicator_opacity, Ui::UiLoadout::selected_with_keys != MAX_SLOT_COUNT, Ui::lerp_amount);

    other_ui_window.render(renderer);

    //no rendering past this point
    if (alive()) {
        if (!Input::is_mobile) {
            if (Input::keyboard_movement) {
                if (!Game::show_chat && !dev_typing) {
                    Input::game_inputs.x = 300 * (Input::keys_held.contains('D') - Input::keys_held.contains('A') + Input::keys_held.contains(39) - Input::keys_held.contains(37));
                    Input::game_inputs.y = 300 * (Input::keys_held.contains('S') - Input::keys_held.contains('W') + Input::keys_held.contains(40) - Input::keys_held.contains(38));
                } else
                    Input::game_inputs.x = Input::game_inputs.y = 0;
            } else {
                Input::game_inputs.x = (Input::mouse_x - renderer.width / 2) / Ui::scale;
                Input::game_inputs.y = (Input::mouse_y - renderer.height / 2) / Ui::scale;
            }
            // the mouse over the dev menu is for the menu, not for the flower: it does not
            // steer or press the petals (the keyboard still does)
            bool const over_menu = (Game::show_dev_menu && Ui::dev_menu_contains_mouse()) ||
                (Game::show_auto_delete_menu && Ui::auto_delete_menu_contains_mouse());
            uint8_t attack = (!Game::show_chat && !dev_typing && Input::keys_held.contains(' ')) || (!over_menu && BitMath::at(Input::mouse_buttons_state, Input::LeftMouse));
            uint8_t defend = (!Game::show_chat && !dev_typing && Input::keys_held.contains('\x10')) || (!over_menu && BitMath::at(Input::mouse_buttons_state, Input::RightMouse));
            Input::game_inputs.flags = (attack << InputFlags::kAttacking) | (defend << InputFlags::kDefending);
            if (over_menu && !Input::keyboard_movement)
                Input::game_inputs.x = Input::game_inputs.y = 0;
        }
        // nothing pressed: the auto attack / auto defend of K and L stand in
        if (!BitMath::at(Input::game_inputs.flags, InputFlags::kAttacking) &&
            !BitMath::at(Input::game_inputs.flags, InputFlags::kDefending)) {
            if (Game::hold_attack) BitMath::set(Input::game_inputs.flags, InputFlags::kAttacking);
            if (Game::hold_defense) BitMath::set(Input::game_inputs.flags, InputFlags::kDefending);
        }
        if (!(Game::show_dev_menu && Ui::dev_menu_contains_mouse()) &&
            !(Game::show_auto_delete_menu && Ui::auto_delete_menu_contains_mouse()) && Input::wheel_delta != 0)
            Game::zoom = fclamp(Game::zoom + Input::wheel_delta * 0.002f, 0, 1);
        send_inputs();
    } else
        Input::game_inputs = {};

    if (Input::keys_held_this_tick.contains(';'))
        show_debug = !show_debug;
    // M: mouse <-> keyboard movement (the setting in the settings panel)
    if (Input::keys_held_this_tick.contains('M') && Game::alive() && !Game::show_chat && !dev_typing && !Input::is_mobile) {
        Input::keyboard_movement = !Input::keyboard_movement;
        Input::freeze_input = 0;
        Game::show_notice(Input::keyboard_movement ? "Keyboard movement (WASD / arrows). Press M to switch back." : "Mouse movement. Press M to switch back.");
    }
    // K: auto attack, L: auto defend (both on: attack and defend at the same time)
    if (Game::alive() && !show_chat && !DOM::text_input_focused()) {
        if (Input::keys_held_this_tick.contains('K')) {
            hold_attack ^= 1;
            Game::show_notice(hold_attack ? "Auto attack on. Press K to turn it off." : "Auto attack off.");
        }
        if (Input::keys_held_this_tick.contains('L')) {
            hold_defense ^= 1;
            Game::show_notice(hold_defense ? "Auto defend on. Press L to turn it off." : "Auto defend off.");
        }
    }
    // Z: auto-delete on / off, C: the menu that picks the petals for it (ESC closes it too)
    if (!Game::alive())
        show_auto_delete_menu = 0;
    else if (!show_chat && !dev_typing && !DOM::text_input_focused()) {
        if (Input::keys_held_this_tick.contains('Z')) {
            auto_delete = !auto_delete;
            Game::show_notice(auto_delete ? "Auto-delete on. Press Z to turn it off." : "Auto-delete off.");
        }
        if (Input::keys_held_this_tick.contains('C'))
            show_auto_delete_menu = !show_auto_delete_menu;
        else if (Input::keys_held_this_tick.contains(27))
            show_auto_delete_menu = 0;
    }
    // proximity voice: V turns the mic on and off; every tenth of a second the script is told
    // who has the mic open around and how far they are (it connects, or drops, and sets the
    // volumes), and the server is told again when it forgot the state (a new flower)
    {
        static double next_voice_update = 0, next_voice_sync = 0;
        if (Input::keys_held_this_tick.contains('V') && Game::alive() && !show_chat && !dev_typing && !DOM::text_input_focused() && !DOM::voice_blocked())
            DOM::voice_toggle();
        // B: only the mic, muted / unmuted (voice chat stays on, the others can still be heard)
        if (Input::keys_held_this_tick.contains('B') && Game::alive() && !show_chat && !dev_typing && !DOM::text_input_focused() && !DOM::voice_blocked())
            DOM::voice_mute_toggle();
        if (timestamp >= next_voice_update) {
            next_voice_update = timestamp + 100;
            std::string peers;
            uint32_t mine = 0;
            if (Game::alive()) {
                Entity const &me = simulation.get_ent(player_id);
                mine = (uint32_t) me.id.id | ((uint32_t) me.id.hash << 16);
                if (me.get_voice() != voice_wanted && timestamp >= next_voice_sync) {
                    next_voice_sync = timestamp + 500;
                    send_voice_state(voice_wanted);
                }
                simulation.for_each<kFlower>([&](Simulation *, Entity const &ent) {
                    if (ent.has_component(kMob) || ent.id == me.id || ent.get_voice() == VoiceState::kOff) return;
                    float dx = ent.get_x() - me.get_x(), dy = ent.get_y() - me.get_y();
                    uint32_t code = (uint32_t) ent.id.id | ((uint32_t) ent.id.hash << 16);
                    if (!peers.empty()) peers.push_back(',');
                    peers += std::to_string(code) + ":" + std::to_string((int) std::sqrt(dx * dx + dy * dy)) + ":" + std::to_string(ent.get_voice() == VoiceState::kTalking);
                });
            }
            DOM::voice_update(mine, peers);
        }
    }
    // a developer gave this player temporary developer tools, or took them back
    static uint8_t seen_dev_value = 0;
    if (simulation_ready && simulation.ent_exists(camera_id)) {
        uint8_t const now_value = simulation.get_ent(camera_id).get_dev_account();
        if (now_value != seen_dev_value) {
            if (now_value == 2) show_notice("A developer gave you temporary developer tools, until you leave. Press \\ for the menu.");
            else if (now_value == 0 && seen_dev_value == 2) show_notice("Your temporary developer tools were taken back.");
            seen_dev_value = now_value;
        }
    }
    // the Players tab asks the server who is there, now and then while it is open
    if (show_dev_menu && dev_tab == 5 && dev_real() && timestamp - dev_players_asked > 1500) {
        dev_players_asked = timestamp;
        send_dev_list_players();
    }
    // the developer menu (\ opens and closes it, ESC closes it): in the sandbox, for everybody
    // in it, and in every game mode for a developer account. Not while typing in a text field
    if (!Game::alive() || (simulation.arena_info.gamemode != Gamemode::kSandbox && !Game::dev_account()))
        show_dev_menu = 0;
    else if (!show_chat) {
        if (show_dev_menu && Input::keys_held_this_tick.contains(27)) {
            show_dev_menu = 0;
            DOM::blur();
        } else if (!DOM::text_input_focused() && Input::keys_held_this_tick.contains('\\')) {
            show_dev_menu = !show_dev_menu;
            if (!show_dev_menu) DOM::blur();
        }
    }
    // (ENTER in a text box of the dev menu ends the typing, it must not open the chat as
    // well: the box is already blurred when this runs, so the last tick counts too)
    static bool was_dev_typing = false;
    bool const enter_for_dev_menu = dev_typing || was_dev_typing;
    was_dev_typing = dev_typing;
    if (Input::keys_held_this_tick.contains('\r') && !enter_for_dev_menu) {
        if (!Game::alive())
            Game::spawn_in();
        else if (!DOM::chat_blocked())
            Input::toggle_chat = true;
    }

    //clearing operations
    std::erase_if(Ui::UiLoadout::deleted_drops, [](auto &iter){
        if (!iter.second->visible) {
            delete iter.second;
            return true;
        }
        return false;
    });
    simulation.post_tick();
    Storage::set();
    Input::reset();
    Debug::frame_times.push_back(Ui::dt);
    Debug::tick_times.push_back(Debug::get_timestamp() - tick_start);
}