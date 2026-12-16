#include <Client/Ui/InGame/GameInfo.hh>

#include <Client/Ui/Button.hh>
#include <Client/Ui/Container.hh>
#include <Client/Ui/DynamicText.hh>
#include <Client/Ui/StaticText.hh>

#include <Client/DOM.hh>
#include <Client/Game.hh>

using namespace Ui;

// A microphone drawn in a 24x24 box around the middle of an icon: crossed out when `off`, with sound waves
// when `talking`
static void draw_mic(Element *elt, Renderer &ctx, bool off, bool talking) {
        // a microphone, drawn in a 24x24 box around the middle of the button
        ctx.scale(elt->width / 24);
        ctx.round_line_cap();
        ctx.round_line_join();
        uint32_t ink = off ? 0xffe4e4e4 : 0xffffffff;
        ctx.set_fill(ink);
        ctx.set_stroke(ink);
        // the capsule
        ctx.begin_path();
        ctx.round_rect(-3.4, -10, 6.8, 12.5, 3.4);
        ctx.fill();
        // the cradle around it, the stem and the foot
        ctx.set_line_width(2);
        ctx.begin_path();
        ctx.move_to(-6.6, -1.5);
        ctx.bcurve_to(-6.6, 6, 6.6, 6, 6.6, -1.5);
        ctx.stroke();
        ctx.begin_path();
        ctx.move_to(0, 4.6);
        ctx.line_to(0, 9.4);
        ctx.move_to(-3.8, 9.6);
        ctx.line_to(3.8, 9.6);
        ctx.stroke();
        if (talking) {
            // sound waves on both sides while there is sound
            ctx.set_line_width(1.6);
            ctx.begin_path();
            ctx.move_to(9.6, -5.5);
            ctx.bcurve_to(11.6, -3, 11.6, 1, 9.6, 3.5);
            ctx.move_to(-9.6, -5.5);
            ctx.bcurve_to(-11.6, -3, -11.6, 1, -9.6, 3.5);
            ctx.stroke();
        }
        if (off) {
            // crossed out: a dark line with a red one on top
            ctx.set_line_width(4.2);
            ctx.set_stroke(0xff3a1414);
            ctx.begin_path();
            ctx.move_to(-8.5, -10.5);
            ctx.line_to(8.5, 10.5);
            ctx.stroke();
            ctx.set_line_width(2.4);
            ctx.set_stroke(0xffff5959);
            ctx.begin_path();
            ctx.move_to(-8.5, -10.5);
            ctx.line_to(8.5, 10.5);
            ctx.stroke();
        }
}

// Top left, under the sandbox line: the mic of the proximity voice chat (the V key does the same) and next
// to it, while voice chat is on, the button that only mutes the mic (the B key): the player still hears the
// others. Players who have voice chat on hear each other when they are close, louder the closer.
Element *Ui::make_voice_button() {
    Element *elt = new Ui::HContainer({
        new Ui::Button(44, 44,
            new Ui::StaticIcon([](Element *elt, Renderer &ctx){
                draw_mic(elt, ctx, Game::voice_wanted == VoiceState::kOff, Game::voice_wanted == VoiceState::kTalking);
            }, 30, 30),
            [](Element *, uint8_t e){
                if (e == Ui::kClick) DOM::voice_toggle();
            },
            [](){ return Game::voice_wanted != VoiceState::kOff; },
            { .fill = 0xff3fbf6f, .line_width = 5, .round_radius = 5 }
        ),
        new Ui::Button(44, 44,
            new Ui::StaticIcon([](Element *elt, Renderer &ctx){
                // crossed out while the mic is muted
                draw_mic(elt, ctx, DOM::voice_muted(), false);
            }, 30, 30),
            [](Element *, uint8_t e){
                if (e == Ui::kClick) DOM::voice_mute_toggle();
            },
            [](){ return DOM::voice_muted(); },
            { .fill = 0xffbf5f3f, .line_width = 5, .round_radius = 5,
              .should_render = [](){ return Game::voice_wanted != VoiceState::kOff; } }
        ),
        new Ui::DynamicText(15, [](){
            if (Game::voice_wanted != VoiceState::kOff && DOM::voice_mic_denied())
                return std::string{"No microphone access: you hear nearby players, your mic stays muted until you allow it (B tries again)"};
            if (Game::voice_wanted != VoiceState::kOff && DOM::voice_muted())
                return std::string{"Mic muted: you still hear nearby players (B to unmute)"};
            switch (Game::voice_wanted) {
                case VoiceState::kMicOpen: return std::string{"Voice chat on (V to turn off, B to mute your mic). Nearby players with it on hear you"};
                case VoiceState::kTalking: return std::string{"Talking..."};
                default: return std::string{"Press V for proximity voice chat"};
            }
        }, { .fill = 0xffffffff, .h_justify = Style::Left })
    }, 10, 10, {
        .should_render = [](){ return Game::alive() && !DOM::voice_blocked(); },
        .h_justify = Style::Left,
        .v_justify = Style::Top,
        .no_animation = 1
    });
    elt->y = 110;
    return elt;
}
