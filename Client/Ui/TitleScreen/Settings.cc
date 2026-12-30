#include <Client/Ui/TitleScreen/TitleScreen.hh>

#include <Client/Ui/Button.hh>
#include <Client/Ui/Container.hh>
#include <Client/Ui/DynamicText.hh>
#include <Client/Ui/Extern.hh>
#include <Client/Ui/StaticText.hh>

#include <Client/Game.hh>
#include <Client/Input.hh>

using namespace Ui;

Element *Ui::make_settings_panel() {
    Element *elt = new Ui::VContainer({
        new Ui::StaticText(25, "Settings"),
        new Ui::HContainer({
            new Ui::ToggleButton(30, &Input::keyboard_movement),
            new Ui::StaticText(16, "Keyboard movement [M]")
        }, 0, 10, {.h_justify = Style::Left }),
        new Ui::HContainer({
            new Ui::ToggleButton(30, &Input::movement_helper),
            new Ui::StaticText(16, "Movement helper")
        }, 0, 10, {.h_justify = Style::Left }),
        new Ui::HContainer({
            new Ui::ToggleButton(30, &Game::hold_attack),
            new Ui::StaticText(16, "Auto attack [K]")
        }, 0, 10, {.h_justify = Style::Left }),
        new Ui::HContainer({
            new Ui::ToggleButton(30, &Game::hold_defense),
            new Ui::StaticText(16, "Auto defend [L]")
        }, 0, 10, {.h_justify = Style::Left }),
        new Ui::HContainer({
            new Ui::ToggleButton(30, &Game::auto_delete),
            new Ui::StaticText(16, "Auto-delete drops [Z]")
        }, 0, 10, {.h_justify = Style::Left }),
        // drops of a lower rarity are not drawn (they can still be picked up); a click goes up one rarity
        new Ui::HContainer({
            new Ui::Button(130, 26,
                new Ui::DynamicText(14, [](){
                    if (Game::hide_drops_below == 0) return std::string{"Off"};
                    return std::string{"Below "} + RARITY_NAMES[Game::hide_drops_below];
                }),
                [](Element *elt, uint8_t e){
                    if (e == Ui::kClick) Game::hide_drops_below = (Game::hide_drops_below + 1) % RarityID::kNumRarities;
                },
                [](){ return Game::hide_drops_below != 0; },
                { .fill = 0xff666666, .line_width = 4, .round_radius = 3 }
            ),
            new Ui::StaticText(16, "Hide drops")
        }, 0, 10, {.h_justify = Style::Left }),
        new Ui::HContainer({
            new Ui::ToggleButton(30, &Game::show_debug),
            new Ui::StaticText(16, "Debug stats [;]")
        }, 0, 10, {.h_justify = Style::Left }),
        new Ui::StaticText(14, "Auto-delete menu [C]", { .h_justify = Style::Left }),
        new Ui::StaticText(12, "The keys in [ ] work while you play", { .fill = 0xffffe763, .h_justify = Style::Left }),
        new Ui::StaticText(12, "Made by bismuth (trigonal-bacon)"),
        new Ui::StaticText(12, "Forked by Max Nest (mn8441)"),
        new Ui::StaticText(12, "Asset credits: M28 and affiliates")
    }, 20, 10, { 
        .fill = 0xff5a9fdb,
        .line_width = 7,
        .round_radius = 3,
        .animate = [](Element *elt, Renderer &ctx){
            ctx.translate(0, (1 - elt->animation) * 2 * elt->height);
        },
        .should_render = [](){
            return Ui::panel_open == Panel::kSettings && Game::should_render_title_ui();
        },
        .h_justify = Style::Left,
        .v_justify = Style::Bottom
    });
    Ui::Panel::settings = elt;
    return elt;
}