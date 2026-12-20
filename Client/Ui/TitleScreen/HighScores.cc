#include <Client/Ui/TitleScreen/TitleScreen.hh>

#include <Client/Ui/Container.hh>
#include <Client/Ui/StaticText.hh>

#include <Client/Game.hh>

#include <Helpers/Math.hh>
#include <Shared/StaticData.hh>

#include <cstdlib>
#include <format>
#include <string>

using namespace Ui;

// The best scores of the "Top scores" board (deaths and saves), drawn like the in-game
// leaderboard (InGame/Leaderboard.cc): a green header, then a capsule a row, filled as far
// as the row's score is of the first one. The bar is red for a death and blue for a save,
// and the tag says which.
static uint32_t const HIGH_SCORE_LINES = 10;
static float const SLOT_WIDTH = 180;
static float const TAG_WIDTH = 44;

namespace {
    struct Line {
        std::string name;
        float score = 0;
        bool save = false;
    };

    // a line of DOM::fetch_high_scores is "name|score|kind"
    bool read_line(uint32_t i, Line &out) {
        if (i >= Game::high_scores.size()) return false;
        std::string const &l = Game::high_scores[i];
        size_t b2 = l.rfind('|');
        if (b2 == std::string::npos || b2 == 0) return false;
        size_t b1 = l.rfind('|', b2 - 1);
        if (b1 == std::string::npos) return false;
        out.name = l.substr(0, b1);
        out.score = std::strtof(l.substr(b1 + 1, b2 - b1 - 1).c_str(), nullptr);
        out.save = l.substr(b2 + 1) == "save";
        return true;
    }

    class HighScoreSlot final : public Element {
    public:
        uint32_t pos;
        explicit HighScoreSlot(uint32_t p) : Element(SLOT_WIDTH + TAG_WIDTH, 18, {
            .should_render = [p](){ return p < Game::high_scores.size(); }
        }), pos(p) {}

        virtual void on_render(Renderer &ctx) override {
            Line line, first;
            if (!read_line(pos, line) || !read_line(0, first)) return;
            float const ratio = first.score > 0 ? std::min(1.0f, line.score / first.score) : 1;
            uint32_t const color = line.save ? 0xff689ce2 : 0xffec6869;
            RenderContext c(&ctx);
            ctx.translate(-TAG_WIDTH / 2, 0);
            float const half = (SLOT_WIDTH - height) / 2;
            ctx.set_stroke(0xff222222);
            ctx.set_line_width(height);
            ctx.round_line_cap();
            ctx.begin_path();
            ctx.move_to(-half, 0);
            ctx.line_to(half, 0);
            ctx.stroke();
            ctx.set_stroke(color);
            ctx.set_line_width(height * 0.8);
            ctx.begin_path();
            ctx.move_to(-half, 0);
            ctx.line_to(-half + 2 * half * ratio, 0);
            ctx.stroke();
            std::string const text = std::format("{} - {}", name_or_unnamed(line.name), format_score(line.score));
            ctx.set_fill(0xffffffff);
            ctx.set_stroke(0xff222222);
            ctx.center_text_align();
            ctx.center_text_baseline();
            ctx.set_text_size(height * 0.75);
            ctx.set_line_width(height * 0.75 * 0.12);
            ctx.stroke_text(text.c_str());
            ctx.fill_text(text.c_str());
            // the tag, right of the capsule
            ctx.translate(SLOT_WIDTH / 2 + TAG_WIDTH / 2, 0);
            char const *tag = line.save ? "SAVE" : "DEATH";
            ctx.set_fill(color);
            ctx.set_text_size(height * 0.65);
            ctx.set_line_width(height * 0.65 * 0.12);
            ctx.stroke_text(tag);
            ctx.fill_text(tag);
        }
    };
}

Element *Ui::make_high_scores() {
    Element *header = new Ui::Container({
        new Ui::StaticText(18, "High scores")
    }, SLOT_WIDTH + TAG_WIDTH + 20, 48, { .fill = 0xff55bb55, .line_width = 6, .round_radius = 7 });

    Element *elt = new Ui::VContainer({
        header,
        new Ui::VContainer(
            Ui::make_range(0, HIGH_SCORE_LINES, [](uint32_t i){ return (Element *) (new HighScoreSlot(i)); })
        , 10, 4, {})
    }, 0, 0, {
        .fill = 0xff555555,
        .line_width = 6,
        .round_radius = 7,
        .should_render = [](){
            return Game::should_render_title_ui() && !Game::high_scores.empty();
        },
        .h_justify = Style::Left,
        .v_justify = Style::Top,
        .no_polling = 1
    });
    elt->x = 10;
    elt->y = 10;
    return elt;
}
