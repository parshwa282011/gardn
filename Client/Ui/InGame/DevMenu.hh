#pragma once

#include <Client/Ui/Element.hh>

#include <Shared/StaticData.hh>

namespace Ui {
    // a clickable row of the petal list of the dev menu: the petal, in its rarity color. In the
    // Drops tab (pick) a click chooses the petal the flower drops, not the petal it gets
    class DevPetalRow final : public Element {
    public:
        PetalID::T id;
        bool pick;
        DevPetalRow(PetalID::T, bool pick = false);

        virtual void on_render(Renderer &) override;
        virtual void on_event(uint8_t) override;
    };

    // a clickable row of the mob list of the dev menu
    class DevMobRow final : public Element {
    public:
        MobID::T id;
        DevMobRow(MobID::T);

        virtual void on_render(Renderer &) override;
        virtual void on_event(uint8_t) override;
    };

    // The developer menu (the \ key). The sandbox tools (set the level, get petals, summon
    // mobs, clear them, be invincible, squads) are there for everybody who plays in the sandbox.
    // A developer account (accounts.is_dev) has the menu in every game mode, with the button of
    // make_dev_button(): the dev skin on / off, and with the skin on every tool, the drops of the
    // flower and the restore of an account's save.
    Element *make_dev_menu();
    // top left, under the voice chat: opens and closes the menu (developer accounts only)
    Element *make_dev_button();
    // whether the mouse is over the menu (the clicks and the movement are not for the
    // flower then)
    bool dev_menu_contains_mouse();
}
