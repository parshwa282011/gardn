#pragma once

#include <Client/Ui/Element.hh>

namespace Ui {
    class LevelBar final : public Element {
    public:
        LerpFloat progress;
        uint32_t level;
        LevelBar();
        virtual void on_render(Renderer &) override;
    };

    class LeaderboardSlot final : public Element {
    public:
        uint8_t pos;
        LerpFloat ratio;
        LerpFloat score;
        uint32_t color;
        std::string const *name;
        LeaderboardSlot(uint8_t);

        virtual void on_render(Renderer &) override;
    };

    class Minimap final : public Element {
    public:
        Minimap(float);
        // the shape of the map: the sandbox is not as wide as the others
        virtual void refactor() override;
        virtual void on_render(Renderer &) override;
    };

    class OverlevelTimer final : public Element {
    public:
        OverlevelTimer(float);
        virtual void on_render(Renderer &) override;
    };

    class ProgressSaveTimer final : public Element {
    public:
        ProgressSaveTimer(float);
        virtual void on_render(Renderer &) override;
    };

    class AutoDeleteTimer final : public Element {
    public:
        AutoDeleteTimer(float);
        virtual void on_render(Renderer &) override;
    };

    class MobileJoyStick final : public Element {
        float joystick_x;
        float joystick_y;
        float joystick_radius;
        uint32_t persistent_touch_id;
        uint8_t is_pressed;
    public:
        MobileJoyStick(float, float, float);
        virtual void on_render(Renderer &) override;
        virtual void on_event(uint8_t) override;
    };

    // the countdown of devStabOSC, on the screen of the player it hit
    Element *make_stab_timer();
    // the mic of the proximity voice chat
    Element *make_voice_button();
    Element *make_leaderboard();
    // what the colors of the observer's dots mean, shown under the leaderboard while ' is held
    Element *make_color_legend();
    Element *make_level_bar();
    Element *make_minimap();
    Element *make_sandbox_exit();
    Element *make_overlevel_indicator();
    Element *make_saving_indicator();
    // the wait before auto-delete takes the Legendary or better drop under the flower
    Element *make_auto_delete_indicator();
    // the menu of the C key: the petals auto-delete takes (Ui/TitleScreen/PetalGallery.cc)
    Element *make_auto_delete_menu();
    bool auto_delete_menu_contains_mouse();
    Element *make_mobile_attack_button();
    Element *make_mobile_defend_button();
    Element *make_mobile_swap_all_button();
    Element *make_mobile_chat_button();
    Element *make_mobile_fullscreen_button();
    Element *make_mobile_save_progress_button();
    Element *make_mobile_joystick();
}