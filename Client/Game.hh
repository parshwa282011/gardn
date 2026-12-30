#pragma once

#include <Client/Render/Renderer.hh>
#include <Client/Socket.hh>
#include <Client/Ui/Ui.hh>
#include <Client/StaticData.hh>

#include <Shared/Simulation.hh>

#include <array>
#include <string>
#include <vector>

namespace Game {
    extern Simulation simulation;
    extern Renderer renderer;
    extern Renderer game_ui_renderer;
    extern Socket socket;
    extern Ui::Window title_ui_window;
    extern Ui::Window game_ui_window;
    extern Ui::Window other_ui_window;
    extern EntityID camera_id;
    extern EntityID player_id;
    extern std::string nickname;
    extern std::string dev_password;
    // a developer account picks dev mode on the title screen, before spawning (like Parteria):
    // it is sent with the spawn and cannot change while the flower lives. Kept in localStorage
    extern uint8_t dev_wanted;
    void set_dev_wanted(uint8_t);
    extern std::string disconnect_message;
    // the best scores shown on the main menu, one line each (see DOM::fetch_high_scores)
    extern std::vector<std::string> high_scores;
    // the page found a login (uuid) to show the server; saves need one
    extern uint8_t has_login;
    // the login is one the page made up for this tab (public/index.html): saves last
    // until the tab closes, and the player is told so after each one
    extern uint8_t is_guest;
    // a line shown for a few seconds in the game, and until when (Game::timestamp)
    extern std::string notice;
    extern double notice_until;
    void show_notice(std::string const &, double ms = 5000);
    // /gardn/#iconsheet: the game draws its icons for the web pages instead of playing
    bool icon_sheet_mode();
    void render_icon_sheet();
    extern std::array<uint8_t, PetalID::kNumPetals> seen_petals;
    extern std::array<uint8_t, MobID::kNumMobs> seen_mobs;
    // the mobs whose boss version the player saw die: the gallery then reveals the boss card
    extern std::array<uint8_t, MobID::kNumMobs> seen_bosses;
    
    extern double timestamp;
    extern double scale;
    
    extern double score;
    extern float overlevel_timer;
    extern float saving_timer;
    extern float slot_indicator_opacity;
    extern float transition_circle;

    extern uint32_t respawn_level;

    extern std::array<PetalID::T, 2 * MAX_SLOT_COUNT> cached_loadout;

    extern uint8_t loadout_count;
    extern uint8_t simulation_ready;
    extern uint8_t on_game_screen;
    extern uint8_t show_debug;
    extern uint8_t auto_delete;
    // Hide drops (Settings): the drops of a rarity lower than this are not drawn (0: all are).
    // Only what is drawn: the server does not know, and the flower picks them up as ever
    extern uint8_t hide_drops_below;
    // the petals picked in the petal gallery: deleted on touch instead of picked up
    extern std::array<uint8_t, PetalID::kNumPetals> auto_delete_petals;
    // the gallery button: clicking a petal there marks / unmarks it
    extern uint8_t auto_delete_select;
    // the auto-delete menu in the game (the C key)
    extern uint8_t show_auto_delete_menu;
    // auto attack / auto defend (K and L): held as if the button was down while the
    // player is pressing neither. With both on the flower attacks and defends at once
    extern uint8_t hold_attack;
    extern uint8_t hold_defense;
    // the mobs picked in the mob gallery: an observer shows them on the minimap
    extern std::array<uint8_t, MobID::kNumMobs> tracked_mobs;
    // the bosses the observer shows (picked on the boss cards of the gallery)
    extern std::array<uint8_t, MobID::kNumMobs> tracked_bosses;
    // the last natural boss the server told about (arena_info.boss_alert_count), shown as a banner
    extern uint32_t boss_alert_seen;
    extern std::string boss_alert;
    extern double boss_alert_until;
    // the gallery button: clicking a mob there picks / unpicks it
    extern uint8_t track_select;
    // scroll zoom of the antennae / observer: 0 the normal view, 1 the full view of the petal
    extern float zoom;
    extern uint8_t gamemode;
    // the developer menu (the \ key: the sandbox, and every mode for a developer account)
    extern uint8_t show_dev_menu;
    extern uint8_t dev_tab; // 0 petals, 1 mobs, 2 squads, 3 drops, 4 restore, 5 players
    // the Players tab (real developers): who is in the arena, as the server last said it
    // (Clientbound::kDevPlayers). flags: 1 you, 2 a developer account, 4 temporary developer
    struct DevPlayer {
        uint32_t id;
        std::string name;
        uint8_t flags;
    };
    extern std::vector<DevPlayer> dev_players;
    extern double dev_players_asked; // timestamp of the last request
    // the Boss switch of the mobs tab: the mobs the menu spawns are bosses
    extern uint8_t dev_boss_spawn;
    extern std::string dev_level_text;
    extern std::string dev_score_text;
    extern std::string dev_search_text;
    // the squad code typed in the squads tab of the dev menu
    extern std::string dev_squad_text;
    // the Restore tab: the account, the petal ids (a list) and the level (empty: from the petals)
    extern std::string dev_restore_uuid;
    extern std::string dev_restore_ids;
    extern std::string dev_restore_level;
    // developer account (accounts.is_dev), as the server says it: the dev menu exists for it in
    // every game mode. dev_tools_open: the playground tools work now (the sandbox, or a developer
    // with the dev skin on). false until the camera is there
    bool dev_account();
    // a developer account for real (the camera says 1), as opposed to a temporary developer (2),
    // who was given the tools by one until they leave
    bool dev_real();
    bool dev_skin_on();
    bool dev_tools_open();
    // proximity voice chat: what the player asked for (VoiceState: off, mic open, talking)
    extern uint8_t voice_wanted;

    extern uint8_t show_chat;
    extern std::string chat_text;

    extern uint64_t recovery_id;
    extern uint8_t is_outdated;

    extern uint32_t changelog_entries;
    extern uint32_t seen_changelog;

    extern uint8_t can_restore;
    extern std::vector<struct PlayerProgress> progress_saves;

    void init();
    void reset();
    uint8_t alive();
    uint8_t in_game();
    uint8_t should_render_title_ui();
    uint8_t should_render_game_ui();
    void tick(double);
    void render_game();
    void render_title_screen();
    void send_inputs();
    void spawn_in(uint64_t = 0);
    void delete_petal(uint8_t);
    void swap_petals(uint8_t, uint8_t);
    void swap_all_petals();
    void send_chat(std::string const &);
    void switch_gamemode(uint8_t);
    void save_progress();
    void send_dev_set_level(uint32_t);
    void send_dev_set_score(uint32_t);
    void send_dev_give_petal(uint8_t);
    void send_dev_toggle_invincible();
    void send_dev_spawn_mob(uint8_t, bool boss);
    void send_dev_clear_mobs();
    void send_dev_reload_petals();
    void send_dev_squad_create();
    void send_dev_squad_join(std::string const &);
    void send_dev_squad_leave();
    void send_dev_toggle_skin();
    void send_dev_list_players();
    void send_dev_set_temp_dev(uint32_t id, bool on);
    // what the flower drops when it dies: DevDrop mode, the petal to drop, how many (1 - 3)
    void send_dev_drops(uint8_t mode, uint8_t petal, uint8_t count);
    void send_dev_restore(std::string const &uuid, std::string const &petal_ids, uint8_t level);
    void send_voice_state(uint8_t);
    void send_voice_signal(uint32_t, std::string const &);
    void on_message(uint8_t *, uint32_t);
    void poll_ui_event(Ui::ScreenEvent const &);
};
