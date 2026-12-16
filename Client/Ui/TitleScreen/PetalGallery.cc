#include <Client/Ui/TitleScreen/TitleScreen.hh>

#include <Client/Ui/Button.hh>
#include <Client/Ui/InGame/GameInfo.hh>
#include <Client/Ui/ScrollContainer.hh>
#include <Client/Ui/StaticText.hh>

#include <Client/Game.hh>
#include <Client/Input.hh>
#include <Client/Ui/Extern.hh>
#include <Client/StaticData.hh>
#include <Client/Assets/Assets.hh>

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace Ui;

GalleryPetal::GalleryPetal(PetalID::T id, float w) : 
    Element(w,w,{ .fill = 0x40000000, .round_radius = w/20 , .h_justify = Style::Left }), id(id) {}

void GalleryPetal::on_render(Renderer &ctx) {
    if (!Game::seen_petals[id]) {
        Element::on_render(ctx);
        ctx.draw_text("?", { .fill = 0xffeeeeee, .size = width / 2, .stroke_scale = 0});
    } else {
        ctx.scale(width / 60);
        draw_loadout_background(ctx, id);
        if (Game::auto_delete_petals[id]) {
            // a red cross: this petal is deleted as soon as it is touched
            ctx.set_fill(0x60d32f2f);
            ctx.begin_path();
            ctx.round_rect(-30, -30, 60, 60, 3);
            ctx.fill();
            ctx.set_stroke(0xffd32f2f);
            ctx.set_line_width(6);
            ctx.round_line_cap();
            ctx.begin_path();
            ctx.move_to(-16, -16);
            ctx.line_to(16, 16);
            ctx.move_to(16, -16);
            ctx.line_to(-16, 16);
            ctx.stroke();
        }
    }
}

void GalleryPetal::on_event(uint8_t event) {
    // the Basic petal is the one everybody starts with: it cannot be marked
    if (event == kClick && (always_select || Game::auto_delete_select) && id > PetalID::kBasic && Game::seen_petals[id])
        Game::auto_delete_petals[id] ^= 1;
    if (event != kFocusLost && id != PetalID::kNone && Game::seen_petals[id]) {
        rendering_tooltip = 1;
        tooltip = Ui::UiLoadout::petal_tooltips[id];
    } else
        rendering_tooltip = 0;
}

PetalsCollectedIndicator::PetalsCollectedIndicator(float w) : Element(w,w,{}) {}

void PetalsCollectedIndicator::on_render(Renderer &ctx) {
    uint32_t colct = 0;
    uint32_t totct = 0;
    for (PetalID::T i = PetalID::kBasic; i < PetalID::kNumPetals; ++i) {
        colct += Game::seen_petals[i] != 0;
        ++totct;
    }
    ctx.set_fill(0x80000000);
    ctx.begin_path();
    ctx.arc(0,0,width/2);
    ctx.fill();
    ctx.set_fill(0xc0eeeeee);
    ctx.begin_path();
    ctx.move_to(0,0);
    ctx.partial_arc(0,0,width/2*0.8,-M_PI/2,-M_PI/2+2*M_PI*colct/totct,0);
    ctx.close_path();
    ctx.fill();
}

static Element *make_scroll(bool always_select, float height) {
    Element *elt = new Ui::VContainer({}, 10, 10, {});

    PetalID::T id_list[PetalID::kNumPetals];
    for (PetalID::T i = 0; i < PetalID::kNumPetals; ++i)
        id_list[i] = i;
    std::sort(id_list, id_list + PetalID::kNumPetals, [](PetalID::T a, PetalID::T b){
        if (a == PetalID::kNone) return true;
        if (b == PetalID::kNone) return false;
        if (PETAL_DATA[a].rarity < PETAL_DATA[b].rarity) return true;
        if (PETAL_DATA[a].rarity > PETAL_DATA[b].rarity) return false;
        return strcmp(PETAL_DATA[a].name, PETAL_DATA[b].name) <= 0;
    });
    for (PetalID::T i = PetalID::kBasic; i < PetalID::kNumPetals;) {
        Element *row = new Ui::HContainer({}, 0, 10, { .v_justify = Style::Top });
        for (uint8_t j = 0; j < 4 && i < PetalID::kNumPetals; ++j, ++i) {
            GalleryPetal *petal = new GalleryPetal(id_list[i], 60);
            petal->always_select = always_select;
            row->add_child(petal);
        }
        row->refactor();
        elt->add_child(row);
    }
    return new Ui::ScrollContainer(elt, height);
}

Element *Ui::make_petal_gallery() {
    Element *elt = new Ui::VContainer({
        new Ui::StaticText(25, "Petal Gallery"),
        new Ui::HContainer({
            new Ui::ToggleButton(24, &Game::auto_delete_select),
            new Ui::StaticText(14, "Pick petals for auto-delete (click them)")
        }, 0, 10, { .h_justify = Style::Left }),
        make_scroll(false, 300)
    }, 15, 10, { 
        .fill = 0xff5a9fdb,
        .line_width = 7,
        .round_radius = 3,
        .animate = [](Element *elt, Renderer &ctx){
            ctx.translate(0, (1 - elt->animation) * 2 * elt->height);
        },
        .should_render = [](){
            return Ui::panel_open == Panel::kPetals && Game::should_render_title_ui();
        },
        .h_justify = Style::Left,
        .v_justify = Style::Bottom
    });
    Ui::Panel::petal_gallery = elt;
    return elt;
}

static Element *auto_delete_menu = nullptr;

Element *Ui::make_auto_delete_menu() {
    Element *elt = new Ui::VContainer({
        new Ui::StaticText(22, "Auto-delete"),
        new Ui::HContainer({
            new Ui::ToggleButton(24, &Game::auto_delete),
            new Ui::StaticText(14, "Auto-delete drops [Z]")
        }, 0, 10, { .h_justify = Style::Left }),
        new Ui::StaticText(12, "Click a petal to mark or unmark it"),
        new Ui::StaticText(12, "Legendary and better: stand on it for 5s"),
        make_scroll(true, 260),
        new Ui::StaticText(11, "C or ESC closes")
    }, 12, 8, {
        .fill = 0xff5a9fdb,
        .line_width = 6,
        .round_radius = 5,
        .animate = [](Element *elt, Renderer &ctx){ ctx.scale((float) elt->animation); },
        .should_render = [](){ return Game::show_auto_delete_menu && Game::alive(); }
    });
    // (left of the middle: the flower stays in sight, and the dev menu is further left)
    elt->x = -400;
    auto_delete_menu = elt;
    return elt;
}

bool Ui::auto_delete_menu_contains_mouse() {
    if (auto_delete_menu == nullptr || !auto_delete_menu->visible) return false;
    return std::abs(Input::mouse_x - auto_delete_menu->screen_x) < auto_delete_menu->width * Ui::scale / 2
        && std::abs(Input::mouse_y - auto_delete_menu->screen_y) < auto_delete_menu->height * Ui::scale / 2;
}

